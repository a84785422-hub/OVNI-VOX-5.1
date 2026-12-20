// OVNI VOX - moteur texte -> voix studio (Supertonic 3, 44,1 kHz) arrange en VOCAL LOOP ou en PRE-DROP sur le BPM.
// Aucun effet : la voix sort telle que le modele la produit. L'arrangement ne fait que placer, repeter et
// couper la voix sur la grille (montage), avec des fondus anti-clic de quelques millisecondes.
#pragma once
#include "../JuceIncludes.h"
#include "StudioTts.h"
#include "Voices.h"
#include "Enhance.h"
#include <atomic>
#include <map>
#include <string>
#include <vector>
#include <functional>

namespace ovni
{
struct Slice { int start = 0, end = 0; std::string label; };

struct Rendered
{
    std::vector<float> audio;
    std::vector<Slice> slices;
    double sampleRate = 44100.0, bpm = 150.0;
    int    totalSteps = 16;      // multiple de 16 (en doubles-croches)
    double stepSamples = 0.0;
    int    dropStep = -1;        // PRE-DROP : position du drop (doubles-croches), -1 = aucune
    bool   preview = false;      // rendu rapide en attendant la qualite finale
    bool   incomplete = false;   // rendu cacheOnly impossible (prises a calculer)
    std::string error;           // message si la generation a echoue
};

// Modes
enum VocalMode { kModeLoop = 0, kModePreDrop = 1 };
// VOCAL LOOP : placement
enum LoopFlow { kFlowBars = 0, kFlowNatural = 1, kFlowChop16 = 2, kFlowChop8 = 3, kFlowChop4 = 4 };
// PRE-DROP : forme de la montee
enum DropForm { kFormRoll = 0, kFormCut = 1, kFormHook = 2, kFormStop = 3 };

struct RenderParams
{
    int    lang = 0, gender = 0, voice = 0;
    double bpm = 150.0;
    double speed = 1.0;           // debit de parole de base (1 = normal)
    double swing = 0.0;
    double sampleRate = 44100.0;
    int    quality = 1;           // 0 RAPIDE, 1 STUDIO, 2 ULTRA (etapes de debruitage)
    bool   punch = false;         // ENERGIE FORT : phrases dites en exclamation (intonation native du modele)
    int    take = 0;              // prise (REGENERER) : autre interpretation, meme reglages
    int    mode = kModeLoop;
    // VOCAL LOOP
    int    loopBars = 0;          // 0 AUTO, sinon 1 / 2 / 4 / 8 mesures
    int    flow = kFlowBars;
    // PRE-DROP
    int    form = kFormRoll;
    int    buildBars = 1;         // index : 0 = 2, 1 = 4, 2 = 8 mesures de montee
    int    gap = 2;               // blanc avant le drop : 0 aucun, 1 = 1/16, 2 = 1/8, 3 = 1/4, 4 = 1/2 mesure
    bool   dropHit = true;        // dernier mot cale sur le temps 1 du drop (mesure en plus)
    int    rollWord = 0;          // 0 dernier mot, 1 premier mot
};

// Journal de diagnostic : %APPDATA%/OVNI VOX/ovnivox_log.txt
void ovniLog (const juce::String& msg);

class TtsEngine
{
public:
    TtsEngine();
    ~TtsEngine();

    // previewSteps > 0 : rendu volontairement rapide (apercu) ; sinon qualite de p.quality
    // cacheOnly : n'utilise que les prises deja calculees (rendu instantane) ; incomplete = true s'il en manque
    Rendered render (const std::string& text, const RenderParams&, const std::function<bool()>& shouldExit, int previewSteps = 0, bool cacheOnly = false);
    // Charge le moteur et le fait tourner une fois a vide (premiere generation instantanee ensuite)
    void warmUp (const std::function<bool()>& shouldExit);
    static int stepsFor (int quality) { return quality <= 0 ? 5 : quality == 1 ? 10 : 16; }

    juce::String getStatus() const { const juce::ScopedLock l (statusLock); return status; }
    static juce::File voicesDir();
    static juce::File modelDir();
    static juce::File engineDir();
    static bool isModelInstalled();

private:
    void setStatus (const juce::String& s) { const juce::ScopedLock l (statusLock); status = s; }
    bool ensureModel (const std::function<bool()>& shouldExit, std::string& err);
    bool downloadFile (const juce::String& url, const juce::File& dest, const juce::String& label, const std::function<bool()>& shouldExit);
    StudioTts* getEngine (std::string& err);

    juce::CriticalSection statusLock; juce::String status { "PRET" };
};
} // namespace ovni
