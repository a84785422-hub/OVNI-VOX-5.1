// OVNI VOX - preparation de la voix (C++ standard uniquement).
// Les voix studio sortent propres du modele (44,1 kHz, pleine bande) : AUCUN effet n'est applique
// (ni EQ, ni compression, ni excitateur, ni saturation). Seuls des gestes techniques neutres,
// identiques pour toutes les voix, tous les modes et tous les styles :
//   - passe-haut 2e ordre a 50 Hz (supprime le continu / les infra-basses inaudibles)
//   - niveau homogene (gain fixe par morceau, pas de compression)
//   - fondus anti-clic de quelques millisecondes
#pragma once
#include <cmath>
#include <vector>
#include <algorithm>

namespace ovni
{
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set (double nb0, double nb1, double nb2, double a0, double na1, double na2) { b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0; }
    static constexpr double kPi = 3.14159265358979323846;
    void highpass (double sr, double f, double q = 0.707) { const double w = 2 * kPi * f / sr, c = std::cos (w), a = std::sin (w) / (2 * q); set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + a, -2 * c, 1 - a); }
    void lowpass  (double sr, double f, double q = 0.707) { const double w = 2 * kPi * f / sr, c = std::cos (w), a = std::sin (w) / (2 * q); set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + a, -2 * c, 1 - a); }
    inline float process (float x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return (float) y; }
    void reset() { z1 = z2 = 0; }
};

inline void runBiquad (Biquad& f, std::vector<float>& x) { f.reset(); for (auto& v : x) v = f.process (v); }

// Niveau homogene : RMS des parties actives ramene a ~ -20 dBFS (gain unique, aucune dynamique modifiee)
inline void levelVoice (std::vector<float>& x)
{
    if (x.size() < 64) return;
    float pk = 0; for (float v : x) pk = std::max (pk, std::fabs (v));
    if (pk < 1e-6f) return;
    double s = 0; size_t c = 0;
    for (float v : x) if (std::fabs (v) > pk * 0.05f) { s += (double) v * v; ++c; }
    if (c == 0) return;
    const double rms = std::sqrt (s / (double) c);
    const float g = (float) std::min ({ 12.0, 0.10 / std::max (rms, 1e-6), 0.95 / pk });
    for (auto& v : x) v *= g;
}

inline void prepareVoice (std::vector<float>& x, double sr)
{
    if (x.size() < 64) return;
    { Biquad hp; hp.highpass (sr, 50.0); runBiquad (hp, x); }
    levelVoice (x);
    const int fi = std::min ((int) x.size() / 4, (int) (sr * 0.002)), fo = std::min ((int) x.size() / 4, (int) (sr * 0.008));
    for (int i = 0; i < fi; ++i) x[(size_t) i] *= (float) i / (float) fi;
    for (int i = 0; i < fo; ++i) x[x.size() - 1 - (size_t) i] *= (float) i / (float) fo;
}
} // namespace ovni
