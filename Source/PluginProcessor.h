#pragma once
#include "JuceIncludes.h"
#include <atomic>
#include <array>
#include <memory>
#include "Core/TtsEngine.h"

namespace ovni
{
namespace ID
{
#define OVNI_ID(n) static constexpr const char* n = #n;
OVNI_ID(lang) OVNI_ID(gender) OVNI_ID(voiceIdx) OVNI_ID(bpm) OVNI_ID(syncHost) OVNI_ID(speed) OVNI_ID(swing)
OVNI_ID(quality) OVNI_ID(punch) OVNI_ID(vocalMode) OVNI_ID(loopBars) OVNI_ID(flow)
OVNI_ID(dropForm) OVNI_ID(buildBars) OVNI_ID(dropGap) OVNI_ID(dropHit) OVNI_ID(rollWord)
OVNI_ID(mode) OVNI_ID(patLen) OVNI_ID(stepDiv) OVNI_ID(gate) OVNI_ID(chance) OVNI_ID(reverse)
OVNI_ID(vocalLevel) OVNI_ID(out)
#undef OVNI_ID
}

static constexpr int kSteps = 16;

class OvniVoxProcessor : public juce::AudioProcessor, private juce::Thread, private juce::Timer
{
public:
    OvniVoxProcessor();
    ~OvniVoxProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "OVNI VOX"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //--- partage UI / audio
    juce::AudioProcessorValueTreeState apvts;
    void setText (const juce::String& t) { { juce::ScopedLock sl (textLock); text = t; } textRevision++; }
    juce::String getText() const { juce::ScopedLock sl (textLock); return text; }
    std::shared_ptr<const Rendered> getVocal() const { const juce::SpinLock::ScopedLockType l (vocalLock); return vocal; }
    int getVocalRevision() const { return vocalRevision.load(); }
    void requestRegenerate() { ++take; forceRegen = true; }
    void requestPreview() { previewReq = true; }      // ECOUTER : joue la phrase sans transport ni MIDI
    bool isPreviewing() const { return previewOn.load(); }
    std::atomic<bool> previewReq { false }, previewOn { false };
    bool hostWasPlaying = false, freeLoop = false;   // nouvelle prise (autre interpretation)
    std::atomic<int> take { 0 };
    juce::String getEngineStatus() const { return engine.getStatus(); }
    // ecrit le vocal courant en WAV 24 bits (frequence de l'hote) ; renvoie false s'il n'y a rien a ecrire
    bool exportWav (const juce::File& f) const;
    juce::String suggestedFileName() const;
    std::atomic<float> uiScale { 1.0f };

    // sequenceur
    std::array<std::atomic<int>, kSteps> stepSlice;
    void applyPreset (int preset);
    void randomizePattern();
    static const char* presetName (int i);
    static int numPresets() { return 8; }

    // indicateurs pour l'UI
    std::atomic<int> playingSlice { -1 }, playingStep { -1 };
    std::atomic<float> phrasePos { -1.f };
    std::atomic<int> auditionRequest { -1 };
    std::atomic<double> hostBpm { 0.0 };
    std::atomic<bool> generating { false };

    void pollFromMessageThread();   // appele par l'UI / timer (message thread)

private:
    void run() override;
    void timerCallback() override { pollFromMessageThread(); }
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    double effectiveBpm() const;
    struct Snapshot { juce::String text; RenderParams sp; };
    Snapshot makeSnapshot() const;
    size_t signatureOf (const Snapshot&) const;

    juce::CriticalSection textLock; juce::String text { juce::CharPointer_UTF8 ("On monte encore plus haut\nPersonne peut nous arr\xc3\xaater\nTout le monde l\xc3\xa8ve les mains\nC'est maintenant !") };
    TtsEngine engine;
    std::atomic<int> textRevision { 0 };
    mutable juce::SpinLock vocalLock;
    std::shared_ptr<const Rendered> vocal, vocalPending, retired;
    std::atomic<int> vocalRevision { 0 };
    std::atomic<bool> pendingFlag { false }, forceRegen { false }, wake { false };
    std::atomic<int> workSerial { 0 };   // chaque nouvelle demande annule le rendu en cours
    void publish (std::shared_ptr<const Rendered> r);
    Snapshot work; juce::CriticalSection workLock;
    size_t lastSig = 0; double lastChangeMs = 0; bool dirty = true;
    std::atomic<double> sampleRate { 44100.0 };
    std::atomic<bool> prepared { false };
    size_t workSig = 0; double createdMs = juce::Time::getMillisecondCounterHiRes();

    // audio-thread
    struct Player
    {
        const float* data = nullptr; int n = 0; int start = 0, len = 0, off = 0; bool rev = false, active = false; int rel = -1, relLen = 96, gateLen = 0;
        void begin (const float* d, int total, int s, int l, bool r, int gate) { data = d; n = total; start = s; len = std::max (1, l); off = 0; rev = r; active = true; rel = -1; gateLen = gate; }
        void release (int samples = 96) { if (active && rel < 0) { rel = 0; relLen = samples; } }
        inline float tick()
        {
            if (! active || data == nullptr) return 0.f;
            if (off >= len || (gateLen > 0 && off >= gateLen && rel < 0)) { if (rel < 0) { rel = 0; relLen = 48; } }
            int idx = rev ? (start + len - 1 - off) : (start + off);
            float s = (idx >= 0 && idx < n) ? data[idx] : 0.f;
            float env = std::min (1.f, (float) (off + 1) / 48.f);
            if (rel >= 0) { env *= 1.f - (float) rel / (float) relLen; if (++rel >= relLen) active = false; }
            if (off >= len + relLen) active = false;
            ++off;
            return s * env;
        }
    };
    std::shared_ptr<const Rendered> cur;   // copie locale du thread audio
    int curRevision = -1;
    std::array<Player, 3> players; int nextPlayer = 0;
    double internalPpq = 0.0; bool internalRun = false; int heldNotes = 0; long long lastStepIdx = -999999;
    bool oneShotActive = false; double oneShotPos = 0;
    uint32_t rngState = 0x1234567u;
    inline float rnd() { rngState ^= rngState << 13; rngState ^= rngState >> 17; rngState ^= rngState << 5; return (rngState & 0xFFFFFF) / 16777216.f; }

    juce::SmoothedValue<float> smOut;
    juce::AudioBuffer<float> fxTmp;

    void triggerSlice (int sliceIdx, double stepSamples, bool reverse);
    std::atomic<float>* P (const char* id) const { return apvts.getRawParameterValue (id); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OvniVoxProcessor)
};
} // namespace ovni
