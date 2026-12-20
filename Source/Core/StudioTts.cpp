#include "StudioTts.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <random>
#include <sstream>
#include <thread>

#define ORT_API_MANUAL_INIT
#include "../ThirdParty/onnxruntime/onnxruntime_cxx_api.h"
#undef ORT_API_MANUAL_INIT

#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #define WIN32_LEAN_AND_MEAN
 #include <windows.h>
#else
 #include <dlfcn.h>
#endif

namespace ovni
{
//============================================================================== modele
// Revision figee du depot Supertone/supertonic-3 (fichiers identiques a chaque installation)
const char* StudioTts::modelUrlBase() { return "https://huggingface.co/Supertone/supertonic-3/resolve/3cadd1ee6394adea1bd021217a0e650ede09a323/"; }

const std::vector<StudioTts::FileSpec>& StudioTts::modelFiles()
{
    static const std::vector<FileSpec> f =
    {
        { "onnx/tts.json", 8253 }, { "onnx/unicode_indexer.json", 277676 },
        { "onnx/duration_predictor.onnx", 3700147 }, { "onnx/text_encoder.onnx", 36416150 },
        { "onnx/vocoder.onnx", 101424195 }, { "onnx/vector_estimator.onnx", 256534781 },
        { "voice_styles/F1.json", 0 }, { "voice_styles/F2.json", 0 }, { "voice_styles/F3.json", 0 }, { "voice_styles/F4.json", 0 }, { "voice_styles/F5.json", 0 },
        { "voice_styles/M1.json", 0 }, { "voice_styles/M2.json", 0 }, { "voice_styles/M3.json", 0 }, { "voice_styles/M4.json", 0 }, { "voice_styles/M5.json", 0 },
        { "LICENSE", 0 }
    };
    return f;
}

namespace
{
std::string readFile (const std::string& p)
{
    std::ifstream f (p, std::ios::binary); if (! f) return {};
    std::stringstream ss; ss << f.rdbuf(); return ss.str();
}

// --- mini lecteur JSON : nombres contenus dans la valeur (tableaux imbriques) d'une cle
bool numbersOfKey (const std::string& js, size_t from, const char* key, std::vector<double>& out, size_t* endPos = nullptr)
{
    const std::string k = std::string ("\"") + key + "\"";
    size_t p = js.find (k, from); if (p == std::string::npos) return false;
    p = js.find (':', p + k.size()); if (p == std::string::npos) return false;
    ++p; while (p < js.size() && std::isspace ((unsigned char) js[p])) ++p;
    if (p >= js.size()) return false;
    out.clear();
    if (js[p] != '[') { out.push_back (std::strtod (js.c_str() + p, nullptr)); if (endPos) *endPos = p; return true; }
    int depth = 0; const char* s = js.c_str();
    for (size_t i = p; i < js.size(); ++i)
    {
        const char c = s[i];
        if (c == '[') ++depth;
        else if (c == ']') { if (--depth == 0) { if (endPos) *endPos = i; return true; } }
        else if (c == '-' || c == '+' || c == '.' || (c >= '0' && c <= '9'))
        {
            char* e = nullptr; const double v = std::strtod (s + i, &e);
            if (e == s + i) continue;
            out.push_back (v); i = (size_t) (e - s) - 1;
        }
    }
    return false;
}

// --- texte -> codes unicode (UTF-8 -> points de code, decomposition NFKD des lettres latines accentuees)
void decompose (uint32_t c, std::vector<uint32_t>& o)
{
    struct D { uint16_t c, a, b; };
    static const D t[] =
    {
        { 0xC0, 'A', 0x300 }, { 0xC1, 'A', 0x301 }, { 0xC2, 'A', 0x302 }, { 0xC3, 'A', 0x303 }, { 0xC4, 'A', 0x308 }, { 0xC5, 'A', 0x30A },
        { 0xC7, 'C', 0x327 }, { 0xC8, 'E', 0x300 }, { 0xC9, 'E', 0x301 }, { 0xCA, 'E', 0x302 }, { 0xCB, 'E', 0x308 },
        { 0xCC, 'I', 0x300 }, { 0xCD, 'I', 0x301 }, { 0xCE, 'I', 0x302 }, { 0xCF, 'I', 0x308 }, { 0xD1, 'N', 0x303 },
        { 0xD2, 'O', 0x300 }, { 0xD3, 'O', 0x301 }, { 0xD4, 'O', 0x302 }, { 0xD5, 'O', 0x303 }, { 0xD6, 'O', 0x308 },
        { 0xD9, 'U', 0x300 }, { 0xDA, 'U', 0x301 }, { 0xDB, 'U', 0x302 }, { 0xDC, 'U', 0x308 }, { 0xDD, 'Y', 0x301 },
        { 0xE0, 'a', 0x300 }, { 0xE1, 'a', 0x301 }, { 0xE2, 'a', 0x302 }, { 0xE3, 'a', 0x303 }, { 0xE4, 'a', 0x308 }, { 0xE5, 'a', 0x30A },
        { 0xE7, 'c', 0x327 }, { 0xE8, 'e', 0x300 }, { 0xE9, 'e', 0x301 }, { 0xEA, 'e', 0x302 }, { 0xEB, 'e', 0x308 },
        { 0xEC, 'i', 0x300 }, { 0xED, 'i', 0x301 }, { 0xEE, 'i', 0x302 }, { 0xEF, 'i', 0x308 }, { 0xF1, 'n', 0x303 },
        { 0xF2, 'o', 0x300 }, { 0xF3, 'o', 0x301 }, { 0xF4, 'o', 0x302 }, { 0xF5, 'o', 0x303 }, { 0xF6, 'o', 0x308 },
        { 0xF9, 'u', 0x300 }, { 0xFA, 'u', 0x301 }, { 0xFB, 'u', 0x302 }, { 0xFC, 'u', 0x308 }, { 0xFD, 'y', 0x301 }, { 0xFF, 'y', 0x308 },
        { 0x178, 'Y', 0x308 }
    };
    for (const auto& d : t) if (d.c == c) { o.push_back (d.a); o.push_back (d.b); return; }
    o.push_back (c);
}

std::vector<uint32_t> toCodes (const std::string& s)
{
    std::vector<uint32_t> o;
    for (size_t i = 0; i < s.size();)
    {
        const unsigned char c = (unsigned char) s[i]; uint32_t cp; int n;
        if (c < 0x80) { cp = c; n = 1; }
        else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; n = 2; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; n = 3; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; n = 4; }
        else { ++i; continue; }
        if (i + (size_t) n > s.size()) break;
        for (int k = 1; k < n; ++k) cp = (cp << 6) | ((unsigned char) s[i + (size_t) k] & 0x3F);
        i += (size_t) n;
        if (cp >= 0x1F000) continue;   // emojis
        decompose (cp, o);
    }
    return o;
}

std::string replaceAll (std::string s, const std::string& a, const std::string& b)
{
    for (size_t p = 0; (p = s.find (a, p)) != std::string::npos; p += b.size()) s.replace (p, a.size(), b);
    return s;
}

std::string preprocess (const std::string& in, const std::string& lang)
{
    std::string r = in;
    static const char* rep[][2] =
    {
        { "\xE2\x80\x93", "-" }, { "\xE2\x80\x91", "-" }, { "\xE2\x80\x94", "-" }, { "_", " " },
        { "\xE2\x80\x9C", "\"" }, { "\xE2\x80\x9D", "\"" }, { "\xE2\x80\x98", "'" }, { "\xE2\x80\x99", "'" },
        { "\xC2\xB4", "'" }, { "`", "'" }, { "[", " " }, { "]", " " }, { "|", " " }, { "/", " " }, { "#", " " },
        { "\xC2\xAB", "\"" }, { "\xC2\xBB", "\"" }, { "\xE2\x80\xA6", "..." }, { "\xC2\xA0", " " }, { "\xE2\x80\xAF", " " },
        { "\\", " " }, { "@", lang == "fr" ? " arobase " : " at " }
    };
    for (auto& p : rep) r = replaceAll (r, p[0], p[1]);
    // espaces : un seul, pas d'espace avant la ponctuation
    std::string o; bool sp = false;
    for (char c : r) { if (std::isspace ((unsigned char) c)) { sp = true; continue; } if (sp && ! o.empty() && std::strchr (",.!?;:'", c) == nullptr) o += ' '; sp = false; o += c; }
    if (o.empty()) return o;
    const char last = o.back();
    if (std::strchr (".!?;:,'\")]}>", last) == nullptr) o += '.';
    return "<" + lang + ">" + o + "</" + lang + ">";
}

#if defined(_WIN32)
std::wstring widen (const std::string& s)
{
    if (s.empty()) return {};
    const int n = MultiByteToWideChar (CP_UTF8, 0, s.c_str(), (int) s.size(), nullptr, 0);
    std::wstring w ((size_t) n, L'\0'); MultiByteToWideChar (CP_UTF8, 0, s.c_str(), (int) s.size(), &w[0], n); return w;
}
#endif
} // namespace

