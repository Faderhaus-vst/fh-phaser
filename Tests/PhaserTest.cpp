// Messprogramm für FH Phaser - läuft im Release-CI, Release nur wenn alles grün ist.
#include "PhaserDsp.h"
#include "PbTest.h"

using namespace pbtest;
using juce::String;

namespace
{
    constexpr double sr = 48000.0;

    void run (PhaserDsp& dsp, Buffer& b, const PhaserDsp::Settings& s, int start = 0, int length = -1)
    {
        length = length < 0 ? b.getNumSamples() - start : length;
        for (int pos = start; pos < start + length; pos += 512)
        {
            const int n = juce::jmin (512, start + length - pos);
            Buffer view (b.getArrayOfWritePointers(), b.getNumChannels(), pos, n);
            dsp.process (view, s);
        }
    }

    std::unique_ptr<PhaserDsp> make (const PhaserDsp::Settings& s, int channels = 2)
    {
        auto dsp = std::make_unique<PhaserDsp>();
        dsp->prepare (sr, 512, channels);
        auto warm = silence (0.3, sr, channels);
        run (*dsp, warm, s);
        dsp->reset();
        return dsp;
    }

    float responseDb (const PhaserDsp::Settings& s, double hz)
    {
        auto dsp = make (s);
        auto x = sine (hz, 1.0, sr, 0.25f);
        run (*dsp, x, s);
        return toDb (magnitudeAt (x, hz, sr, 0, 24000, 24000) / 0.25f);
    }

    /** Kerbe einer Kette aus n Allpässen bei 800 Hz: dort, wo jede Stufe 180°/n dreht. */
    double notchHz (int stages, int which)
    {
        const double t = std::tan (juce::MathConstants<double>::pi * PhaserDsp::centreHz / sr);
        const double perStage = juce::MathConstants<double>::pi * (2 * which + 1) / stages;   // Gesamtdrehung (2k+1)·180°
        return 2.0 * std::atan (t * std::tan (perStage * 0.5)) * sr / juce::MathConstants<double>::twoPi;
    }
}

