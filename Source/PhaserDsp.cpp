#include "PhaserDsp.h"

void PhaserDsp::prepare (double sr, int, int)
{
    sampleRate = sr;
    for (auto* v : { &depth, &stages, &feedback, &spread, &mix, &logCutoff })
        v->reset (sr, 0.05);
    reset();
}

void PhaserDsp::reset()
{
    for (auto& c : channels)
        c = {};
    // Start am Scheitel des LFO: dort liegen L und R (symmetrisch versetzt) auf derselben Frequenz
    phase = 0.25;
    for (auto* v : { &depth, &stages, &feedback, &spread, &mix, &logCutoff })
        v->setCurrentAndTargetValue (v->getTargetValue());
}

void PhaserDsp::process (juce::AudioBuffer<float>& buffer, const Settings& s)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin (2, buffer.getNumChannels());

    depth.setTargetValue (juce::jlimit (0.0f, 1.0f, s.depth));
    stages.setTargetValue ((float) juce::jlimit (2, maxStages, s.stages & ~1));
    feedback.setTargetValue (juce::jlimit (-0.9f, 0.9f, s.feedback));
    spread.setTargetValue (juce::jlimit (0.0f, 1.0f, s.spread));
    mix.setTargetValue (juce::jlimit (0.0f, 1.0f, s.mix));
    logCutoff.setTargetValue (std::log2 (juce::jlimit (40.0f, 10000.0f, s.cutoffHz)));
    if (! cutoffSet)
    {
        logCutoff.setCurrentAndTargetValue (logCutoff.getTargetValue());
        cutoffSet = true;
    }

    const double increment = juce::jlimit (0.0, 50.0, (double) s.rateHz) / sampleRate;
    const float piOverSr = (float) (juce::MathConstants<double>::pi / sampleRate);
    const float maxHz = (float) (sampleRate * 0.45);

    for (int i = 0; i < numSamples; ++i)
    {
        const float d = depth.getNextValue(), st = stages.getNextValue(), fb = feedback.getNextValue(),
                    sp = spread.getNextValue(), m = mix.getNextValue(), centre = std::exp2 (logCutoff.getNextValue());

        // Abgriff: zwischen den geraden Stufenzahlen überblenden
        const float pairs = st * 0.5f;
        const int lowPairs = juce::jlimit (1, maxStages / 2, (int) pairs);
        const float frac = juce::jlimit (0.0f, 1.0f, pairs - (float) lowPairs);
        const int lowTap = lowPairs * 2 - 1, highTap = juce::jmin (maxStages - 1, lowTap + 2);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);
            auto& c = channels[(size_t) ch];
            const float x = data[i];

            // Spread symmetrisch: L um -sp/4, R um +sp/4 versetzt (zusammen bis 180°), damit beide Seiten
            // gleich laut sind (1.0.0: nur R versetzt, L/R im Mittel 0,9 dB schief)
            const float offset = (ch == 1 ? 0.25f : -0.25f) * sp;
            const float hz = juce::jmin (maxHz, sweepHz (d, (float) phase + offset, centre));
            const float t = std::tan (piOverSr * hz);
            const float a = (t - 1.0f) / (t + 1.0f);

            float u = x + fb * c.last, tapLow = 0.0f, tapHigh = 0.0f;
            for (int k = 0; k <= highTap; ++k)
            {
                const float y = a * u + c.state[(size_t) k];
                c.state[(size_t) k] = u - a * y;
                u = y;
                if (k == lowTap) tapLow = y;
                if (k == highTap) tapHigh = y;
            }
            // nicht benutzte hintere Stufen weiterlaufen lassen, damit sie beim Zuschalten eingeschwungen sind
            for (int k = highTap + 1; k < maxStages; ++k)
            {
                const float y = a * u + c.state[(size_t) k];
                c.state[(size_t) k] = u - a * y;
                u = y;
            }

            const float wet = tapLow + frac * (tapHigh - tapLow);
            c.last = wet;
            data[i] = x + m * (wet - x);

            if (ch == 0)
                currentHz.store (hz, std::memory_order_relaxed);
        }

        phase += increment;
        if (phase >= 1.0)
            phase -= 1.0;
    }
}
