// OVNI VOX - catalogue des voix studio (modele Supertonic 3, 44,1 kHz, licence : voir README)
// 10 voix FEMME + 10 voix HOMME, identiques en francais et en anglais (modele multilingue).
// Les 5 premieres de chaque genre sont les voix d'origine du modele ; les 5 suivantes sont des
// voix composees (moyenne de deux empreintes de voix) : timbre nouveau, meme qualite studio,
// aucun traitement audio.
#pragma once

namespace ovni
{
struct VoiceDef
{
    const char* name;      // nom affiche
    const char* styleA;    // empreinte de voix principale (fichier voice_styles/<nom>.json)
    const char* styleB;    // seconde empreinte (nullptr = voix d'origine)
    float mixB;            // part de la seconde empreinte (0..1)
    const char* colour;    // description courte du timbre
};

static constexpr int kVoicesPerGender = 10;
static constexpr int kNumLangs = 2;        // 0 = francais, 1 = anglais

// [genre 0 femme / 1 homme][index] - meme catalogue pour les deux langues
inline const VoiceDef& voiceDef (int /*lang*/, int gender, int idx)
{
    static const VoiceDef table[2][kVoicesPerGender] =
    {
        {   // FEMME
            { "LUNA",  "F1", nullptr, 0.0f, "medium, claire" },
            { "NORA",  "F2", nullptr, 0.0f, "aigue, brillante" },
            { "ALIX",  "F3", nullptr, 0.0f, "medium, neutre" },
            { "MAYA",  "F4", nullptr, 0.0f, "aigue, douce" },
            { "IRIS",  "F5", nullptr, 0.0f, "grave, chaude" },
            { "ELLA",  "F1", "F3",    0.5f, "medium, ronde" },
            { "JADE",  "F2", "F4",    0.5f, "tres aigue, lumineuse" },
            { "ROSE",  "F3", "F5",    0.5f, "medium-grave, veloutee" },
            { "LENA",  "F1", "F4",    0.5f, "medium-aigue, nette" },
            { "ZOE",   "F2", "F5",    0.5f, "grave, timbree" }
        },
        {   // HOMME
            { "LEO",    "M1", nullptr, 0.0f, "medium, claire" },
            { "MARC",   "M2", nullptr, 0.0f, "grave, brillante" },
            { "HUGO",   "M3", nullptr, 0.0f, "medium-grave, posee" },
            { "SACHA",  "M4", nullptr, 0.0f, "medium, chaude" },
            { "VICTOR", "M5", nullptr, 0.0f, "tres grave, chaude" },
            { "ADAM",   "M1", "M3",    0.5f, "medium, ronde" },
            { "NOAH",   "M2", "M4",    0.5f, "medium-grave, chaude" },
            { "ENZO",   "M3", "M5",    0.5f, "grave, profonde" },
            { "MILO",   "M1", "M4",    0.5f, "medium, souple" },
            { "RAY",    "M2", "M5",    0.5f, "tres grave, timbree" }
        }
    };
    auto cl = [] (int v, int hi) { return v < 0 ? 0 : (v > hi ? hi : v); };
    return table[cl (gender, 1)][cl (idx, kVoicesPerGender - 1)];
}
} // namespace ovni