int main()
{
    Report r ("FH Phaser");

    // Mix 0: unverändert, ohne Latenz
    {
        PhaserDsp::Settings s;
        s.mix = 0.0f;
        auto dsp = make (s);
        auto x = impulse (4096, 100);
        run (*dsp, x, s);
        r.check (indexOfPeak (x) == 100 && near (x.getSample (0, 100), 1.0f, 1.0e-6f) && peak (x, 101) < 1.0e-6f,
                 "Mix 0: Signal unverändert, Latenz 0 Samples");
    }

    // Allpass-Kette allein (Mix 100, ohne Rückkopplung): Pegel bei allen Frequenzen unverändert
    {
        PhaserDsp::Settings s;
        s.mix = 1.0f; s.feedback = 0.0f; s.depth = 0.0f; s.stages = 12;
        float worst = 0.0f;
        for (double hz : { 60.0, 300.0, 1000.0, 5000.0, 15000.0 })
            worst = juce::jmax (worst, std::abs (responseDb (s, hz)));
        r.check (worst < 0.05f, "Mix 100 %: Allpass-Kette ändert den Pegel nicht (Abweichung max. " + fmt (worst, 3) + " dB)");
    }

    // Kerben bei 4 und 8 Stufen genau dort, wo berechnet; 0 dB bei 800 Hz
    for (int stages : { 4, 8 })
    {
        PhaserDsp::Settings s;
        s.mix = 0.5f; s.feedback = 0.0f; s.depth = 0.0f; s.stages = stages;
        const double n1 = notchHz (stages, 0);
        const float notch = responseDb (s, n1), centre = responseDb (s, 800.0);
        r.check (notch < -30.0f, String (stages) + " Stufen: Kerbe bei " + String (juce::roundToInt (n1)) + " Hz " + fmt (notch, 1) + " dB (soll < -30)");
        r.check (near (centre, 0.0f, 0.1f), String (stages) + " Stufen: 800 Hz bei " + fmt (centre) + " dB (soll 0)");
    }

    // Rückkopplung 50 %: Pegel bei 800 Hz wie berechnet (+3,5 dB), negative Rückkopplung senkt dort
    for (float fb : { 0.5f, -0.5f })
    {
        PhaserDsp::Settings s;
        s.mix = 0.5f; s.feedback = fb; s.depth = 0.0f; s.stages = 4;
        for (double hz : { 800.0, 2500.0 })
        {
            const float measured = responseDb (s, hz);
            const float expected = toDb (PhaserDsp::magnitude (hz, sr, PhaserDsp::centreHz, 4, fb, 0.5f));
            r.check (near (measured, expected, 0.3f), "Feedback " + String (juce::roundToInt (fb * 100)) + " %, " + String ((int) hz)
                     + " Hz: " + fmt (measured, 1) + " dB (berechnet " + fmt (expected, 1) + ")");
        }
    }

    // Spread: 0 % -> links = rechts, 100 % -> verschieden
    for (float spread : { 0.0f, 1.0f })
    {
        PhaserDsp::Settings s;
        s.mix = 0.5f; s.depth = 1.0f; s.spread = spread;
        auto dsp = make (s);
        auto x = noise (1.0, sr, 0.5f, 1, 5);
        Buffer st (2, x.getNumSamples());
        st.copyFrom (0, 0, x, 0, 0, x.getNumSamples());
        st.copyFrom (1, 0, x, 0, 0, x.getNumSamples());
        run (*dsp, st, s);
        float diff = 0.0f;
        for (int i = 24000; i < 48000; ++i)
            diff = juce::jmax (diff, std::abs (st.getSample (0, i) - st.getSample (1, i)));
        if (spread == 0.0f)
            r.check (diff < 1.0e-5f, "Spread 0 %: links und rechts gleich");
        else
            r.check (diff > 0.05f, "Spread 100 %: LFO rechts versetzt (Abstand " + fmt (diff, 3) + ")");
    }

    // Stufen 2 -> 12 und Feedback umschalten ohne Knackser
    {
        PhaserDsp::Settings a, b;
        a.stages = 2; a.feedback = 0.0f; a.mix = 0.5f;
        b.stages = 12; b.feedback = 0.9f; b.mix = 0.5f; b.depth = 1.0f; b.rateHz = 2.0f;
        auto dsp = make (a);
        auto x = sine (200.0, 2.0, sr, 0.25f);
        run (*dsp, x, a, 0, 48000);
        run (*dsp, x, b, 48000, 48000);
        const float step = maxStep (Buffer (x.getArrayOfWritePointers(), 2, 2400, 93600));
        r.check (step < 0.06f, "Stufen 2->12, Feedback 0->90 %: ohne Sprung (größter Schritt " + fmt (step, 4) + ")");
    }

    // Mono, Extremwerte, Stille
    {
        PhaserDsp::Settings s;
        s.mix = 1.0f; s.depth = 1.0f; s.rateHz = 10.0f; s.feedback = -0.9f; s.stages = 12;
        auto dsp = make (s, 1);
        auto mono = noise (1.0, sr, 1.0f, 1);
        run (*dsp, mono, s);
        r.check (allFinite (mono) && peak (mono) < 20.0f, "Mono, Extremwerte, lautes Rauschen: gültig (Spitze " + fmt (peak (mono)) + ")");

        auto dsp2 = make (s);
        auto quiet = silence (0.5, sr);
        run (*dsp2, quiet, s);
        r.check (peak (quiet) < 1.0e-6f, "Stille bleibt still");
    }

    // L/R gleich laut mit Standardwerten: Mono-Rauschen wie FH Inspect (Reset, 1 s Stille, 2 s Rauschen,
    // gemessen in der 2. Sekunde) und über einen ganzen LFO-Zyklus (1.0.0: 0,9 dB schief)
    {
        PhaserDsp::Settings s;
        auto lrDb = [&] (double seconds, int from)
        {
            PhaserDsp dsp;
            dsp.prepare (sr, 512, 2);
            Buffer x (2, (int) (sr * (1.0 + seconds)));
            x.clear();
            juce::Random rnd (42);
            for (int i = (int) sr; i < x.getNumSamples(); ++i)
            {
                const float v = (rnd.nextFloat() * 2.0f - 1.0f) * 0.1f;
                x.setSample (0, i, v);
                x.setSample (1, i, v);
            }
            run (dsp, x, s);
            return rmsDb (x, from, -1, 0) - rmsDb (x, from, -1, 1);
        };
        const float inspect = lrDb (2.0, 2 * (int) sr), cycle = lrDb (1.0 + 1.0 / s.rateHz, 2 * (int) sr);
        r.check (std::abs (inspect) < 0.2f, "Standardwerte, Fenster wie FH Inspect: L/R " + fmt (inspect, 2) + " dB");
        r.check (std::abs (cycle) < 0.2f, "Standardwerte, ganzer LFO-Zyklus: L/R " + fmt (cycle, 2) + " dB");
    }

    // Cutoff: Mitte des Hubs verschiebt die Kerbe (Depth 0, 4 Stufen, ohne Feedback: Kerbe = Cutoff)
    for (float cutoff : { 200.0f, 3000.0f })
    {
        PhaserDsp::Settings s;
        s.depth = 0.0f;
        s.feedback = 0.0f;
        s.stages = 4;
        s.mix = 0.5f;
        s.cutoffHz = cutoff;
        // bei 4 Stufen: Kerbe dort, wo jede Stufe 45° dreht -> f = fc * tan(22,5°) (bilinear, fast genau)
        const double t = std::tan (juce::MathConstants<double>::pi * cutoff / sr);
        const double notch = 2.0 * std::atan (t * std::tan (juce::MathConstants<double>::pi / 8.0)) * sr / juce::MathConstants<double>::twoPi;
        const float atNotch = responseDb (s, notch), away = responseDb (s, notch * 4.0);
        r.check (atNotch < -25.0f && away > -6.0f, "Cutoff " + String (juce::roundToInt (cutoff)) + " Hz: Kerbe bei " + String (juce::roundToInt (notch)) + " Hz ("
                 + fmt (atNotch, 1) + " dB, 2 Oktaven höher " + fmt (away, 1) + " dB)");
    }

    return r.finish();
}
