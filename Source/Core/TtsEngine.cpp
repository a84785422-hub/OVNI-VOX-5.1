#include "TtsEngine.h"
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <algorithm>
#include <mutex>
#include <set>

namespace ovni
{
// Le moteur (onnxruntime + 4 reseaux) est partage par toutes les instances du plugin : charge une seule
// fois (~500 Mo de memoire), acces serialise par un mutex.
namespace
{
struct Shared
{
    std::mutex synthLock, downloadLock;
    StudioTts tts; bool tried = false; std::string error;
};
// Volontairement jamais detruit : liberer onnxruntime pendant la destruction des objets
// statiques (fermeture du process / dechargement du plugin) provoque un plantage.
Shared& shared() { static Shared* s = new Shared(); return *s; }
}

TtsEngine::TtsEngine() {}
TtsEngine::~TtsEngine() {}

//==============================================================================
juce::File TtsEngine::engineDir()
{
    // Plugin : .../OVNI VOX.vst3/Contents/x86_64-win/OVNI VOX.vst3  -> Contents/Resources/engine
    // Standalone : dossier "engine" a cote de l'exe
    auto me = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    auto env = juce::SystemStats::getEnvironmentVariable ("OVNI_ENGINE_DIR", {});
    juce::Array<juce::File> cands;
    if (env.isNotEmpty()) cands.add (juce::File (env));
    cands.add (me.getParentDirectory().getChildFile ("engine"));
    cands.add (me.getParentDirectory().getParentDirectory().getChildFile ("Resources").getChildFile ("engine"));
    cands.add (me.getParentDirectory().getParentDirectory().getParentDirectory().getChildFile ("Resources").getChildFile ("engine"));
   #if JUCE_WINDOWS
    // nom unique : evite tout conflit avec un onnxruntime.dll deja charge par le DAW
    for (auto& c : cands) if (c.getChildFile ("ovnivox_onnxruntime.dll").existsAsFile()) return c;
    const char* lib = "onnxruntime.dll";
   #elif JUCE_MAC
    const char* lib = "libonnxruntime.dylib";
   #else
    const char* lib = "libonnxruntime.so.1";
   #endif
    for (auto& c : cands) if (c.getChildFile (lib).existsAsFile()) return c;
    return cands[0];
}

static bool modelComplete (const juce::File& d)
{
    for (const auto& f : StudioTts::modelFiles())
    {
        const auto file = d.getChildFile (f.path);
        if (! file.existsAsFile() || (f.size > 0 && file.getSize() != f.size)) return false;
    }
    return true;
}

juce::File TtsEngine::voicesDir()
{
    // 1) un modele deja installe (par le Standalone ou le plugin, peu importe les droits) est toujours reutilise
    auto common = juce::File::getSpecialLocation (juce::File::commonApplicationDataDirectory).getChildFile ("OVNI VOX").getChildFile ("voices");
    auto user   = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("OVNI VOX").getChildFile ("voices");
    if (modelComplete (common.getChildFile ("supertonic3"))) return common;
    if (modelComplete (user.getChildFile ("supertonic3")))   return user;
    // 2) sinon : premier dossier ou l'on peut vraiment ecrire
    for (auto d : { common, user })
    {
        if (! d.isDirectory()) d.createDirectory();
        auto probe = d.getChildFile ("ovni_write_test.tmp");
        if (probe.replaceWithText ("ok")) { probe.deleteFile(); return d; }
    }
    return user;
}

juce::File TtsEngine::modelDir()
{
    auto env = juce::SystemStats::getEnvironmentVariable ("OVNI_MODEL_DIR", {});
    if (env.isNotEmpty()) return juce::File (env);
    return voicesDir().getChildFile ("supertonic3");
}

void ovniLog (const juce::String& msg)
{
    static juce::CriticalSection lock;
    const juce::ScopedLock l (lock);
    auto f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("OVNI VOX").getChildFile ("ovnivox_log.txt");
    f.getParentDirectory().createDirectory();
    if (f.getSize() > 512 * 1024) f.deleteFile();
    f.appendText (juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H:%M:%S  ") + msg + "\n");
}

bool TtsEngine::isModelInstalled()
{
    return modelComplete (modelDir());
}

bool TtsEngine::downloadFile (const juce::String& url, const juce::File& dest, const juce::String& label, const std::function<bool()>& shouldExit)
{
    dest.getParentDirectory().createDirectory();
    auto part = dest.withFileExtension (dest.getFileExtension() + ".part");
    part.deleteFile();
    int status = 0;
    auto opts = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                    .withConnectionTimeoutMs (20000).withNumRedirectsToFollow (10).withStatusCode (&status);
    std::unique_ptr<juce::InputStream> in (juce::URL (url).createInputStream (opts));
    if (in == nullptr || (status != 0 && status >= 400)) return false;
    const auto total = in->getTotalLength();
    {
        juce::FileOutputStream out (part);
        if (! out.openedOk()) return false;
        juce::HeapBlock<char> buf (1 << 16);
        juce::int64 got = 0; int lastPct = -1;
        while (! in->isExhausted())
        {
            if (shouldExit()) { out.flush(); return false; }
            const int n = in->read (buf.get(), 1 << 16);
            if (n < 0) return false;
            if (n == 0) { if (total > 0 && got < total) continue; break; }
            out.write (buf.get(), (size_t) n); got += n;
            const int pct = total > 0 ? (int) (100 * got / total) : (int) (got >> 20);
            if (pct != lastPct) { lastPct = pct; setStatus ("TELECHARGEMENT " + label + "  " + juce::String (pct) + (total > 0 ? " %" : " Mo")); }
        }
        out.flush();
        if (total > 0 && got != total) return false;
    }
    dest.deleteFile();
    return part.moveFileTo (dest);
}

bool TtsEngine::ensureModel (const std::function<bool()>& shouldExit, std::string& err)
{
    if (isModelInstalled()) return true;
    const auto d = modelDir();
    const auto& files = StudioTts::modelFiles();
    int i = 0;
    for (const auto& f : files)
    {
        ++i;
        const auto file = d.getChildFile (f.path);
        if (file.existsAsFile() && (f.size <= 0 || file.getSize() == f.size)) continue;
        const juce::String label = "VOIX STUDIO " + juce::String (i) + "/" + juce::String ((int) files.size());
        if (! downloadFile (juce::String (StudioTts::modelUrlBase()) + f.path, file, label, shouldExit))
        { err = "Echec du telechargement des voix studio (connexion internet ?)"; return false; }
        if (f.size > 0 && file.getSize() != f.size) { file.deleteFile(); err = "Fichier de voix incomplet, reessaie (REGENERER)"; return false; }
    }
    return true;
}

StudioTts* TtsEngine::getEngine (std::string& err)
{
    auto& S = shared();   // appele avec S.synthLock verrouille
    if (S.tts.isLoaded()) return &S.tts;
    if (S.tried && ! S.error.empty() && S.error.rfind ("onnxruntime", 0) == 0) { err = "Moteur de voix introuvable : " + S.error; return nullptr; }
    S.tried = true; S.error.clear();
    setStatus ("CHARGEMENT DES VOIX STUDIO...");
    // tous les coeurs physiques (avant : la moitie des coeurs -> generation 2 fois plus lente)
    const int threads = juce::jlimit (1, 16, juce::SystemStats::getNumPhysicalCpus());
    ovniLog (juce::String ("chargement moteur : hote=") + juce::PluginHostType().getHostDescription()
             + " module=" + juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName()
             + " engine=" + engineDir().getFullPathName() + " modele=" + modelDir().getFullPathName());
    if (! S.tts.load (engineDir().getFullPathName().toStdString(), modelDir().getFullPathName().toStdString(), threads, S.error))
    { ovniLog ("ECHEC moteur : " + juce::String (S.error)); err = S.error; return nullptr; }
    ovniLog ("moteur charge OK");
    return &S.tts;
}

//==============================================================================
namespace
{
// Supprime les silences de debut / fin et pose des fondus anti-clic (aucun traitement du timbre).
std::vector<float> clean (const std::vector<float>& in, int sr)
{
    if (in.empty()) return {};
    std::vector<float> x (in);
    { Biquad hp; hp.highpass (sr, 50.0); runBiquad (hp, x); }   // continu / infra-basses uniquement
    float peak = 0; for (float v : x) peak = std::max (peak, std::fabs (v));
    if (peak < 1e-5f) return {};
    const float thr = std::max (peak * 0.025f, 2e-4f);
    const int win = std::max (1, sr / 200);
    auto loud = [&] (int i) { float m = 0; for (int k = i; k < std::min ((int) x.size(), i + win); ++k) m = std::max (m, std::fabs (x[(size_t) k])); return m > thr; };
    int a = 0; while (a < (int) x.size() && ! loud (a)) a += win;
    int b = (int) x.size() - win; while (b > a && ! loud (b)) b -= win;
    a = std::max (0, a - sr * 8 / 1000); b = std::min ((int) x.size(), b + win + sr * 30 / 1000);
    std::vector<float> y (x.begin() + a, x.begin() + b);
    const int fi = std::min ((int) y.size() / 4, sr * 3 / 1000), fo = std::min ((int) y.size() / 3, sr * 12 / 1000);
    for (int i = 0; i < fi; ++i) y[(size_t) i] *= (float) i / (float) fi;
    for (int i = 0; i < fo; ++i) y[y.size() - 1 - (size_t) i] *= (float) i / (float) fo;
    return y;
}

std::vector<float> resample (const std::vector<float>& in, double srIn, double srOut)
{
    if (in.empty()) return {};
    if (std::fabs (srIn - srOut) < 0.5) return in;
    const double ratio = srIn / srOut;
    const int nOut = (int) std::ceil ((double) in.size() / ratio);
    std::vector<float> src (in); src.resize (in.size() + 256, 0.f);
    std::vector<float> out ((size_t) nOut, 0.f);
    juce::WindowedSincInterpolator interp; interp.reset();
    interp.process (ratio, src.data(), out.data(), nOut, (int) src.size(), 0);
    return out;
}

struct Token { juce::String word; juce::juce_wchar punct = 0; };

std::vector<Token> tokenize (const juce::String& text)
{
    std::vector<Token> t; juce::String cur;
    auto flush = [&] (juce::juce_wchar p)
    {
        const bool nl = p == '\n'; if (nl) p = '.';
        if (cur.trim().isNotEmpty()) { t.push_back ({ cur.trim(), p }); }
        else if (p != 0 && ! t.empty() && (t.back().punct == 0 || (nl && t.back().punct == ','))) t.back().punct = p;
        cur.clear();
    };
    for (auto p = text.getCharPointer(); ! p.isEmpty(); ++p)
    {
        const juce::juce_wchar ch = *p;
        if (ch == ',' || ch == ';' || ch == ':') flush (',');
        else if (ch == '.' || ch == '!' || ch == '?' || ch == 0x2026) flush (ch == 0x2026 ? '.' : ch);
        else if (ch == '\n' || ch == '\r') flush ('\n');   // retour a la ligne = fin de phrase
        else if (juce::CharacterFunctions::isWhitespace (ch)) flush (0);
        else if (ch == '"' || ch == 0xab || ch == 0xbb || ch == '(' || ch == ')' || ch == '*' || ch == '_') {}
        else cur += ch;
    }
    flush (0);
    return t;
}

//------------------------------------------------------------------------------ cache des prises
// Une prise de voix ne depend que de (texte, langue, voix, debit, qualite, graine). Tout le reste (BPM du loop,
// forme du pre-drop, blanc, swing, longueur...) n'est que du montage : il est recalcule instantanement sans
// refaire tourner le reseau.
struct Cache
{
    std::mutex lock;
    std::map<std::string, std::shared_ptr<const std::vector<float>>> clips;   // voix nettoyee, 44,1 kHz
    std::map<std::string, float> durs;                                         // duree native predite
    std::map<std::string, int> barsOf;                                         // nombre de mesures retenu par phrase
    std::map<std::string, double> fits;                                        // debit retenu pour (phrase, case) : rendu identique et instantane ensuite
    std::map<std::string, double> ratio;                                       // duree reelle (sans silences) / duree predite, par voix
    std::vector<std::string> order; size_t samples = 0;
    void put (const std::string& k, std::shared_ptr<const std::vector<float>> v)
    {
        std::lock_guard<std::mutex> l (lock);
        if (clips.count (k)) return;
        samples += v->size(); clips[k] = std::move (v); order.push_back (k);
        while (samples > (size_t) 44100 * 600 && order.size() > 1)   // ~10 min de voix max en memoire (~100 Mo)
        { auto it = clips.find (order.front()); if (it != clips.end()) { samples -= it->second->size(); clips.erase (it); } order.erase (order.begin()); }
    }
    std::shared_ptr<const std::vector<float>> get (const std::string& k) { std::lock_guard<std::mutex> l (lock); auto it = clips.find (k); return it == clips.end() ? nullptr : it->second; }
};
Cache& cache() { static Cache* c = new Cache(); return *c; }

uint32_t hashStr (const std::string& s) { uint32_t h = 2166136261u; for (unsigned char c : s) { h ^= c; h *= 16777619u; } return h; }

// une phrase : se termine par . ! ? ou un retour a la ligne ; les virgules restent dans la phrase (respiration naturelle)
struct Line
{
    std::vector<std::string> words; std::vector<bool> comma; juce::juce_wchar punct = '.';
    std::string text() const { std::string s; for (size_t i = 0; i < words.size(); ++i) { if (! s.empty()) s += ' '; s += words[i]; if (i + 1 < words.size() && i < comma.size() && comma[i]) s += ','; } return s; }
};

// Clip pret a poser : voix a la frequence de l'hote + limites de chaque mot (echantillons)
struct Clip
{
    std::vector<float> a;
    std::vector<std::pair<int, int>> words; std::vector<std::string> labels;
    int len() const { return (int) a.size(); }
};

// energie par trames de 5 ms (pour caler les coupes dans les creux)
std::vector<float> frameEnergy (const std::vector<float>& a, int hop)
{
    const int nf = std::max (1, (int) a.size() / hop); std::vector<float> e ((size_t) nf, 0.f);
    for (int f = 0; f < nf; ++f) { double s = 0; for (int i = f * hop; i < std::min ((int) a.size(), (f + 1) * hop); ++i) s += (double) a[(size_t) i] * a[(size_t) i]; e[(size_t) f] = (float) std::sqrt (s / hop); }
    return e;
}

// point de coupe le plus silencieux autour de 'pos' (+/- radius echantillons)
int quietestNear (const std::vector<float>& e, int hop, int pos, int radius, int lo, int hi)
{
    const int f0 = std::max (lo / hop, (pos - radius) / hop), f1 = std::min ({ (int) e.size() - 1, (pos + radius) / hop, hi / hop });
    if (f1 <= f0) return std::clamp (pos, lo, hi);
    int best = f0; for (int f = f0; f <= f1; ++f) if (e[(size_t) f] < e[(size_t) best] * 0.98f || (e[(size_t) f] <= e[(size_t) best] && std::abs (f * hop - pos) < std::abs (best * hop - pos))) best = f;
    return std::clamp (best * hop + hop / 2, lo, hi);
}
} // namespace

//==============================================================================
void TtsEngine::warmUp (const std::function<bool()>& shouldExit)
{
    if (! isModelInstalled()) return;   // pas de telechargement force au chargement du plugin
    std::unique_lock<std::mutex> lock (shared().synthLock, std::try_to_lock);
    if (! lock.owns_lock()) return;
    std::string err; auto* tts = getEngine (err);
    if (tts == nullptr || shouldExit()) { setStatus (tts ? "PRET" : "ERREUR"); return; }
    setStatus ("PREPARATION DU MOTEUR...");
    const auto& v = voiceDef (0, 0, 0);
    tts->synth ({ "Ok." }, "fr", v, { 1.0 }, 2, { 1u }, shouldExit, err);   // premiere inference (allocation / optimisation du graphe)
    setStatus ("PRET");
}

Rendered TtsEngine::render (const std::string& textUtf8, const RenderParams& p, const std::function<bool()>& shouldExit, int previewSteps, bool cacheOnly)
{
    Rendered R; R.sampleRate = p.sampleRate; R.bpm = p.bpm; R.preview = previewSteps > 0;
    const double stepSec = 60.0 / std::max (20.0, p.bpm) / 4.0, barSec = stepSec * 16.0;
    R.stepSamples = stepSec * p.sampleRate;
    const double sr = p.sampleRate, SS = R.stepSamples;

    auto tokens = tokenize (juce::String::fromUTF8 (textUtf8.c_str()));
    if (tokens.empty()) { setStatus ("PRET"); return R; }

    // lignes (jusqu'a la ponctuation / au retour a la ligne)
    std::vector<Line> lines;
    { Line cur; for (auto& t : tokens) { cur.words.push_back (t.word.toStdString()); cur.comma.push_back (t.punct == ',');
                                          if (t.punct != 0 && t.punct != ',') { cur.punct = t.punct; lines.push_back (cur); cur = Line(); } }
      if (! cur.words.empty()) lines.push_back (cur); }

    std::string err;
    {
        std::lock_guard<std::mutex> dl (shared().downloadLock);
        if (! ensureModel (shouldExit, err)) { R.error = err; setStatus ("ERREUR"); return R; }
    }
    std::lock_guard<std::mutex> lock (shared().synthLock);
    auto* tts = getEngine (err);
    if (tts == nullptr) { R.error = err; setStatus ("ERREUR"); return R; }
    if (shouldExit()) return R;

    const int steps = previewSteps > 0 ? previewSteps : stepsFor (p.quality);
    const double ttsSr = tts->sampleRate();
    const auto& voice = voiceDef (p.lang, p.gender, p.voice);
    const std::string lang = p.lang == 1 ? "en" : "fr";
    const std::string vkey = lang + "|" + voice.name + "|";
    auto keyOf = [&] (const std::string& say, double speed)
    { return vkey + std::to_string ((int) std::lround (speed * 100.0)) + "|" + std::to_string (steps) + "|" + std::to_string (p.take) + "|" + say; };
    auto seedOf = [&] (const std::string& say) { return hashStr (vkey + say) ^ (uint32_t) (p.take * 0x9E3779B1u) ^ 0x5bd1e995u; };
    auto qspeed = [] (double s) { return std::round (std::clamp (s, 0.6, 2.0) * 100.0) / 100.0; };

    // ---- texte envoye au modele : la ponctuation regle l'intonation native (ENERGIE FORT = exclamation)
    auto sayLine = [&] (const Line& l, bool forcePunch)
    {
        juce::juce_wchar pc = l.punct;
        if ((p.punch || forcePunch) && pc != '?') pc = '!';
        if (pc == ',') pc = '.';
        return l.text() + (pc == '!' ? "!" : pc == '?' ? "?" : ".");
    };
    auto sayWord = [&] (const std::string& w, bool punch) { return w + (punch ? "!" : "."); };

    // ---- durees natives (reseau de duree seul : quasi instantane)
    auto durations = [&] (const std::vector<std::string>& says)
    {
        std::vector<float> out (says.size(), 0.f); std::vector<std::string> miss; std::vector<size_t> at;
        { std::lock_guard<std::mutex> l (cache().lock);
          for (size_t i = 0; i < says.size(); ++i) { auto it = cache().durs.find (vkey + says[i]); if (it != cache().durs.end()) out[i] = it->second; else { miss.push_back (says[i]); at.push_back (i); } } }
        if (! miss.empty())
        {
            auto d = tts->durations (miss, lang, voice, err);
            std::lock_guard<std::mutex> l (cache().lock);
            for (size_t k = 0; k < miss.size() && k < d.size(); ++k) { out[at[k]] = d[k]; cache().durs[vkey + miss[k]] = d[k]; }
        }
        return out;
    };

    // ---- synthese (seulement ce qui n'est pas deja en cache), par lots tries par longueur
    struct Req { std::string say; double speed; };
    auto prefetch = [&] (std::vector<Req> reqs)
    {
        std::vector<Req> miss; std::set<std::string> seen;
        for (auto& r : reqs) { r.speed = qspeed (r.speed); const auto k = keyOf (r.say, r.speed); if (! cache().get (k) && seen.insert (k).second) miss.push_back (r); }
        if (miss.empty()) return true;
        if (cacheOnly) { R.incomplete = true; return false; }
        setStatus (previewSteps > 0 ? "APERCU..." : "GENERATION STUDIO...");
        std::sort (miss.begin(), miss.end(), [] (const Req& a, const Req& b) { return a.say.size() / a.speed < b.say.size() / b.speed; });
        for (size_t i = 0; i < miss.size(); i += 6)
        {
            if (shouldExit()) return false;
            std::vector<std::string> t; std::vector<double> sp; std::vector<uint32_t> sd;
            for (size_t k = i; k < std::min (miss.size(), i + 6); ++k) { t.push_back (miss[k].say); sp.push_back (miss[k].speed); sd.push_back (seedOf (miss[k].say)); }
            auto out = tts->synth (t, lang, voice, sp, steps, sd, shouldExit, err);
            if (shouldExit()) return false;
            for (size_t k = 0; k < t.size() && k < out.size(); ++k)
                cache().put (keyOf (t[k], sp[k]), std::make_shared<const std::vector<float>> (clean (out[k], (int) ttsSr)));
        }
        return true;
    };

    // ---- clip a la frequence de l'hote, niveau homogene, limites des mots
    auto clipOf = [&] (const std::string& say, double speed, const std::vector<std::string>& words) -> Clip
    {
        Clip c; auto raw = cache().get (keyOf (say, qspeed (speed)));
        if (! raw || raw->empty()) return c;
        c.a = resample (*raw, ttsSr, sr); prepareVoice (c.a, sr);
        const int N = c.len();
        if (words.size() <= 1) { c.words = { { 0, N } }; c.labels = { words.empty() ? std::string() : words[0] }; return c; }
        // proportions des mots d'apres le reseau de duree, puis coupe au creux d'energie le plus proche
        std::vector<std::string> ws; for (auto& w : words) ws.push_back (w + ".");
        auto d = durations (ws); double tot = 0; for (float x : d) tot += std::max (0.05f, x - 0.12f);
        const int hop = std::max (1, (int) (sr * 0.005)); auto e = frameEnergy (c.a, hop);
        std::vector<int> cuts { 0 }; double acc = 0;
        for (size_t i = 0; i + 1 < words.size(); ++i)
        {
            acc += std::max (0.05f, d[i] - 0.12f);
            const int guess = (int) (acc / std::max (1e-6, tot) * N);
            const int radius = (int) std::min (sr * 0.09, (double) N / (double) words.size() * 0.4);
            cuts.push_back (quietestNear (e, hop, guess, radius, cuts.back() + hop * 4, N - hop * 4));
        }
        cuts.push_back (N);
        for (size_t i = 0; i < words.size(); ++i) { c.words.push_back ({ cuts[i], std::max (cuts[i] + 1, cuts[i + 1]) }); c.labels.push_back (words[i]); }
        return c;
    };

    // ---- debit pour faire tenir une phrase dans 'slotSec' (duree native du modele : aucun time-stretch)
    // le reseau de duree compte aussi les silences : rapport appris par voix (duree parlee reelle / predite)
    double ratioV = 0.62;
    { std::lock_guard<std::mutex> l (cache().lock); auto it = cache().ratio.find (vkey); if (it != cache().ratio.end()) ratioV = it->second; }
    auto learn = [&] (double r) { if (r < 0.2 || r > 1.5) return; ratioV = 0.6 * ratioV + 0.4 * r; std::lock_guard<std::mutex> l (cache().lock); cache().ratio[vkey] = ratioV; };
    const double kFill = 0.88;           // la phrase occupe ~88 % de sa case (respiration avant la suivante)
    const double kMinSp = 0.92, kMaxSp = 1.5, kFixMax = 1.8;
    auto fitSpeed = [&] (float natDur, double slotSec) { return qspeed (std::clamp (natDur * ratioV / (slotSec * kFill), kMinSp, kMaxSp)); };
    auto barsFor = [&] (float natDur, int minBars) { int b = std::max (1, minBars); while (b < 8 && natDur * ratioV / (b * barSec * kFill) > kMaxSp) b *= 2; return b; };
    // meme decision a chaque rendu pour une phrase donnee (le rapport appris peut evoluer entre deux rendus)
    auto barsOfSay = [&] (const std::string& say, float natDur)
    {
        const std::string k = keyOf (say, 0.0) + "|" + std::to_string ((int) std::lround (barSec * 1000.0));
        { std::lock_guard<std::mutex> l (cache().lock); auto it = cache().barsOf.find (k); if (it != cache().barsOf.end()) return it->second; }
        const int b = barsFor (natDur, 1);
        std::lock_guard<std::mutex> l (cache().lock); cache().barsOf[k] = b; return b;
    };
    auto lenOf = [&] (const std::string& say, double speed) { auto raw = cache().get (keyOf (say, qspeed (speed))); return raw ? (double) raw->size() / ttsSr : -1.0; };
    // ajuste le debit d'une phrase pour qu'elle tienne dans slotSec (mesure reelle, une prise de correction au plus)
    auto refine = [&] (const std::vector<std::string>& says, const std::vector<float>& nat, std::vector<double>& sp, const std::vector<double>& slot) -> bool
    {
        std::vector<std::string> fk; std::vector<bool> known;
        for (size_t i = 0; i < says.size(); ++i)
        {
            fk.push_back (keyOf (says[i], 0.0) + "|" + std::to_string ((int) std::lround (slot[i] * 1000.0)));
            std::lock_guard<std::mutex> l (cache().lock); auto it = cache().fits.find (fk.back());
            known.push_back (it != cache().fits.end()); if (known.back()) sp[i] = it->second;
        }
        std::vector<Req> rq; for (size_t i = 0; i < says.size(); ++i) rq.push_back ({ says[i], sp[i] });
        if (! prefetch (rq)) return false;
        std::vector<Req> fix; std::vector<double> alt (sp);
        for (size_t i = 0; i < says.size(); ++i)
        {
            if (known[i]) continue;
            const double L = lenOf (says[i], sp[i]); if (L <= 0) continue;
            if (nat[i] > 0.05f) learn (L * sp[i] / nat[i]);
            const bool over = L > slot[i] * 0.97, under = L < slot[i] * kFill * 0.80 && sp[i] > kMinSp + 0.005;
            if (! over && ! under) continue;
            const double want = qspeed (std::clamp (sp[i] * L / (slot[i] * kFill), kMinSp, kFixMax));
            if (std::fabs (want - sp[i]) < 0.02) continue;
            alt[i] = want; fix.push_back ({ says[i], want });
        }
        if (! fix.empty() && ! prefetch (fix)) return false;
        for (size_t i = 0; i < says.size(); ++i)
        {
            if (alt[i] == sp[i]) continue;
            const double L0 = lenOf (says[i], sp[i]), L1 = lenOf (says[i], alt[i]), lim = slot[i] * 0.97;
            // garde la prise qui tient dans la case et la remplit le mieux ; sinon la plus courte
            const bool f0 = L0 <= lim, f1 = L1 > 0 && L1 <= lim;
            if (f1 && (! f0 || L1 > L0)) sp[i] = alt[i];
            else if (! f0 && ! f1 && L1 > 0 && L1 < L0) sp[i] = alt[i];
        }
        { std::lock_guard<std::mutex> l (cache().lock); for (size_t i = 0; i < says.size(); ++i) cache().fits[fk[i]] = sp[i]; }
        if (std::getenv ("OVNI_DEBUG"))
            for (size_t i = 0; i < says.size(); ++i) fprintf (stderr, "[fit] '%s' nat=%.2f sp=%.2f len=%.2f slot=%.2f ratio=%.2f\n", says[i].c_str(), nat[i], sp[i], lenOf (says[i], sp[i]), slot[i], ratioV);
        return true;
    };

    //--------------------------------------------------------------------------- arrangement
    struct Put { const Clip* c; int s0, s1; double atSamples; int fadeOut; std::string label; bool mkSlice = true; };
    std::vector<Put> puts; std::vector<std::unique_ptr<Clip>> clips;
    std::vector<Slice> wordSlices;                     // tranches mot par mot des phrases posees d'un bloc
    double muteFrom = -1.0;                            // debut du blanc avant le drop (echantillons)
    int totalSteps = 16; int dropStep = -1;
    auto keep = [&] (Clip&& c) { clips.push_back (std::make_unique<Clip> (std::move (c))); return clips.back().get(); };
    // pose un clip entier, une tranche par mot
    // la phrase est posee d'un seul bloc (aucune coupure audible entre les mots) ; les tranches suivent les mots
    auto putWords = [&] (const Clip* c, double at)
    {
        puts.push_back ({ c, 0, c->len(), at, (int) (sr * 0.008), std::string(), false });
        for (size_t i = 0; i < c->words.size(); ++i)
        { Slice sl; sl.start = (int) std::lround (at + c->words[i].first); sl.end = (int) std::lround (at + c->words[i].second); sl.label = c->labels[i]; wordSlices.push_back (sl); }
    };
    auto pow2Bars = [] (int steps16) { int b = 1; while (b * 16 < steps16 && b < 64) b *= 2; return b; };

    // lignes calees chacune sur un nombre entier de mesures (debit ajuste par le modele)
    auto placeBars = [&] (const std::vector<Line>& ls, int startStep, bool punch, std::vector<const Clip*>* outClips = nullptr) -> int
    {
        std::vector<std::string> says; for (auto& l : ls) says.push_back (sayLine (l, punch));
        auto nat = durations (says);
        std::vector<int> bars; std::vector<double> sp, slot;
        for (size_t i = 0; i < ls.size(); ++i) { bars.push_back (barsOfSay (says[i], nat[i])); sp.push_back (fitSpeed (nat[i], bars[i] * barSec)); slot.push_back (bars[i] * barSec); }
        if (! refine (says, nat, sp, slot)) return -1;
        int pos = startStep;
        for (size_t i = 0; i < ls.size(); ++i)
        {
            auto* c = keep (clipOf (says[i], sp[i], ls[i].words));
            if (c->len() == 0) continue;
            putWords (c, pos * SS);
            if (outClips) outClips->push_back (c);
            pos += std::max (bars[i], (int) std::ceil ((double) c->len() / (16.0 * SS) - 0.02)) * 16;
        }
        return pos;
    };

    const bool punchDefault = p.punch;
    if (p.mode == kModeLoop)
    {
        int endSteps = 0;
        if (p.flow == kFlowBars)
        {
            endSteps = placeBars (lines, 0, punchDefault);
            if (endSteps < 0) return R;
        }
        else if (p.flow == kFlowNatural)
        {
            std::vector<std::string> says; std::vector<Req> rq;
            for (auto& l : lines) { says.push_back (sayLine (l, false)); rq.push_back ({ says.back(), p.speed }); }
            if (! prefetch (rq)) return R;
            double pos = 0;
            for (size_t i = 0; i < lines.size(); ++i)
            {
                auto* c = keep (clipOf (says[i], p.speed, lines[i].words)); if (c->len() == 0) continue;
                const double st = std::ceil (pos / 2.0 - 1e-9) * 2.0;         // depart sur la croche
                putWords (c, st * SS);
                pos = st + c->len() / SS + (lines[i].punct == ',' ? 1.0 : 2.0);
                endSteps = (int) std::ceil (st + c->len() / SS);
            }
        }
        else
        {   // CHOP : un mot par case, mots dits un par un (attaque nette)
            static const int slotOf[] = { 0, 0, 1, 2, 4 };
            const int slot = slotOf[juce::jlimit (2, 4, p.flow)];
            std::vector<Req> rq; std::vector<std::pair<std::string, juce::juce_wchar>> ws;
            for (auto& t : tokens) { ws.push_back ({ t.word.toStdString(), t.punct }); rq.push_back ({ sayWord (ws.back().first, p.punch || t.punct == '!'), p.speed }); }
            if (! prefetch (rq)) return R;
            int pos = 0;
            for (size_t i = 0; i < ws.size(); ++i)
            {
                auto* c = keep (clipOf (rq[i].say, p.speed, { ws[i].first })); if (c->len() == 0) continue;
                const bool off = ((pos / slot) % 2) == 1;
                const double at = pos * SS + (off ? p.swing * 0.33 * slot * SS : 0.0);
                putWords (c, at);
                const int n = std::max (1, (int) std::ceil (c->len() / (slot * SS) - 0.08));
                endSteps = pos + n * slot; pos += n * slot;
                if (ws[i].second == ',') pos += slot; else if (ws[i].second != 0) pos += 2 * slot;
            }
        }
        if (puts.empty()) { R.error = "La voix n'a rien produit pour ce texte."; setStatus ("ERREUR"); return R; }
        const int needBars = pow2Bars (std::max (1, endSteps));
        static const int fixedBars[] = { 0, 1, 2, 4, 8 };
        const int fb = fixedBars[juce::jlimit (0, 4, p.loopBars)];
        totalSteps = 16 * (fb > 0 && fb * 16 >= endSteps ? fb : needBars);
    }
    else
    {
        //======================================================================= PRE-DROP
        // Le pre-drop : voix FORT par defaut (exclamation native), mot du roll dit seul pour une attaque nette.
        const bool punch = true;
        const Line& hook = lines.back();
        const std::string W = p.rollWord == 1 ? lines.front().words.front() : hook.words.back();
        const std::string sayW = sayWord (W, true);
        static const int buildOf[] = { 2, 4, 8 };
        int B = buildOf[juce::jlimit (0, 2, p.buildBars)];
        static const double gapOf[] = { 0.0, 1.0, 2.0, 4.0, 8.0 };
        const double gapSteps = gapOf[juce::jlimit (0, 4, p.gap)];
        std::vector<Req> wreq { { sayW, std::clamp (p.speed, 0.8, 1.6) } };
        const double wSpeed = wreq[0].speed;

        // roll : le mot repete en accelerant (noire -> croche -> double -> triple croche), coupe sur la grille
        auto roll = [&] (const Clip* c, int from, int to, std::initializer_list<double> divs)
        {
            const int n = (int) divs.size(); const int span = to - from; if (span <= 0 || n == 0) return;
            int k = 0; double at = from;
            for (double dv : divs)
            {
                const double end = from + (double) span * (k + 1) / n;
                while (at < end - 1e-6)
                {
                    const int hitLen = (int) std::min ((double) c->len(), dv * SS * 0.92);
                    puts.push_back ({ c, 0, std::max (16, hitLen), at * SS, (int) std::min (sr * 0.004, hitLen * 0.25), W });
                    at += dv;
                }
                ++k;
            }
        };

        if (! prefetch (wreq)) return R;
        auto* wClip = keep (clipOf (sayW, wSpeed, { W }));

        // garde les dernieres lignes qui tiennent dans maxBars (la longueur choisie est respectee)
        auto lastFit = [&] (const std::vector<Line>& ls, int maxBars, bool keepOne, int* usedBars) -> std::vector<Line>
        {
            std::vector<std::string> says; for (auto& l : ls) says.push_back (sayLine (l, punch));
            auto nat = durations (says); std::vector<Line> out; int used = 0;
            for (int i = (int) ls.size() - 1; i >= 0; --i)
            {
                const int bb = barsOfSay (says[(size_t) i], nat[(size_t) i]);
                if (used + bb > maxBars && ! (keepOne && out.empty())) break;
                out.insert (out.begin(), ls[(size_t) i]); used += bb;
            }
            if (usedBars) *usedBars = used;
            return out;
        };
        // une phrase seule calee sur slotSec
        auto fitOne = [&] (const Line& l, double slotSec) -> const Clip*
        {
            const std::string say = sayLine (l, punch); const float nat = durations ({ say })[0];
            std::vector<double> sp { fitSpeed (nat, slotSec) };
            if (! refine ({ say }, { nat }, sp, { slotSec })) return nullptr;
            return keep (clipOf (say, sp[0], l.words));
        };

        if (p.form == kFormRoll)
        {
            int used = 0; auto ls = lastFit (lines, B - 1, true, &used);
            while (B < 16 && B - used < 1) B *= 2;                      // une seule phrase trop longue : on allonge
            const int introEnd = placeBars (ls, 0, punch); if (introEnd < 0) return R;
            while (B < 16 && B * 16 - introEnd < 16) B *= 2;            // au moins une mesure de roll
            const int from = introEnd, to = B * 16;
            if (to - from >= 32) roll (wClip, from, to, { 4.0, 2.0, 1.0, 0.5 });
            else                 roll (wClip, from, to, { 2.0, 1.0, 0.5 });
            totalSteps = B * 16;
        }
        else if (p.form == kFormStop)
        {
            // FIN AU DROP : la derniere phrase se termine exactement au blanc avant le drop
            int used = 0; auto ls = lastFit (lines, B, true, &used);
            while (B < 16 && B < used) B *= 2;
            if (placeBars (ls, 0, punch) < 0) return R;
            double lastEnd = 0; for (auto& u : puts) lastEnd = std::max (lastEnd, u.atSamples + (u.s1 - u.s0));
            while (B < 16 && (B * 16 - gapSteps) * SS < lastEnd + 1.0) B *= 2;
            const double shift = std::max (0.0, (B * 16 - gapSteps) * SS - 1.0 - lastEnd);
            for (auto& u : puts) u.atSamples += shift;
            for (auto& w : wordSlices) { w.start += (int) std::lround (shift); w.end += (int) std::lround (shift); }
            totalSteps = B * 16;
        }
        else if (p.form == kFormCut)
        {
            // COUPE PROGRESSIVE : phrase entiere, puis 1/2, 1/4, 1/8 de phrase repetes (2, 4, 8 fois)
            std::vector<Line> intro0 (lines.begin(), lines.end() - 1);
            int introBars = 0; auto intro = lastFit (intro0, B >= 4 ? B / 2 : 0, false, &introBars);
            int levelSteps = std::max (4, (B - introBars) * 4);
            {   // la phrase entiere doit tenir dans un niveau
                const float natH = durations ({ sayLine (hook, punch) })[0];
                while (natH * 0.7 / (levelSteps * stepSec * kFill) > kMaxSp && levelSteps < 64) levelSteps *= 2;
            }
            int introEnd = 0;
            if (! intro.empty()) { introEnd = placeBars (intro, 0, punch); if (introEnd < 0) return R; }
            auto* h = fitOne (hook, levelSteps * stepSec); if (h == nullptr) return R;
            if (h->len() > 0)
            {
                const int N = h->len(); const int hop = std::max (1, (int) (sr * 0.005)); auto e = frameEnergy (h->a, hop);
                int at = introEnd;
                for (int lev = 0; lev < 4; ++lev)
                {
                    const int reps = 1 << lev; const double unit = (double) levelSteps / reps;
                    int cut = N;
                    if (lev > 0)
                    {   // fin de segment : frontiere de mot la plus proche de la fraction, sinon creux d'energie
                        const double target = (double) N / reps; int best = -1; double bd = 1e18;
                        for (size_t w = 0; w + 1 < h->words.size(); ++w) { const double d = std::fabs (h->words[w].second - target); if (d < bd) { bd = d; best = h->words[w].second; } }
                        if (best > 0 && bd < target * 0.45) cut = best; else cut = quietestNear (e, hop, (int) target, (int) (sr * 0.03), hop * 4, N - hop);
                    }
                    cut = std::min (cut, (int) (unit * SS * 0.95));
                    std::string lab; for (size_t w = 0; w < h->words.size(); ++w) if (h->words[w].first < cut - (int) (sr * 0.03)) lab += (lab.empty() ? "" : " ") + h->labels[w];
                    for (int r = 0; r < reps; ++r)
                    {
                        if (lev == 0) putWords (h, (at + r * unit) * SS);
                        else puts.push_back ({ h, 0, cut, (at + r * unit) * SS, (int) std::min (sr * 0.006, cut * 0.2), lab });
                    }
                    at += levelSteps;
                }
                B = pow2Bars (std::max (B * 16, at));
            }
            totalSteps = B * 16;
        }
        else
        {
            // HOOK + ROLL : la phrase finale repetee sur chaque mesure, roll du mot sur la derniere mesure
            std::vector<Line> intro0 (lines.begin(), lines.end() - 1);
            const float natH = durations ({ sayLine (hook, punch) })[0];
            const int hb = barsOfSay (sayLine (hook, punch), natH);
            while (B < 16 && B < hb + 1) B *= 2;
            int introBars = 0; auto intro = lastFit (intro0, std::max (0, B - 1 - 2 * hb), false, &introBars);   // hook au moins 2 fois si possible
            int introEnd = 0;
            if (! intro.empty()) { introEnd = placeBars (intro, 0, punch); if (introEnd < 0) return R; }
            while (B < 16 && B * 16 - introEnd < hb * 16 + 16) B *= 2;
            auto* h = fitOne (hook, hb * barSec); if (h == nullptr) return R;
            const int rollFrom = B * 16 - 16;
            for (int at = introEnd; at + hb * 16 <= rollFrom; at += hb * 16) if (h->len() > 0) putWords (h, at * SS);
            roll (wClip, rollFrom, B * 16, { 2.0, 1.0, 0.5 });
            totalSteps = B * 16;
        }

        // blanc avant le drop
        const double gapStart = (totalSteps - gapSteps) * SS;
        if (gapSteps > 0) muteFrom = gapStart;
        if (gapSteps > 0)
            for (auto& u : puts)
            {
                const double end = u.atSamples + (u.s1 - u.s0);
                if (u.atSamples >= gapStart - 1.0) { u.s1 = u.s0; continue; }
                if (end > gapStart) { u.s1 = u.s0 + (int) (gapStart - u.atSamples); u.fadeOut = std::max (u.fadeOut, (int) std::min (sr * 0.004, (u.s1 - u.s0) * 0.3)); }
            }
        dropStep = totalSteps;
        if (p.dropHit && wClip->len() > 0)
        {   // le mot claque sur le temps 1 du drop
            puts.push_back ({ wClip, 0, wClip->len(), dropStep * SS - sr * 0.008, (int) (sr * 0.008), "DROP: " + W });
            totalSteps += 16;
        }
    }

    //--------------------------------------------------------------------------- rendu du montage
    if (shouldExit()) return R;
    R.totalSteps = std::max (16, totalSteps); R.dropStep = dropStep;
    const int N = (int) std::ceil (R.totalSteps * SS);
    R.audio.assign ((size_t) N + 1, 0.f);
    const int fadeIn = (int) (sr * 0.0015);
    for (auto& u : puts)
    {
        if (u.s1 <= u.s0) continue;
        const int start = (int) std::lround (u.atSamples); const int len = u.s1 - u.s0;
        const int fo = std::max (u.fadeOut, (int) (sr * 0.002));
        const bool cutStart = u.s0 > 0;
        for (int i = 0; i < len; ++i)
        {
            const int d = start + i; if (d < 0 || d >= N) continue;
            float g = 1.f;
            if (cutStart && i < fadeIn) g *= (float) i / (float) fadeIn;
            if (i >= len - fo) g *= (float) (len - i) / (float) fo;
            R.audio[(size_t) d] += u.c->a[(size_t) (u.s0 + i)] * g;
        }
        if (! u.mkSlice) continue;
        Slice sl; sl.start = std::clamp (start, 0, N); sl.end = std::clamp (start + len, 0, N); sl.label = u.label;
        if (sl.end - sl.start > (int) (sr * 0.004)) R.slices.push_back (sl);
    }
    for (auto sl : wordSlices)
    {
        sl.start = std::clamp (sl.start, 0, N); sl.end = std::clamp (sl.end, 0, N);
        if (muteFrom >= 0 && sl.end > (int) muteFrom && sl.start < dropStep * SS) sl.end = std::max (sl.start, (int) muteFrom);
        if (sl.end - sl.start > (int) (sr * 0.004)) R.slices.push_back (sl);
    }
    std::sort (R.slices.begin(), R.slices.end(), [] (const Slice& a, const Slice& b) { return a.start < b.start; });
    // un seul gain pour tout le rendu : crete a -1 dBFS (aucune compression)
    float peak = 0; for (float x : R.audio) peak = std::max (peak, std::fabs (x));
    if (peak > 1e-6f) { const float g = 0.89f / peak; for (auto& x : R.audio) x *= g; }
    setStatus (previewSteps > 0 ? "APERCU (STUDIO EN COURS...)" : "PRET");
    return R;
}
} // namespace ovni
