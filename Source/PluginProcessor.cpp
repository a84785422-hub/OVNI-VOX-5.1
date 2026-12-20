#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace ovni
{
static const double kStepQ[] = { 0.5, 0.25, 0.125 };
static const int kPatLen[] = { 4, 6, 8, 12, 16 };

OvniVoxProcessor::OvniVoxProcessor()
    : juce::AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread ("OVNI generator"),
      apvts (*this, nullptr, "OVNI_VOX", createLayout())
{
    for (auto& s : stepSlice) s = 0;
    applyPreset (1);
    startThread (juce::Thread::Priority::normal);
    startTimerHz (20);
}

OvniVoxProcessor::~OvniVoxProcessor() { stopTimer(); signalThreadShouldExit(); notify(); stopThread (2000); }

juce::AudioProcessorValueTreeState::ParameterLayout OvniVoxProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout L;
    auto F = [&] (const char* id, const char* name, float a, float b, float def, float skew = 1.f, const char* unit = "", float step = 0.f)
    {
        NormalisableRange<float> r (a, b, step); if (skew != 1.f) r.setSkewForCentre (skew);
        const float span = b - a; const int dec = span >= 1000.f ? 0 : span >= 40.f ? 1 : 2;
        const juce::String u (unit);
        L.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes()
            .withLabel (u)
            .withStringFromValueFunction ([dec, u] (float v, int) { return juce::String (v, dec) + u; })
            .withValueFromStringFunction ([] (const juce::String& t) { return t.retainCharacters ("-0123456789.").getFloatValue(); })));
    };
    auto C = [&] (const char* id, const char* name, StringArray ch, int def) { L.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, ch, def)); };
    auto B = [&] (const char* id, const char* name, bool def) { L.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };

    C (ID::lang, "Langue", { "FRANCAIS", "ENGLISH" }, 0);
    C (ID::gender, "Genre", { "FEMME", "HOMME" }, 1);
    L.add (std::make_unique<AudioParameterInt> (ParameterID { ID::voiceIdx, 1 }, "Voix", 1, kVoicesPerGender, 1));
    F (ID::bpm, "BPM vocal", 60.f, 300.f, 150.f, 1.f, " bpm", 0.1f);
    B (ID::syncHost, "Sync BPM hote", true);
    F (ID::speed, "Vitesse", 0.7f, 1.6f, 1.0f, 1.f, " x", 0.01f);
    F (ID::swing, "Swing", 0.f, 1.f, 0.f);
    C (ID::quality, "Qualite", { "RAPIDE", "STUDIO", "ULTRA" }, 1);
    B (ID::punch, "Energie forte", false);
    C (ID::vocalMode, "Mode vocal", { "VOCAL LOOP", "VOCAL PRE-DROP" }, 0);
    C (ID::loopBars, "Loop longueur", { "AUTO", "1 MESURE", "2 MESURES", "4 MESURES", "8 MESURES" }, 0);
    C (ID::flow, "Loop placement", { "1 LIGNE = 1 MESURE", "NATUREL", "CHOP 1/16", "CHOP 1/8", "CHOP 1/4" }, 0);
    C (ID::dropForm, "Pre-drop forme", { "ROLL", "COUPE", "HOOK + ROLL", "FIN AU DROP" }, 0);
    C (ID::buildBars, "Pre-drop longueur", { "2 MESURES", "4 MESURES", "8 MESURES" }, 1);
    C (ID::dropGap, "Blanc avant drop", { "AUCUN", "1/16", "1/8", "1/4", "1/2" }, 2);
    B (ID::dropHit, "Mot sur le drop", true);
    C (ID::rollWord, "Mot du roll", { "DERNIER MOT", "PREMIER MOT" }, 0);

    C (ID::mode, "Lecture", { "PHRASE", "GROS BEAT" }, 0);
    C (ID::patLen, "Longueur", { "4", "6", "8", "12", "16" }, 4);
    C (ID::stepDiv, "Division", { "1/8", "1/16", "1/32" }, 1);
    F (ID::gate, "Gate", 0.05f, 1.f, 0.85f);
    F (ID::chance, "Probabilite", 0.f, 1.f, 1.f);
    F (ID::reverse, "Reverse", 0.f, 1.f, 0.f);
    F (ID::vocalLevel, "Niveau vocal", 0.f, 1.5f, 1.0f);
    F (ID::out, "Sortie", -24.f, 6.f, 0.f, 1.f, " dB", 0.1f);
    return L;
}

