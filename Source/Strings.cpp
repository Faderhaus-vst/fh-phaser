// FH Phaser: Wörterbuch Englisch/Deutsch (Schlüssel, Englisch, Deutsch). Anleitung: FH Kit\I18N.md.
// Preset-Namen: Schlüssel = bisheriger deutscher Name (steht so in gespeicherten Projekten), nie ändern.
#include "PbI18n.h"

const pb::i18n::Table& pb::i18n::pluginStrings()
{
    static const Table table {
        // Parameter
        { "param.rate",      "Rate",      "Rate" },
        { "param.depth",     "Depth",     "Depth" },
        { "param.stages",    "Stages",    "Stufen" },
        { "display.status",  "{0} stages \xc2\xb7 {1}", "{0} Stufen \xc2\xb7 {1}" },
        { "param.feedback",  "Feedback",  "Feedback" },
        { "param.spread",    "Spread",    "Spread" },
        { "param.mix",       "Mix",       "Mix" },
        { "param.cutoff",    "Cutoff",    "Cutoff" },

        // Preset-Kategorie (nicht im Kit)
        { "Sanft",           "Gentle",    "Sanft" },

        // Werks-Presets (Kategorien Gitarre, Kreativ stehen im Kit)
        { "Leichtes Kreisen",  "Gentle Swirl",       "Leichtes Kreisen" },
        { "Klassisch",         "Classic",            "Klassisch" },
        { "Gitarre schwebt",   "Floating Guitar",    "Gitarre schwebt" },
        { "Pad-Wirbel",        "Pad Swirl",          "Pad-Wirbel" },
        { "Tiefe Kerben",      "Deep Notches",       "Tiefe Kerben" },
        { "Blubbern",          "Bubbling",           "Blubbern" },
        { "Resonanzflug",      "Resonance Flight",   "Resonanzflug" },
    };
    return table;
}
