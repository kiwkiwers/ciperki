// Small tools shared by every part of the engine: vectors, noise, fast math, oversampling, antialiased shapers.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#if defined(__SSE2__) || defined(_M_X64) || defined(__EMSCRIPTEN__)
 #include <emmintrin.h>
 #define CIP_SSE 1
#endif

namespace cip {

#if CIP_SSE
struct F4 { __m128 v; F4() : v (_mm_setzero_ps()) {} F4 (__m128 x) : v (x) {} F4 (float x) : v (_mm_set1_ps (x)) {} static F4 load (const float* p) { return _mm_loadu_ps (p); } void store (float* p) const { _mm_storeu_ps (p, v); }
    friend F4 operator+ (F4 a, F4 b) { return _mm_add_ps (a.v, b.v); } friend F4 operator- (F4 a, F4 b) { return _mm_sub_ps (a.v, b.v); } friend F4 operator* (F4 a, F4 b) { return _mm_mul_ps (a.v, b.v); }
    void pair (float& even, float& odd) const { const __m128 t = _mm_add_ps (v, _mm_movehl_ps (v, v)); even = _mm_cvtss_f32 (t); odd = _mm_cvtss_f32 (_mm_shuffle_ps (t, t, 1)); } };
#else
struct F4 { float v[4]; F4() : v {} {} F4 (float x) : v { x, x, x, x } {} static F4 load (const float* p) { F4 r; for (int i = 0; i < 4; ++i) r.v[i] = p[i]; return r; } void store (float* p) const { for (int i = 0; i < 4; ++i) p[i] = v[i]; }
    friend F4 operator+ (F4 a, F4 b) { for (int i = 0; i < 4; ++i) a.v[i] += b.v[i]; return a; } friend F4 operator- (F4 a, F4 b) { for (int i = 0; i < 4; ++i) a.v[i] -= b.v[i]; return a; } friend F4 operator* (F4 a, F4 b) { for (int i = 0; i < 4; ++i) a.v[i] *= b.v[i]; return a; }
    void pair (float& even, float& odd) const { even = v[0] + v[2]; odd = v[1] + v[3]; } };
#endif

#if CIP_SSE
inline F4 vmin (F4 a, F4 b) { return _mm_min_ps (a.v, b.v); } inline F4 vmax (F4 a, F4 b) { return _mm_max_ps (a.v, b.v); } inline F4 vsqrt (F4 a) { return _mm_sqrt_ps (a.v); } inline F4 vdiv (F4 a, F4 b) { return _mm_div_ps (a.v, b.v); }
inline F4 vless (F4 a, F4 b) { return _mm_cmplt_ps (a.v, b.v); } inline F4 vpick (F4 mask, F4 yes, F4 no) { return _mm_or_ps (_mm_and_ps (mask.v, yes.v), _mm_andnot_ps (mask.v, no.v)); }
inline float vsum (F4 a) { float e, o; a.pair (e, o); return e + o; } inline bool vany (F4 mask) { return _mm_movemask_ps (mask.v) != 0; }
#else
inline F4 vmin (F4 a, F4 b) { for (int i = 0; i < 4; ++i) a.v[i] = std::min (a.v[i], b.v[i]); return a; } inline F4 vmax (F4 a, F4 b) { for (int i = 0; i < 4; ++i) a.v[i] = std::max (a.v[i], b.v[i]); return a; } inline F4 vsqrt (F4 a) { for (auto& x : a.v) x = std::sqrt (x); return a; } inline F4 vdiv (F4 a, F4 b) { for (int i = 0; i < 4; ++i) a.v[i] /= b.v[i]; return a; }
inline F4 vless (F4 a, F4 b) { for (int i = 0; i < 4; ++i) a.v[i] = a.v[i] < b.v[i] ? 1.f : 0.f; return a; } inline F4 vpick (F4 m, F4 y, F4 n) { for (int i = 0; i < 4; ++i) m.v[i] = m.v[i] != 0 ? y.v[i] : n.v[i]; return m; }
inline float vsum (F4 a) { return a.v[0] + a.v[1] + a.v[2] + a.v[3]; } inline bool vany (F4 m) { return m.v[0] != 0 || m.v[1] != 0 || m.v[2] != 0 || m.v[3] != 0; }
#endif
inline F4 vclip (F4 x) { return vdiv (x, vsqrt (F4 (1.f) + x * x)); } // x / sqrt(1+x²)

constexpr double kPi = 3.14159265358979323846;

template <class T> inline T clamp01 (T v) { return v < T (0) ? T (0) : v > T (1) ? T (1) : v; }
inline float mixf (float a, float b, float t) { return a + (b - a) * t; }
inline float sstep (float a, float b, float x) { x = clamp01 ((x - a) / (b - a)); return x * x * (3 - 2 * x); }

// 0..1 controls to physical units (identical to the interface)
inline float F0 (float v) { return 45.f * std::exp2 (v * 5.5f); }
inline float FB (float v) { return 32.f * std::exp2 (v * 2.f); }
inline float TB (float v) { return .06f * std::exp2 (v * 4.3f); }
inline float TT (float v) { return .03f * std::exp2 (v * 6.f); }
inline float FA (float v) { return 500.f * std::exp2 (v * 4.6f); }
inline float TA (float v) { return .012f * std::exp2 (v * 6.6f); }
inline float iF0 (float f) { return std::log2 (f / 45.f) / 5.5f; }
inline float iFB (float f) { return std::log2 (f / 32.f) / 2.f; }

struct Rng {
    uint64_t s = 0x9E3779B97F4A7C15ull;
    void seed (uint64_t v) { s = (v + 1) * 0x9E3779B97F4A7C15ull; next(); next(); }
    uint32_t next() { s ^= s >> 12; s ^= s << 25; s ^= s >> 27; return (uint32_t) ((s * 2685821657736338717ull) >> 32); }
    float uni() { return (float) next() * 2.3283064365e-10f; }
    float bi() { return uni() * 2.f - 1.f; }
    float gauss() { return std::sqrt (-2 * std::log (uni() + 1e-9f)) * std::cos (6.2831853f * uni()); }
    float expo() { return -std::log (uni() + 1e-7f); }                      // waiting time, average 1
    float lg (float a, float b) { return a * std::pow (b / a, uni()); }      // evenly spread in octaves
};
struct FastNoise { // cheap white noise for the audio loop
    uint32_t s = 22222;
    float operator()() { s = s * 1664525u + 1013904223u; return (float) (int32_t) s * 4.6566129e-10f; }
};
inline float hash01 (float n) { double x = std::sin (n * 127.1 + 11.7) * 43758.5453; return (float) (x - std::floor (x)); }

// vector-friendly approximations, accurate to about 1e-6 in the ranges used
inline float fexp2 (float x) {
    x = std::max (-100.f, std::min (100.f, x));
    const float fi = (float) (int) (x + (x < 0 ? -.5f : .5f)), f = x - fi; // nearest integer, so values near 1 stay exact
    const float p = 1.f + f * (.69314718f + f * (.24022651f + f * (.05550411f + f * (.00961813f + f * (.00133336f + f * .00015404f)))));
    union { int32_t i; float v; } u; u.i = ((int32_t) fi + 127) << 23; return u.v * p;
}
inline void fsincos (float w, float& s, float& c) { // w in [0, pi]
    const float x = w - 1.5707963f, x2 = x * x;
    c = -x * (1.f + x2 * (-.16666667f + x2 * (.0083333310f + x2 * (-.00019840874f + x2 * 2.7525562e-6f))));
    s = 1.f + x2 * (-.5f + x2 * (.041666638f + x2 * (-.0013888378f + x2 * (2.4760495e-5f - x2 * 2.6051615e-7f))));
}

struct Noise8 { // eight independent white noises at once (xorshift per lane)
    alignas (16) uint32_t s[8] { 1, 2, 3, 4, 5, 6, 7, 8 };
    void seed (Rng& r) { for (auto& x : s) x = r.next() | 1u; }
#if CIP_SSE
    static F4 step (__m128i& x) { x = _mm_xor_si128 (x, _mm_slli_epi32 (x, 13)); x = _mm_xor_si128 (x, _mm_srli_epi32 (x, 17)); x = _mm_xor_si128 (x, _mm_slli_epi32 (x, 5)); return _mm_mul_ps (_mm_cvtepi32_ps (x), _mm_set1_ps (4.6566129e-10f)); }
    void next (F4& a, F4& b) { __m128i* p = reinterpret_cast<__m128i*> (s); a = step (p[0]); b = step (p[1]); }
#else
    void next (F4& a, F4& b) { float f[8]; for (int i = 0; i < 8; ++i) { uint32_t x = s[i]; x ^= x << 13; x ^= x >> 17; x ^= x << 5; s[i] = x; f[i] = (float) (int32_t) x * 4.6566129e-10f; } a = F4::load (f); b = F4::load (f + 4); }
#endif
};

struct Noise4 { // four independent white noises per call, -1..1
    alignas (16) uint32_t s[4] { 1, 2, 3, 4 }; void seed (Rng& r) { for (auto& x : s) x = r.next() | 1u; }
#if CIP_SSE
    F4 operator()() { __m128i* p = reinterpret_cast<__m128i*> (s); return Noise8::step (*p); }
#else
    F4 operator()() { float f[4]; for (int i = 0; i < 4; ++i) { uint32_t x = s[i]; x ^= x << 13; x ^= x >> 17; x ^= x << 5; s[i] = x; f[i] = (float) (int32_t) x * 4.6566129e-10f; } return F4::load (f); }
#endif
};

// ───────── polyphase IIR half-band pair for 2x oversampling (elliptic design, about 100 dB) ─────────
struct HalfbandCoefs {
    static constexpr int N = 8; double c[N];
    HalfbandCoefs() {
        const double tr = .06; double k = std::tan ((1 - tr * 2) * kPi / 4); k *= k;
        const double kk = std::pow (1 - k * k, .25), e = .5 * (1 - kk) / (1 + kk), e4 = e * e * e * e, q = e * (1 + e4 * (2 + e4 * (15 + 150 * e4)));
        const int order = N * 2 + 1;
        for (int n = 0; n < N; ++n) {
            const int ci = n + 1; double num = 0, den = 0; int j = 1;
            for (int i = 0; i < 12; ++i, j = -j) num += std::pow (q, i * (i + 1)) * std::sin ((i * 2 + 1) * ci * kPi / order) * j;
            j = -1; for (int i = 1; i < 12; ++i, j = -j) den += std::pow (q, i * i) * std::cos (i * 2 * ci * kPi / order) * j;
            const double ww = num * std::pow (q, .25) / (den + .5), w2 = ww * ww, x = std::sqrt ((1 - w2 * k) * (1 - w2 / k)) / (1 + w2);
            c[n] = (1 - x) / (1 + x);
        }
    }
};
inline const HalfbandCoefs& hb() { static const HalfbandCoefs h; return h; }
struct Halfband { // one direction; holds two all-pass chains
    double x[2][4] {}, y[2][4] {};
    void reset() { std::memset (x, 0, sizeof x); std::memset (y, 0, sizeof y); }
    double chain (int p, double v, const double* c) { for (int i = 0; i < 4; ++i) { const double o = (v - y[p][i]) * c[p + i * 2] + x[p][i]; x[p][i] = v; y[p][i] = o; v = o; } return v; }
    void up (double in, double& a, double& b) { const double* c = hb().c; a = chain (0, in, c); b = chain (1, in, c); }
    double down (double a, double b) { const double* c = hb().c; return .5 * (chain (0, b, c) + chain (1, a, c)); }
};
// ───────── antialiased shapers ─────────
struct SoftClip { // x / sqrt(1+x²): warm, and its antiderivative is exact and cheap
    double x1 = 0, F1 = 1;
    double operator() (double x) { const double F = std::sqrt (1 + x * x), d = x - x1; double y; if (std::abs (d) > 1e-5) y = (F - F1) / d; else { const double m = .5 * (x + x1); y = m / std::sqrt (1 + m * m); } x1 = x; F1 = F; return y; }
};
struct SinFold {
    double x1 = 0, F1 = -1 / 3.6;
    double operator() (double x) { const double z = 1.8 * x, q = z * z, sn = z * (1 + q * (-1 / 6. + q * (1 / 120. + q * (-1 / 5040. + q * (1 / 362880. + q * (-1 / 39916800. + q * (1 / 6227020800. - q / 1307674368000.))))))), F = (2 * sn * sn - 1) / 3.6, d = x - x1; const double y = std::abs (d) > 1e-5 ? (F - F1) / d : std::sin (1.8 * (x + x1)); x1 = x; F1 = F; return y; }
};

inline float sinTurn (double turns) { // sine of a phase counted in turns
    float x = (float) (turns - (double) (int) turns); if (x > .25f) x = x < .75f ? .5f - x : x - 1; const float z = x * 6.2831853f, z2 = z * z; // turns >= 0
    return z * (1.f + z2 * (-.16666667f + z2 * (.0083333310f + z2 * (-.00019840874f + z2 * 2.7525562e-6f))));
}
} // namespace cip