//==============================================================================
const char* OvniVoxProcessor::presetName (int i)
{
    static const char* n[] = { "STRAIGHT", "JUMPSTYLE 3-3-3-3-2-2", "GABBER ROLL", "HARDSTYLE OFFBEAT", "TEK SYNCOPE", "STUTTER", "RANDOM", "CHOP REVERSE" };
    return n[juce::jlimit (0, 7, i)];
}

void OvniVoxProcessor::applyPreset (int preset)
{
    int ns = 8; { auto v = getVocal(); if (v) ns = std::max (1, (int) v->slices.size()); }
    for (int i = 0; i < kSteps; ++i) stepSlice[(size_t) i] = 0;
    auto sl = [&] (int i, int k) { stepSlice[(size_t) i] = 1 + (k % ns); };
    switch (preset)
    {
        case 0: for (int i = 0; i < 16; ++i) sl (i, i); break;
        case 1: { const int hits[] = { 0, 3, 6, 9, 12, 14 }; int c = 0; for (int h : hits) sl (h, c++); break; }
        case 2: for (int i = 2; i < 16; i += 4) sl (i, i / 4); for (int i = 12; i < 16; ++i) sl (i, 3); break;
        case 3: for (int i = 2; i < 16; i += 4) sl (i, i / 4); sl (15, 7); break;
        case 4: { const int h[] = { 0, 3, 6, 8, 11, 14 }; int c = 0; for (int x : h) sl (x, c++); break; }
        case 5: for (int i = 0; i < 16; ++i) sl (i, i / 4); break;
        case 6: randomizePattern(); return;
        default: for (int i = 0; i < 16; ++i) sl (i, (i * 5) % std::max (1, ns)); break;
    }
}

void OvniVoxProcessor::randomizePattern()
{
    juce::Random r; int ns = 8; { auto v = getVocal(); if (v) ns = std::max (1, (int) v->slices.size()); }
    for (int i = 0; i < kSteps; ++i)
        stepSlice[(size_t) i] = r.nextFloat() < (i % 4 == 0 ? 0.8f : 0.5f) ? 1 + r.nextInt (ns) : 0;
}

//==============================================================================
double OvniVoxProcessor::effectiveBpm() const
{
    const double h = hostBpm.load();
    if (*P (ID::syncHost) > 0.5f && h > 20.0) return h;
    return (double) *P (ID::bpm);
}

OvniVoxProcessor::Snapshot OvniVoxProcessor::makeSnapshot() const
{
    Snapshot s; s.text = getText();
    auto I = [&] (const char* id, int hi) { return juce::jlimit (0, hi, (int) std::lround (P (id)->load())); };
    s.sp.lang = I (ID::lang, 1); s.sp.gender = I (ID::gender, 1); s.sp.voice = I (ID::voiceIdx, kVoicesPerGender) - 1;
    s.sp.bpm = std::round (effectiveBpm() * 10.0) / 10.0;
    s.sp.speed = *P (ID::speed); s.sp.swing = *P (ID::swing);
    s.sp.quality = I (ID::quality, 2); s.sp.punch = *P (ID::punch) > 0.5f;
    s.sp.mode = I (ID::vocalMode, 1); s.sp.loopBars = I (ID::loopBars, 4); s.sp.flow = I (ID::flow, 4);
    s.sp.form = I (ID::dropForm, 3); s.sp.buildBars = I (ID::buildBars, 2); s.sp.gap = I (ID::dropGap, 4);
    s.sp.dropHit = *P (ID::dropHit) > 0.5f; s.sp.rollWord = I (ID::rollWord, 1);
    s.sp.take = take.load();
    s.sp.sampleRate = sampleRate;
    return s;
}

