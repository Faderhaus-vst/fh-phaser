#include "PbPlugin.h"
#include "PhaserDsp.h"

using namespace juce;

/** FH Phaser: Rate, Depth, Stufen, Feedback, Spread, Mix - ohne Latenz. */
class PhaserProcessor : public pb::Processor
{
public:
    PhaserProcessor() : pb::Processor (createLayout()) {}

    static pb::Layout createLayout()
    {
        pb::Layout layout;
        layout.add (pb::floatParam ("rate", "param.rate", 0.02f, 10.0f, 0.4f, "Hz", 0.5f, 2));
        layout.add (pb::percentParam ("depth", "param.depth", 0.7f));
        layout.add (pb::choiceParam ("stages", "param.stages", { "2", "4", "6", "8", "10", "12" }, 1));
        layout.add (pb::floatParam ("feedback", "param.feedback", -90.0f, 90.0f, 40.0f, "%", 0.0f, 0));
        layout.add (pb::percentParam ("spread", "param.spread", 0.5f));
        layout.add (pb::percentParam ("mix", "param.mix", 0.5f));
        // ab 1.1.0 hinten angehängt; Standard 800 Hz = Mitte von 1.0.0
        layout.add (pb::floatParam ("cutoff", "param.cutoff", 40.0f, 10000.0f, PhaserDsp::centreHz, "Hz", 800.0f, 0));
        return layout;
    }

    StringArray getEditorParameters() const override { return { "rate", "depth", "cutoff", "stages", "feedback", "spread", "mix" }; }
    Point<int> getEditorSize() const override { return { 740, 340 }; }
    std::unique_ptr<Component> createDisplay() override;
    Colour getPluginColour() const override { return Colour (0xFF22B8C8); }
    // Stufen 2..12: das Kit macht daraus einen Rastregler ohne Sync (Schema 7a ⟨Stufen⟩, 6.8)
    // Werks-Presets: je Kategorie von sanft bis extrem. Nur Abweichungen vom Standard
    // (Rate 0,4 Hz, Depth 70 %, Cutoff 800 Hz, 4 Stufen, Feedback 40 %, Spread 50 %, Mix 50 %). Stufen: Index 0..5 = 2..12.
    std::vector<pb::Preset> getFactoryPresets() const override
    {
        return {
            { "Sanft", "Leichtes Kreisen",      { { "rate", 0.3f }, { "depth", 40 }, { "feedback", 20 }, { "mix", 35 } } },
            { "Sanft", "Klassisch",             { { "rate", 0.5f }, { "feedback", 50 } } },

            { "Gitarre", "Gitarre schwebt",     { { "rate", 0.8f }, { "depth", 80 }, { "feedback", 30 }, { "spread", 0 } } },
            { "Gitarre", "Funk",                { { "rate", 2 }, { "stages", 0 }, { "feedback", 60 }, { "cutoff", 1200 } } },

            { "Synth", "Pad-Wirbel",            { { "rate", 0.12f }, { "depth", 95 }, { "cutoff", 600 }, { "stages", 3 }, { "feedback", 70 }, { "spread", 70 } } },
            { "Synth", "Tiefe Kerben",          { { "rate", 0.2f }, { "depth", 90 }, { "stages", 5 }, { "feedback", 80 } } },

            { "Kreativ", "Blubbern",            { { "rate", 6 }, { "depth", 60 }, { "stages", 2 }, { "feedback", 70 } } },
            { "Kreativ", "Resonanzflug",        { { "rate", 0.05f }, { "depth", 100 }, { "cutoff", 2000 }, { "stages", 5 }, { "feedback", -90 } } },
        };
    }

    void prepareDsp (double newSampleRate, int maxBlockSize, int numChannels) override
    {
        dsp.prepare (newSampleRate, maxBlockSize, numChannels);
    }

    void resetDsp() override { dsp.reset(); }

    void processDsp (AudioBuffer<float>& buffer) override
    {
        dsp.process (buffer, currentSettings());
    }

    PhaserDsp::Settings currentSettings() const
    {
        PhaserDsp::Settings s;
        s.rateHz = param ("rate");
        s.depth = param ("depth");
        s.stages = 2 * ((int) param ("stages") + 1);
        s.feedback = param ("feedback") / 100.0f;
        s.spread = param ("spread");
        s.mix = param ("mix");
        s.cutoffHz = param ("cutoff");
        return s;
    }

    PhaserDsp dsp;
};

