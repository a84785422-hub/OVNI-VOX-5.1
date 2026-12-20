// Test hors-ligne : rend chaque mode / forme / langue / genre, ecrit le WAV + un JSON de controle,
// puis verifie le plugin complet (processBlock) en lecture PHRASE et GROS BEAT.
// Usage : ovni_audiotest <dossier> [rapide]
#include "../Source/JuceIncludes.h"
#include "PluginProcessor.h"
#include <cstdio>
using namespace ovni;

static void writeWav (const juce::File& f, const std::vector<float>& a, double sr)
{
    f.deleteFile(); juce::WavAudioFormat w;
    std::unique_ptr<juce::AudioFormatWriter> wr (w.createWriterFor (new juce::FileOutputStream (f), sr, 1, 24, {}, 0));
    juce::AudioBuffer<float> b (1, (int) a.size()); b.copyFrom (0, 0, a.data(), (int) a.size());
    if (wr) wr->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

static int dumpCase (TtsEngine& e, const juce::File& dir, const std::string& name, const std::string& text, RenderParams p)
{
    const double t0 = juce::Time::getMillisecondCounterHiRes();
    auto r = e.render (text, p, [] { return false; });
    const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
    const double t1 = juce::Time::getMillisecondCounterHiRes();
    auto r2 = e.render (text, p, [] { return false; }, 0, true);   // 2e rendu : doit sortir du cache
    const double ms2 = juce::Time::getMillisecondCounterHiRes() - t1;
    long nan = 0; double peak = 0; for (float x : r.audio) { if (! std::isfinite (x)) ++nan; peak = std::max (peak, (double) std::fabs (x)); }
    const bool same = r2.audio == r.audio && ! r2.incomplete;
    printf ("%-30s %6.0f ms  cache %5.1f ms %s  len=%.2fs steps=%d drop=%d slices=%zu peak=%.3f nan=%ld %s\n", name.c_str(), ms, ms2, same ? "IDENTIQUE" : "DIFFERENT",
            r.audio.size() / r.sampleRate, r.totalSteps, r.dropStep, r.slices.size(), peak, nan, r.error.c_str());
    writeWav (dir.getChildFile (name + ".wav"), r.audio, r.sampleRate);
    juce::String js; js << "{\"bpm\":" << r.bpm << ",\"sr\":" << r.sampleRate << ",\"totalSteps\":" << r.totalSteps << ",\"stepSamples\":" << r.stepSamples
                        << ",\"dropStep\":" << r.dropStep << ",\"n\":" << (int) r.audio.size() << ",\"ms\":" << ms << ",\"slices\":[";
    for (size_t i = 0; i < r.slices.size(); ++i) js << (i ? "," : "") << "[" << r.slices[i].start << "," << r.slices[i].end << "," << juce::JSON::toString (juce::String::fromUTF8 (r.slices[i].label.c_str())) << "]";
    js << "]}";
    dir.getChildFile (name + ".json").replaceWithText (js);
    return (nan > 0 || peak < 0.05 || ! r.error.empty() || ! same) ? 1 : 0;
}

static int pluginCase (OvniVoxProcessor& p, const char* name, double seconds)
{
    const int r0 = p.getVocalRevision();
    for (int i = 0; i < 6000; ++i) { p.pollFromMessageThread(); juce::Thread::sleep (10); auto v = p.getVocal(); if (p.getVocalRevision() != r0 && v && ! v->preview && ! p.generating.load()) break; }
    const double sr = 44100.0; juce::AudioBuffer<float> blk (2, 512); long nan = 0; double peak = 0; const int total = (int) (sr * seconds);
    for (int pos = 0; pos < total; pos += 512)
    {
        juce::MidiBuffer mb; if (pos == 0) mb.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
        p.processBlock (blk, mb);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) { float x = blk.getSample (c, i); if (! std::isfinite (x)) ++nan; peak = std::max (peak, (double) std::fabs (x)); }
    }
    printf ("PLUGIN %-22s peak=%.3f nan=%ld\n", name, peak, nan);
    return (nan > 0 || peak < 0.05 || peak > 1.0001) ? 1 : 0;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::File dir (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "out")); dir.createDirectory();
    const bool quick = argc > 2;
    int bad = 0; TtsEngine e;
    const std::string fr = "On monte encore plus haut\nPersonne peut nous arreter\nTout le monde leve les mains\nC'est maintenant !";
    const std::string en = "We keep rising to the top\nNobody can hold us down\nEverybody hands up\nRight now!";
    const double w0 = juce::Time::getMillisecondCounterHiRes();
    e.warmUp ([] { return false; });
    printf ("warmUp %.0f ms\n", juce::Time::getMillisecondCounterHiRes() - w0);
    RenderParams b; b.bpm = 140; b.gender = 1; b.voice = 0;
    // VOCAL LOOP : tous les placements
    const char* flows[] = { "barres", "naturel", "chop16", "chop8", "chop4" };
    for (int f = 0; f < 5; ++f) { auto p = b; p.flow = f; bad += dumpCase (e, dir, std::string ("loop_fr_h_") + flows[f], fr, p); if (quick && f > 0) break; }
    { auto p = b; p.lang = 1; p.gender = 0; p.voice = 2; bad += dumpCase (e, dir, "loop_en_f_barres", en, p); }
    { auto p = b; p.bpm = 90; p.loopBars = 2; bad += dumpCase (e, dir, "loop_fr_h_90bpm_2mes", fr, p); }
    { auto p = b; p.punch = true; p.gender = 0; p.voice = 4; bad += dumpCase (e, dir, "loop_fr_f_energie", fr, p); }
    // PRE-DROP : toutes les formes
    const char* forms[] = { "roll", "coupe", "hookroll", "finaudrop" };
    for (int f = 0; f < 4; ++f) { auto p = b; p.mode = kModePreDrop; p.form = f; bad += dumpCase (e, dir, std::string ("drop_fr_h_") + forms[f], fr, p); if (quick && f > 1) break; }
    { auto p = b; p.mode = kModePreDrop; p.lang = 1; p.gender = 0; p.voice = 2; p.buildBars = 2; bad += dumpCase (e, dir, "drop_en_f_roll_8mes", en, p); }
    { auto p = b; p.mode = kModePreDrop; p.form = kFormCut; p.gap = 4; p.dropHit = false; bad += dumpCase (e, dir, "drop_fr_h_coupe_gap12_nohit", fr, p); }
    { auto p = b; p.mode = kModePreDrop; p.buildBars = 0; p.rollWord = 1; p.bpm = 174; bad += dumpCase (e, dir, "drop_fr_h_roll_2mes_174", fr, p); }
    { auto p = b; p.quality = 0; bad += dumpCase (e, dir, "q_rapide", fr, p); }
    { auto p = b; p.quality = 2; bad += dumpCase (e, dir, "q_ultra", fr, p); }
    { auto p = b; bad += dumpCase (e, dir, "one_line", "Yeah", p); }
    { auto p = b; bad += dumpCase (e, dir, "accents_fr", "\xc3\x87" "a br\xc3\xbble, on s'\xc3\xa9l\xc3\xa8ve\n\xc3\x80 fond jusqu'\xc3\xa0 l'\xc3\xa9t\xc3\xa9 !", p); }
    { auto p = b; p.mode = kModePreDrop; bad += dumpCase (e, dir, "drop_one_word", "Go", p); }
    { auto p = b; auto r = e.render ("  \n\n ", p, [] { return false; }); printf ("texte vide -> %s\n", r.audio.empty() ? "aucun son (OK)" : "SON ?"); if (! r.audio.empty()) ++bad; }
    if (! quick)
    {   // plugin complet
        OvniVoxProcessor p; p.prepareToPlay (44100.0, 512);
        auto set = [&] (const char* id, float v) { auto* pa = p.apvts.getParameter (id); pa->setValueNotifyingHost (pa->convertTo0to1 (v)); };
        set (ID::syncHost, 0.f); set (ID::bpm, 140.f); p.setText (juce::String (fr));
        bad += pluginCase (p, "loop phrase", 8.0);
        set (ID::mode, 1.f); bad += pluginCase (p, "loop gros beat", 6.0);
        set (ID::mode, 0.f); set (ID::vocalMode, 1.f); bad += pluginCase (p, "predrop phrase", 10.0);
        juce::File wf = dir.getChildFile ("export.wav"); printf ("export %s\n", p.exportWav (wf) ? "OK" : "ECHEC");
    }
    printf (bad ? "ECHEC (%d)\n" : "OK\n", bad); return bad;
}