size_t OvniVoxProcessor::signatureOf (const Snapshot& s) const
{
    size_t h = std::hash<std::string>() (s.text.toStdString());
    auto mix = [&] (double v) { h ^= std::hash<long long>() ((long long) std::llround (v * 1000.0)) + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2); };
    const auto& p = s.sp;
    for (double v : { (double) p.lang, (double) p.gender, (double) p.voice, p.bpm, p.speed, p.swing, p.sampleRate, (double) p.quality, p.punch ? 1.0 : 0.0,
                      (double) p.take, (double) p.mode, (double) p.loopBars, (double) p.flow, (double) p.form, (double) p.buildBars, (double) p.gap,
                      p.dropHit ? 1.0 : 0.0, (double) p.rollWord }) mix (v);
    return h;
}

void OvniVoxProcessor::pollFromMessageThread()
{
    auto snap = makeSnapshot();
    auto sig = signatureOf (snap);
    const double now = juce::Time::getMillisecondCounterHiRes();
    bool forced = forceRegen.exchange (false);
    if (sig != lastSig || forced) { lastSig = sig; lastChangeMs = now; dirty = true; if (forced) workSig = 0; }
    // le DAW n'a pas encore donne sa frequence : on attend (evite un rendu annule aussitot)
    const bool hostReady = prepared.load() || now - createdMs > 1500.0;
    if (dirty && hostReady && now - lastChangeMs > 90.0 && sig == workSig) dirty = false;   // deja fait ou en cours : on ne l annule pas
    if (dirty && hostReady && now - lastChangeMs > 90.0)
    {
        dirty = false; workSig = sig;
        { juce::ScopedLock sl (workLock); work = snap; }
        ++workSerial;                 // le rendu en cours (devenu inutile) s'arrete tout de suite
        generating = true; wake = true; notify();
    }
    if (pendingFlag.exchange (false))
    {
        { const juce::SpinLock::ScopedLockType l (vocalLock); vocal = vocalPending; }
        vocalRevision++;
    }
    { const juce::SpinLock::ScopedLockType l (vocalLock); retired.reset(); }   // liberation hors thread audio
}

void OvniVoxProcessor::publish (std::shared_ptr<const Rendered> r)
{
    { const juce::SpinLock::ScopedLockType l (vocalLock); vocalPending = std::move (r); }
    pendingFlag = true;
}

void OvniVoxProcessor::run()
{
    engine.warmUp ([this] { return threadShouldExit(); });   // moteur pret avant la premiere demande
    while (! threadShouldExit())
    {
        if (! wake.exchange (false)) { wait (-1); continue; }
        Snapshot s; int serial; { juce::ScopedLock sl (workLock); s = work; serial = workSerial.load(); }
        auto stale = [this, serial] { return threadShouldExit() || workSerial.load() != serial; };
        const auto txt = s.text.toStdString();
        // 1) tout est deja en cache (changement de BPM, de forme, de blanc...) : rendu instantane
        auto r = std::make_shared<Rendered> (engine.render (txt, s.sp, stale, 0, true));
        if (stale()) continue;
        if (r->incomplete)
        {
            // 2) apercu rapide (5 etapes) pour entendre tout de suite, 3) puis qualite finale
            if (TtsEngine::stepsFor (s.sp.quality) > 5)
            {
                auto pv = std::make_shared<Rendered> (engine.render (txt, s.sp, stale, 5));
                if (stale()) continue;
                publish (pv);
            }
            r = std::make_shared<Rendered> (engine.render (txt, s.sp, stale, 0));
            if (stale()) continue;
        }
        publish (r);
        if (workSerial.load() == serial) generating = false;
    }
}