//============================================================================== implementation
struct StudioTts::Impl
{
    void* lib = nullptr;
    std::unique_ptr<Ort::Env> env;
    std::unique_ptr<Ort::Session> dp, te, ve, voc;
    std::vector<int64_t> indexer;
    int baseChunk = 512, compress = 6, ldim = 24;
    std::string modelDir;
    struct Sty { std::vector<float> ttl, dpv; std::vector<int64_t> ttlShape, dpShape; };
    std::map<std::string, Sty> raw;   // empreintes d'origine (F1..M5)

    bool loadStyle (const std::string& name, std::string& err)
    {
        if (raw.count (name)) return true;
        const auto js = readFile (modelDir + "/voice_styles/" + name + ".json");
        if (js.empty()) { err = "empreinte de voix manquante : " + name; return false; }
        Sty s; std::vector<double> v; size_t pos = 0;
        size_t ttlAt = js.find ("\"style_ttl\""), dpAt = js.find ("\"style_dp\"");
        if (ttlAt == std::string::npos || dpAt == std::string::npos) { err = "empreinte de voix illisible : " + name; return false; }
        if (! numbersOfKey (js, ttlAt, "data", v, &pos)) { err = "empreinte illisible"; return false; }
        s.ttl.assign (v.begin(), v.end());
        if (! numbersOfKey (js, ttlAt, "dims", v)) { err = "empreinte illisible"; return false; }
        for (double x : v) s.ttlShape.push_back ((int64_t) x);
        if (! numbersOfKey (js, dpAt, "data", v)) { err = "empreinte illisible"; return false; }
        s.dpv.assign (v.begin(), v.end());
        if (! numbersOfKey (js, dpAt, "dims", v)) { err = "empreinte illisible"; return false; }
        for (double x : v) s.dpShape.push_back ((int64_t) x);
        auto prod = [] (const std::vector<int64_t>& d) { int64_t p = 1; for (auto x : d) p *= x; return p; };
        if (s.ttlShape.size() != 3 || s.dpShape.size() != 3 || prod (s.ttlShape) != (int64_t) s.ttl.size() || prod (s.dpShape) != (int64_t) s.dpv.size())
        { err = "empreinte de voix incoherente : " + name; return false; }
        raw[name] = std::move (s);
        return true;
    }
};