/** Anzeige: Frequenzgang in diesem Moment - die Kerben wandern mit dem LFO; der Bereich des Hubs ist hinterlegt. */
class PhaserDisplay : public pb::Display, private Timer
{
public:
    explicit PhaserDisplay (PhaserProcessor& p) : processor (p) { startTimerHz (30); }

    void paintBackground (Graphics& g, Rectangle<float> bounds, const ds::AluTheme& t, Colour) override
    {
        const auto area = bounds.reduced (0.0f, 12.0f);
        g.setFont (ds::alu::scaleFont());
        for (double hz : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
        {
            const bool major = hz == 100.0 || hz == 1000.0 || hz == 10000.0;
            g.setColour (major ? t.gridStrong : t.grid);
            g.fillRect (Rectangle<float> (xFor (area, hz), area.getY(), 1.0f, area.getHeight()));
            if (major)
            {
                g.setColour (t.scale);
                g.drawText (hz >= 1000.0 ? String ((int) (hz / 1000.0)) + "k" : String ((int) hz),
                            Rectangle<float> (xFor (area, hz) + 4.0f, area.getBottom() - 14.0f, 60.0f, 14.0f), Justification::left);
            }
        }
        for (float db : { 10.0f, -10.0f, -20.0f })
        {
            g.setColour (t.grid);
            g.fillRect (Rectangle<float> (area.getX(), yFor (area, db), area.getWidth(), 1.0f));
            g.setColour (t.scale);
            g.drawText (ds::alu::withRealMinus ((db > 0 ? "+" : "") + String ((int) db)),
                        Rectangle<float> (area.getX() + 8.0f, yFor (area, db) - 14.0f, 32.0f, 13.0f), Justification::centredLeft);
        }
        g.setColour (t.gridStrong);
        g.fillRect (Rectangle<float> (area.getX(), yFor (area, 0.0f), area.getWidth(), 1.0f));
    }

    void paintContent (Graphics& g, Rectangle<float> bounds, const ds::AluTheme&, Colour pc) override
    {
        const auto area = bounds.reduced (0.0f, 12.0f);
        const auto s = processor.currentSettings();
        const double sr = jmax (8000.0, processor.getProcessingSampleRate());

        // Hub des LFO
        const float lo = PhaserDsp::sweepHz (s.depth, 0.75f, s.cutoffHz), hi = PhaserDsp::sweepHz (s.depth, 0.25f, s.cutoffHz);
        g.setColour (pc.withAlpha (0.08f));
        g.fillRect (Rectangle<float>::leftTopRightBottom (xFor (area, lo), bounds.getY(), xFor (area, hi), bounds.getBottom()));

        const double corner = processor.dsp.getCurrentHz();
        Path curve;
        constexpr int points = 360;
        for (int i = 0; i <= points; ++i)
        {
            const double hz = loHz * std::pow (hiHz / loHz, (double) i / points);
            const float db = Decibels::gainToDecibels (PhaserDsp::magnitude (hz, sr, corner, s.stages, s.feedback, s.mix), -100.0f);
            const Point<float> pt (xFor (area, hz), yFor (area, db));
            i == 0 ? curve.startNewSubPath (pt) : curve.lineTo (pt);
        }

        Path fill (curve);
        fill.lineTo (area.getRight(), area.getBottom());
        fill.lineTo (area.getX(), area.getBottom());
        fill.closeSubPath();
        g.setColour (pc.withAlpha (0.16f));
        g.fillPath (fill);
        ds::alu::strokeGlow (g, curve, pc, 2.0f, 2.2f);

        // Statuszeile oben rechts (Schema 7a, Kit); links steht die dB-Skala
        const auto hzText = s.cutoffHz >= 1000.0f ? String (s.cutoffHz / 1000.0f, 1) + " kHz" : String (roundToInt (s.cutoffHz)) + " Hz";
        drawStatus (g, bounds, pb::tr ("display.status", s.stages, hzText));
    }

private:
    static constexpr float minDb = -30.0f, maxDb = 15.0f;
    static constexpr double loHz = 20.0, hiHz = 20000.0;

    static float xFor (Rectangle<float> area, double hz)
    {
        return area.getX() + area.getWidth() * (float) (std::log (hz / loHz) / std::log (hiHz / loHz));
    }

    static float yFor (Rectangle<float> area, float db)
    {
        return area.getY() + area.getHeight() * (maxDb - jlimit (minDb, maxDb, db)) / (maxDb - minDb);
    }

    void timerCallback() override { repaint(); }

    PhaserProcessor& processor;
};

std::unique_ptr<Component> PhaserProcessor::createDisplay() { return std::make_unique<PhaserDisplay> (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PhaserProcessor(); }