bool OvniVoxProcessor::exportWav (const juce::File& f) const
{
    auto v = getVocal();
    if (! v || v->audio.empty()) return false;
    f.getParentDirectory().createDirectory(); f.deleteFile();
    juce::AudioBuffer<float> buf (1, (int) v->audio.size());
    buf.copyFrom (0, 0, v->audio.data(), (int) v->audio.size());
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (new juce::FileOutputStream (f));
    if (! static_cast<juce::FileOutputStream*> (os.get())->openedOk()) return false;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), v->sampleRate, 1, 24, {}, 0));
    if (w == nullptr) return false;
    os.release();
    return w->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
}

juce::String OvniVoxProcessor::suggestedFileName() const
{
    auto v = getVocal();
    juce::String words; for (auto& t : juce::StringArray::fromTokens (getText(), " \n\r\t,.;:!?", "")) if (t.isNotEmpty() && words.length() < 24) words << (words.isEmpty() ? "" : "_") << t;
    words = words.retainCharacters ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-");
    const bool drop = (int) std::lround (P (ID::vocalMode)->load()) == 1;
    return juce::String ("OVNI_VOX_") + (drop ? "PREDROP_" : "LOOP_") + juce::String (v ? v->bpm : effectiveBpm(), 0) + "BPM_"
           + (words.isEmpty() ? juce::String ("vocal") : words) + "_" + juce::Time::getCurrentTime().formatted ("%H%M%S") + ".wav";
}

//==============================================================================
void OvniVoxProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr; prepared = true;
    smOut.reset (sr, 0.02); smOut.setCurrentAndTargetValue (1.f);
    for (auto& p : players) p.active = false;
    lastStepIdx = -999999; internalRun = false; heldNotes = 0; oneShotActive = false;
    // pas de "dirty" ici : les DAW rappellent prepareToPlay souvent, ce qui annulait la generation en cours.
    // Un vrai changement de frequence modifie la signature et relance le rendu tout seul.
}

void OvniVoxProcessor::triggerSlice (int idx, double stepSamples, bool reverse)
{
    if (! cur || idx < 0 || idx >= (int) cur->slices.size()) return;
    const auto& s = cur->slices[(size_t) idx];
    for (auto& p : players) p.release (64);
    auto& pl = players[(size_t) nextPlayer]; nextPlayer = (nextPlayer + 1) % (int) players.size();
    const int gate = (int) (stepSamples * (double) *P (ID::gate));
    pl.begin (cur->audio.data(), (int) cur->audio.size(), s.start, s.end - s.start, reverse, gate);
    playingSlice = idx;
}

void OvniVoxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    buffer.clear();
    const double sr = sampleRate;

    // nouveau vocal ?
    if (vocalRevision.load() != curRevision)
    {
        if (vocalLock.tryEnter())
        {
            retired = cur; cur = vocal; curRevision = vocalRevision.load(); vocalLock.exit();
            for (auto& p : players) p.active = false;
        }
    }

    // transport hote
    bool hostPlaying = false; double ppq = 0.0; double bpm = (double) *P (ID::bpm);
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) { hostBpm = *b; }
            hostPlaying = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    const bool sync = *P (ID::syncHost) > 0.5f;
    if (sync && hostBpm.load() > 20.0) bpm = hostBpm.load();
    const bool beatMode = (int) *P (ID::mode) == 1;
    const int patLen = kPatLen[juce::jlimit (0, 4, (int) *P (ID::patLen))];
    const double stepQ = kStepQ[juce::jlimit (0, 2, (int) *P (ID::stepDiv))];
    const double qPerSample = bpm / 60.0 / sr;
    const double stepSamples = stepQ / qPerSample;
    const float chance = *P (ID::chance), revP = *P (ID::reverse);
    const float vocalLevel = *P (ID::vocalLevel);

    // MIDI
    std::vector<std::pair<int, juce::MidiMessage>> events;
    for (const auto meta : midi) events.emplace_back (meta.samplePosition, meta.getMessage());
    size_t ei = 0;

    const int audition = auditionRequest.exchange (-1);
    const double spqVocal = cur ? cur->stepSamples * 4.0 : 0.0;   // echantillons par noire du vocal
    const double phraseQ = cur ? (double) cur->totalSteps / 4.0 : 4.0;

    float* L = buffer.getWritePointer (0); float* R = buffer.getWritePointer (1);
    fxTmp.setSize (2, n, false, false, true);
    float* vl = fxTmp.getWritePointer (0); float* vr = fxTmp.getWritePointer (1);

    const bool useHostClock = hostPlaying && sync;

    // Lecture du DAW sans SYNC HOTE : la phrase boucle librement tant que le transport tourne
    freeLoop = hostPlaying && ! sync && ! beatMode;
    if (freeLoop && ! hostWasPlaying && cur) { oneShotActive = true; oneShotPos = 0; }
    if (! hostPlaying && hostWasPlaying && ! previewOn.load()) { oneShotActive = false; if (beatMode && heldNotes == 0) { internalRun = false; for (auto& p : players) p.release(); } }
    hostWasPlaying = hostPlaying;

    // ECOUTER (bouton) : marche / arret, sans transport ni MIDI
    if (previewReq.exchange (false))
    {
        if (previewOn.load()) { previewOn = false; oneShotActive = false; internalRun = false; for (auto& p : players) p.release(); }
        else if (cur && ! useHostClock)
        {
            previewOn = true;
            if (beatMode) { internalRun = true; internalPpq = 0.0; lastStepIdx = -999999; }
            else { oneShotActive = true; oneShotPos = 0; }
        }
    }

    for (int i = 0; i < n; ++i)
    {
        while (ei < events.size() && events[ei].first <= i)
        {
            const auto& mm = events[ei].second;
            if (mm.isNoteOn())
            {
                ++heldNotes;
                if (! beatMode && ! useHostClock && cur) { oneShotActive = true; oneShotPos = 0; }
                if (beatMode && ! useHostClock && ! internalRun) { internalRun = true; internalPpq = 0.0; lastStepIdx = -999999; }
            }
            else if (mm.isNoteOff()) { heldNotes = std::max (0, heldNotes - 1); if (heldNotes == 0 && beatMode && ! useHostClock && ! previewOn.load()) { internalRun = false; for (auto& p : players) p.release(); } }
            else if (mm.isAllNotesOff() || mm.isAllSoundOff()) { heldNotes = 0; internalRun = false; for (auto& p : players) p.release(); }
            ++ei;
        }

        float vocalSample = 0.f;
        if (audition >= 0 && i == 0) { const double ss = std::max (1.0, stepSamples); triggerSlice (audition, ss * 16.0, false); }

        if (cur && ! cur->audio.empty())
        {
            if (! beatMode)
            {
                if (useHostClock)    // boucle verrouillee sur la grille de l'hote
                {
                    double q = std::fmod (std::max (0.0, ppq + i * qPerSample), phraseQ);
                    double sp = q * spqVocal; int i0 = (int) sp; double fr = sp - i0;
                    int N = (int) cur->audio.size(); i0 = std::clamp (i0, 0, N - 1); int i1 = std::min (N - 1, i0 + 1);
                    vocalSample = (float) (cur->audio[(size_t) i0] * (1.0 - fr) + cur->audio[(size_t) i1] * fr);
                    phrasePos = (float) (sp / (double) N);
                    oneShotActive = false;
                    // tranche courante
                    int sIdx = -1; for (size_t k = 0; k < cur->slices.size(); ++k) if (i0 >= cur->slices[k].start && i0 < cur->slices[k].end) { sIdx = (int) k; break; }
                    playingSlice = sIdx;
                }
                else if (oneShotActive)
                {
                    int N = (int) cur->audio.size(); int i0 = (int) oneShotPos;
                    if (i0 >= N - 1)
                    {
                        if (freeLoop) oneShotPos = 0;   // boucle tant que le DAW joue
                        else { oneShotActive = false; phrasePos = -1.f; previewOn = false; }
                    }
                    else { vocalSample = cur->audio[(size_t) i0]; phrasePos = (float) (oneShotPos / N); oneShotPos += 1.0;
                           int sIdx = -1; for (size_t k = 0; k < cur->slices.size(); ++k) if (i0 >= cur->slices[k].start && i0 < cur->slices[k].end) { sIdx = (int) k; break; }
                           playingSlice = sIdx; }
                }
                else if (audition < 0) { phrasePos = -1.f; }
            }
            else
            {
                const bool run = useHostClock || internalRun;
                if (run)
                {
                    double q = useHostClock ? ppq + i * qPerSample : internalPpq;
                    if (! useHostClock) internalPpq += qPerSample;
                    long long stepIdx = (long long) std::floor (q / stepQ + 1e-9);
                    if (stepIdx != lastStepIdx)
                    {
                        lastStepIdx = stepIdx;
                        int ps = (int) (((stepIdx % patLen) + patLen) % patLen);
                        playingStep = ps;
                        const int s = stepSlice[(size_t) ps].load();
                        if (s > 0 && rnd() <= chance) triggerSlice ((s - 1) % std::max (1, (int) cur->slices.size()), stepSamples, rnd() < revP);
                        else if (s > 0) { for (auto& p : players) p.release (96); }
                    }
                }
                else { playingStep = -1; lastStepIdx = -999999; }
                for (auto& p : players) vocalSample += p.tick();
            }
        }

        vl[i] = vr[i] = vocalSample * vocalLevel;
    }
    if (! beatMode) { for (int i = 0; i < n; ++i) { float s = 0; for (auto& p : players) s += p.tick(); vl[i] += s * vocalLevel; vr[i] += s * vocalLevel; } }

    const float og = juce::Decibels::decibelsToGain (P (ID::out)->load());
    for (int i = 0; i < n; ++i)
    {
        // limiteur doux, transparent sous -1 dBFS
        auto soft = [] (float x) { const float t = 0.89f; const float a = std::fabs (x); return a <= t ? x : std::copysign (t + (1.f - t) * std::tanh ((a - t) / (1.f - t)), x); };
        L[i] = soft (vl[i] * og); R[i] = soft (vr[i] * og);
    }
}