StudioTts::StudioTts() : d (new Impl()) {}
StudioTts::~StudioTts()
{
    // Les sessions sont liberees avant la bibliotheque ; la bibliotheque n'est jamais dechargee.
    d->dp.reset(); d->te.reset(); d->ve.reset(); d->voc.reset(); d->env.reset();
}

bool StudioTts::isLoaded() const { return d->voc != nullptr; }

bool StudioTts::load (const std::string& ortDir, const std::string& modelDir, int numThreads, std::string& err)
{
    if (isLoaded()) return true;
    d->modelDir = modelDir;
#if defined(_WIN32)
    // Copie privee renommee en priorite : le DAW (separation de stems, IA...) peut deja avoir charge
    // son propre onnxruntime.dll d'une autre version dans le meme processus.
    std::string libPath = ortDir + "\\ovnivox_onnxruntime.dll";
    if (GetFileAttributesW (widen (libPath).c_str()) == INVALID_FILE_ATTRIBUTES) libPath = ortDir + "\\onnxruntime.dll";
    if (d->lib == nullptr) d->lib = (void*) LoadLibraryExW (widen (libPath).c_str(), nullptr,
                                                            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (d->lib == nullptr) d->lib = (void*) LoadLibraryExW (widen (libPath).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (d->lib == nullptr) { err = "onnxruntime introuvable (" + libPath + ", code " + std::to_string ((unsigned long) GetLastError()) + ")"; return false; }
    auto getBase = (const OrtApiBase* (ORT_API_CALL*) ()) (void*) GetProcAddress ((HMODULE) d->lib, "OrtGetApiBase");
#else
 #if defined(__APPLE__)
    const std::string libPath = ortDir + "/libonnxruntime.dylib";
 #else
    const std::string libPath = ortDir + "/libonnxruntime.so.1";
 #endif
    if (d->lib == nullptr) d->lib = dlopen (libPath.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (d->lib == nullptr) { const char* e = dlerror(); err = "onnxruntime introuvable (" + libPath + ", " + (e ? e : "?") + ")"; return false; }
    auto getBase = (const OrtApiBase* (*) ()) dlsym (d->lib, "OrtGetApiBase");
#endif
    if (getBase == nullptr) { err = "onnxruntime : OrtGetApiBase manquant"; return false; }
    const OrtApi* api = getBase()->GetApi (ORT_API_VERSION);
    if (api == nullptr) { err = std::string ("onnxruntime trop ancien (") + getBase()->GetVersionString() + ")"; return false; }
    Ort::InitApi (api);

    try
    {
        // configuration
        const auto cfg = readFile (modelDir + "/onnx/tts.json");
        std::vector<double> v;
        size_t ae = cfg.find ("\"ae\"");
        if (cfg.empty() || ae == std::string::npos) { err = "modele incomplet (tts.json)"; return false; }
        if (numbersOfKey (cfg, ae, "sample_rate", v) && ! v.empty()) sr = (int) v[0];
        if (numbersOfKey (cfg, ae, "base_chunk_size", v) && ! v.empty()) d->baseChunk = (int) v[0];
        if (numbersOfKey (cfg, 0, "chunk_compress_factor", v) && ! v.empty()) d->compress = (int) v[0];
        if (numbersOfKey (cfg, 0, "latent_dim", v) && ! v.empty()) d->ldim = (int) v[0];
        const auto idx = readFile (modelDir + "/onnx/unicode_indexer.json");
        d->indexer.clear();
        { std::vector<double> iv; std::string wrapped = "{\"i\":" + idx + "}"; numbersOfKey (wrapped, 0, "i", iv); for (double x : iv) d->indexer.push_back ((int64_t) x); }
        if (d->indexer.size() < 256) { err = "modele incomplet (unicode_indexer.json)"; return false; }

        d->env = std::make_unique<Ort::Env> (ORT_LOGGING_LEVEL_ERROR, "ovni_vox");
        Ort::SessionOptions so;
        so.SetIntraOpNumThreads (std::max (1, numThreads));
        so.SetInterOpNumThreads (1);
        so.SetGraphOptimizationLevel (GraphOptimizationLevel::ORT_ENABLE_ALL);
        auto open = [&] (const char* f)
        {
            const std::string p = modelDir + "/onnx/" + f;
#if defined(_WIN32)
            return std::make_unique<Ort::Session> (*d->env, widen (p).c_str(), so);
#else
            return std::make_unique<Ort::Session> (*d->env, p.c_str(), so);
#endif
        };
        d->dp = open ("duration_predictor.onnx"); d->te = open ("text_encoder.onnx");
        d->ve = open ("vector_estimator.onnx"); d->voc = open ("vocoder.onnx");
    }
    catch (const std::exception& e)
    {
        err = std::string ("chargement du modele impossible : ") + e.what();
        d->dp.reset(); d->te.reset(); d->ve.reset(); d->voc.reset();
        return false;
    }
    return true;
}

namespace
{
struct Prepared
{
    std::vector<float> ttl, dpv; std::vector<int64_t> ttlShape, dpShape;
    std::vector<int64_t> idFlat, idShape, tmShape; std::vector<float> tmask;
};
}

// empreinte de voix (eventuellement composee) + identifiants de texte, pour un lot
static bool prepareBatch (StudioTts::Impl& d, const std::vector<std::string>& texts, const std::string& lang, const VoiceDef& voice, Prepared& P, std::string& err);

std::vector<float> StudioTts::durations (const std::vector<std::string>& texts, const std::string& lang, const VoiceDef& voice, std::string& err)
{
    std::vector<float> dur (texts.size(), 0.f);
    if (! isLoaded() || texts.empty()) return dur;
    try
    {
        Prepared P; if (! prepareBatch (*d, texts, lang, voice, P, err)) return dur;
        auto mem = Ort::MemoryInfo::CreateCpu (OrtArenaAllocator, OrtMemTypeDefault);
        const char* in[] = { "text_ids", "style_dp", "text_mask" }; const char* out[] = { "duration" };
        std::vector<Ort::Value> iv;
        iv.push_back (Ort::Value::CreateTensor<int64_t> (mem, P.idFlat.data(), P.idFlat.size(), P.idShape.data(), P.idShape.size()));
        iv.push_back (Ort::Value::CreateTensor<float> (mem, P.dpv.data(), P.dpv.size(), P.dpShape.data(), P.dpShape.size()));
        iv.push_back (Ort::Value::CreateTensor<float> (mem, P.tmask.data(), P.tmask.size(), P.tmShape.data(), P.tmShape.size()));
        auto o = d->dp->Run (Ort::RunOptions { nullptr }, in, iv.data(), iv.size(), out, 1);
        const float* p = o[0].GetTensorData<float>();
        for (size_t b = 0; b < texts.size(); ++b) dur[b] = p[b];
    }
    catch (const std::exception& e) { err = std::string ("duree impossible : ") + e.what(); }
    return dur;
}

static bool prepareBatch (StudioTts::Impl& d, const std::vector<std::string>& texts, const std::string& lang, const VoiceDef& voice, Prepared& P, std::string& err)
{
    if (! d.loadStyle (voice.styleA, err)) return false;
    if (voice.styleB != nullptr && ! d.loadStyle (voice.styleB, err)) return false;
    const auto& A = d.raw[voice.styleA];
    std::vector<float> ttl1 (A.ttl), dp1 (A.dpv);
    if (voice.styleB != nullptr && voice.mixB > 0.f)
    {
        const auto& B = d.raw[voice.styleB]; const float w = voice.mixB;
        for (size_t i = 0; i < ttl1.size() && i < B.ttl.size(); ++i) ttl1[i] = (1.f - w) * ttl1[i] + w * B.ttl[i];
        for (size_t i = 0; i < dp1.size() && i < B.dpv.size(); ++i) dp1[i] = (1.f - w) * dp1[i] + w * B.dpv[i];
    }
    const int64_t bsz = (int64_t) texts.size();
    P.ttl.clear(); P.dpv.clear(); P.ttl.reserve (ttl1.size() * (size_t) bsz); P.dpv.reserve (dp1.size() * (size_t) bsz);
    for (int64_t b = 0; b < bsz; ++b) { P.ttl.insert (P.ttl.end(), ttl1.begin(), ttl1.end()); P.dpv.insert (P.dpv.end(), dp1.begin(), dp1.end()); }
    P.ttlShape = { bsz, A.ttlShape[1], A.ttlShape[2] }; P.dpShape = { bsz, A.dpShape[1], A.dpShape[2] };
    std::vector<std::vector<int64_t>> ids ((size_t) bsz); int64_t L = 1;
    for (size_t b = 0; b < texts.size(); ++b)
    {
        for (uint32_t c : toCodes (preprocess (texts[b], lang))) ids[b].push_back (c < d.indexer.size() ? d.indexer[c] : 0);
        L = std::max<int64_t> (L, (int64_t) ids[b].size());
    }
    P.idFlat.assign ((size_t) (bsz * L), 0); P.tmask.assign ((size_t) (bsz * L), 0.f);
    for (int64_t b = 0; b < bsz; ++b) for (size_t i = 0; i < ids[(size_t) b].size(); ++i) { P.idFlat[(size_t) (b * L) + i] = ids[(size_t) b][i]; P.tmask[(size_t) (b * L) + i] = 1.f; }
    P.idShape = { bsz, L }; P.tmShape = { bsz, 1, L };
    return true;
}

std::vector<std::vector<float>> StudioTts::synth (const std::vector<std::string>& texts, const std::string& lang, const VoiceDef& voice,
                                                  const std::vector<double>& speeds, int steps, const std::vector<uint32_t>& seeds,
                                                  const std::function<bool()>& abort, std::string& err)
{
    std::vector<std::vector<float>> res (texts.size());
    if (! isLoaded() || texts.empty()) return res;
    try
    {
        Prepared P; if (! prepareBatch (*d, texts, lang, voice, P, err)) return res;
        const int64_t bsz = (int64_t) texts.size();
        auto mem = Ort::MemoryInfo::CreateCpu (OrtArenaAllocator, OrtMemTypeDefault);
        auto F = [&] (std::vector<float>& v, const std::vector<int64_t>& s) { return Ort::Value::CreateTensor<float> (mem, v.data(), v.size(), s.data(), s.size()); };
        auto I = [&] (std::vector<int64_t>& v, const std::vector<int64_t>& s) { return Ort::Value::CreateTensor<int64_t> (mem, v.data(), v.size(), s.data(), s.size()); };

        // ---- duree (native du modele, divisee par le debit demande)
        std::vector<float> dur ((size_t) bsz);
        {
            const char* in[] = { "text_ids", "style_dp", "text_mask" }; const char* out[] = { "duration" };
            std::vector<Ort::Value> iv; iv.push_back (I (P.idFlat, P.idShape)); iv.push_back (F (P.dpv, P.dpShape)); iv.push_back (F (P.tmask, P.tmShape));
            auto o = d->dp->Run (Ort::RunOptions { nullptr }, in, iv.data(), iv.size(), out, 1);
            const float* p = o[0].GetTensorData<float>();
            for (int64_t b = 0; b < bsz; ++b)
            {
                const double sp = (size_t) b < speeds.size() ? speeds[(size_t) b] : 1.0;
                dur[(size_t) b] = p[b] / (float) std::clamp (sp, 0.5, 2.5);
            }
        }
        if (abort && abort()) return res;
        // ---- encodeur de texte
        std::vector<float> temb; std::vector<int64_t> tembShape;
        {
            const char* in[] = { "text_ids", "style_ttl", "text_mask" }; const char* out[] = { "text_emb" };
            std::vector<Ort::Value> iv; iv.push_back (I (P.idFlat, P.idShape)); iv.push_back (F (P.ttl, P.ttlShape)); iv.push_back (F (P.tmask, P.tmShape));
            auto o = d->te->Run (Ort::RunOptions { nullptr }, in, iv.data(), iv.size(), out, 1);
            auto info = o[0].GetTensorTypeAndShapeInfo(); tembShape = info.GetShape();
            const float* p = o[0].GetTensorData<float>(); temb.assign (p, p + info.GetElementCount());
        }
        // ---- latent bruite : une graine par texte (meme texte + meme prise = meme rendu, quel que soit le lot)
        const int chunk = d->baseChunk * d->compress, ld = d->ldim * d->compress;
        float dmax = 0; for (float x : dur) dmax = std::max (dmax, x);
        const int64_t T = std::max<int64_t> (1, (int64_t) std::ceil ((double) dmax * sr / chunk));
        std::vector<float> xt ((size_t) (bsz * ld * T), 0.f), lmask ((size_t) (bsz * T), 0.f);
        for (int64_t b = 0; b < bsz; ++b)
        {
            const int64_t len = std::min<int64_t> (T, (int64_t) std::ceil ((double) (int64_t) (dur[(size_t) b] * sr) / chunk));
            for (int64_t t = 0; t < T; ++t) lmask[(size_t) (b * T + t)] = t < len ? 1.f : 0.f;
            const uint32_t sd = (size_t) b < seeds.size() ? seeds[(size_t) b] : 1u;
            std::mt19937 gen (sd ? sd : 1u); std::normal_distribution<float> nd (0.f, 1.f);
            for (int64_t c = 0; c < ld; ++c) for (int64_t t = 0; t < len; ++t)
                xt[(size_t) ((b * ld + c) * T + t)] = nd (gen);
        }
        const std::vector<int64_t> xShape { bsz, ld, T }, lmShape { bsz, 1, T }, sShape { bsz };
        std::vector<float> total ((size_t) bsz, (float) steps);
        for (int s = 0; s < steps; ++s)
        {
            if (abort && abort()) return res;
            std::vector<float> curStep ((size_t) bsz, (float) s);
            const char* in[] = { "noisy_latent", "text_emb", "style_ttl", "text_mask", "latent_mask", "total_step", "current_step" };
            const char* out[] = { "denoised_latent" };
            std::vector<Ort::Value> iv;
            iv.push_back (F (xt, xShape)); iv.push_back (F (temb, tembShape)); iv.push_back (F (P.ttl, P.ttlShape)); iv.push_back (F (P.tmask, P.tmShape));
            iv.push_back (F (lmask, lmShape)); iv.push_back (F (total, sShape)); iv.push_back (F (curStep, sShape));
            auto o = d->ve->Run (Ort::RunOptions { nullptr }, in, iv.data(), iv.size(), out, 1);
            const float* p = o[0].GetTensorData<float>(); std::copy (p, p + xt.size(), xt.begin());
        }
        if (abort && abort()) return res;
        // ---- vocodeur
        {
            const char* in[] = { "latent" }; const char* out[] = { "wav_tts" };
            std::vector<Ort::Value> iv; iv.push_back (F (xt, xShape));
            auto o = d->voc->Run (Ort::RunOptions { nullptr }, in, iv.data(), iv.size(), out, 1);
            auto info = o[0].GetTensorTypeAndShapeInfo(); const auto shp = info.GetShape();
            const int64_t W = shp.empty() ? 0 : shp.back();
            const float* p = o[0].GetTensorData<float>();
            for (int64_t b = 0; b < bsz; ++b)
            {
                const int64_t n = std::min<int64_t> (W, (int64_t) (dur[(size_t) b] * sr));
                res[(size_t) b].assign (p + b * W, p + b * W + std::max<int64_t> (0, n));
            }
        }
    }
    catch (const std::exception& e) { err = std::string ("synthese impossible : ") + e.what(); }
    return res;
}
} // namespace ovni
