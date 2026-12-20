// OVNI VOX - moteur de voix studio : Supertonic 3 (flow matching + vocodeur, 44,1 kHz) via ONNX Runtime.
// onnxruntime est charge dynamiquement par chemin complet (livre dans le bundle du plugin).
// Aucune dependance JUCE : utilisable seul pour les tests.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "Voices.h"

namespace ovni
{
class StudioTts
{
public:
    StudioTts();
    ~StudioTts();

    // ortDir : dossier contenant onnxruntime.dll / libonnxruntime.so ; modelDir : dossier du modele
    bool load (const std::string& ortDir, const std::string& modelDir, int numThreads, std::string& err);
    bool isLoaded() const;

    // Synthese par lot : un rendu par texte (meme voix). lang = "fr" / "en".
    // speeds : debit par texte (1 = normal, duree native du modele divisee : aucun time-stretch) ;
    // steps : etapes de debruitage (qualite) ; seeds : graine par texte (rendu identique quel que soit le lot).
    // abort : verifie entre chaque etape (abandon immediat d'un rendu devenu inutile).
    std::vector<std::vector<float>> synth (const std::vector<std::string>& textsUtf8, const std::string& lang,
                                           const VoiceDef& voice, const std::vector<double>& speeds, int steps,
                                           const std::vector<uint32_t>& seeds, const std::function<bool()>& abort, std::string& err);

    // Duree native (secondes, debit 1) predite par le modele pour chaque texte : tres rapide (un seul petit reseau).
    std::vector<float> durations (const std::vector<std::string>& textsUtf8, const std::string& lang, const VoiceDef& voice, std::string& err);
    int sampleRate() const { return sr; }

    // fichiers du modele (chemin relatif dans modelDir, taille attendue en octets, 0 = inconnue)
    struct FileSpec { const char* path; long long size; };
    static const std::vector<FileSpec>& modelFiles();
    static const char* modelUrlBase();

    struct Impl;        // detail d'implementation (StudioTts.cpp)
private:
    std::unique_ptr<Impl> d;
    int sr = 44100;
};
} // namespace ovni