//==============================================================================
juce::AudioProcessorEditor* OvniVoxProcessor::createEditor() { return new OvniVoxEditor (*this); }

void OvniVoxProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    juce::ValueTree extra ("EXTRA");
    extra.setProperty ("text", getText(), nullptr); extra.setProperty ("take", take.load(), nullptr);
    juce::String ss;
    for (int i = 0; i < kSteps; ++i) ss << stepSlice[(size_t) i].load() << ",";
    extra.setProperty ("steps", ss, nullptr); extra.setProperty ("uiScale", (double) uiScale.load(), nullptr);
    state.removeChild (state.getChildWithName ("EXTRA"), nullptr);
    state.appendChild (extra, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void OvniVoxProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (! state.isValid()) return;
        auto extra = state.getChildWithName ("EXTRA");
        if (extra.isValid())
        {
            setText (extra.getProperty ("text", getText()).toString());
            take = (int) extra.getProperty ("take", 0);
            auto ss = juce::StringArray::fromTokens (extra.getProperty ("steps").toString(), ",", "");
            for (int i = 0; i < kSteps && i < ss.size(); ++i) stepSlice[(size_t) i] = ss[i].getIntValue();
            uiScale = (float) juce::jlimit (0.7, 1.4, (double) extra.getProperty ("uiScale", 1.0));
            state.removeChild (extra, nullptr);
        }
        apvts.replaceState (state);
        forceRegen = true;
    }
}
} // namespace ovni

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ovni::OvniVoxProcessor(); }
