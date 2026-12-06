#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <complex>

/** DSP von FH Phaser - ohne JUCE-Processor, damit der Test ihn direkt messen kann.
    Kette aus bis zu 12 Allpässen erster Ordnung, deren Eckfrequenz ein LFO um 800 Hz fährt (bis +-3 Oktaven).
    Alle 12 Stufen laufen immer; beim Umschalten der Stufenzahl wird zwischen den Abgriffen übergeblendet
    (kein Knacksen). Rückkopplung vom Ausgang der Kette auf ihren Eingang. Keine Verzögerungsleitung: Latenz 0. */
class PhaserDsp
{
public:
    static constexpr int maxStages = 12;
    static constexpr float centreHz = 800.0f;

    struct Settings
    {
        float rateHz = 0.4f;    // LFO-Geschwindigkeit
        float depth = 0.7f;     // 0..1: Hub bis +-3 Oktaven um 800 Hz
        int stages = 4;         // 2, 4, ... 12
        float feedback = 0.4f;  // -0,9..0,9
        float spread = 0.5f;    // 0..1: LFO rechts um bis zu 180° versetzt
        float mix = 0.5f;       // 0..1
        float cutoffHz = centreHz;  // Mitte des Hubs, 40 Hz .. 10 kHz
    };

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();

    /** Verarbeitet den Block an Ort und Stelle. Einstellungen werden pro Block übernommen und geglättet. */
    void process (juce::AudioBuffer<float>&, const Settings&);

    /** Aktuelle Eckfrequenz links (für die Anzeige). */
    float getCurrentHz() const noexcept { return currentHz.load(); }

    static float sweepHz (float depth, float phase, float centre = centreHz) noexcept
    {
        return centre * std::exp2 (3.0f * depth * std::sin (juce::MathConstants<float>::twoPi * phase));
    }

    /** Frequenzgang (Betrag) der ganzen Schaltung bei fester Eckfrequenz - für Anzeige und Test. */
    static float magnitude (double hz, double sampleRate, double cornerHz, int stages, float feedback, float mix)
    {
        const double t = std::tan (juce::MathConstants<double>::pi * cornerHz / sampleRate);
        const double a = (t - 1.0) / (t + 1.0);
        const auto z1 = std::polar (1.0, -juce::MathConstants<double>::twoPi * hz / sampleRate);   // z^-1
        const auto ap = (a + z1) / (1.0 + a * z1);
        const auto chain = std::pow (ap, stages);
        // Rückkopplung über ein Sample: y = A (x + fb z^-1 y)
        const auto wet = chain / (1.0 - (double) feedback * z1 * chain);
        return (float) std::abs ((1.0 - (double) mix) + (double) mix * wet);
    }

private:
    struct Channel
    {
        std::array<float, maxStages> state {};
        float last = 0.0f;
    };

    double sampleRate = 44100.0, phase = 0.0;
    std::array<Channel, 2> channels;
    juce::SmoothedValue<float> depth { 0.7f }, stages { 4.0f }, feedback { 0.4f }, spread { 0.5f }, mix { 0.5f }, logCutoff { 0.0f };
    std::atomic<float> currentHz { centreHz };
    bool cutoffSet = false;
};
