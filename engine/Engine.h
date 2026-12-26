// ciperki sound engine. Plain C++17, no dependencies, no allocation while running.
// The same file is compiled into the plugin and, as WebAssembly, into the browser preview.
//
//   body   nonlinear modal synthesis: complex rotating resonators, Berger-style tension modulation for skins,
//          energy cascade into a dense plate cluster for metal
//   morph  1D optimal transport between the resonances of five sounds, so partials slide and never crossfade
//   air    eight noise bands, each with its own level and decay
//   drive  first-order antiderivative antialiasing on top of oversampling
//   room   sympathetic resonators tuned to the kit, plus an eight-line feedback delay network
//   back   a backwards hit is computed, not played back: every resonator grows toward its strike instead of fading from it
//   filter four-pole zero-delay state variable filter per drum; echo: one tape-like ping-pong line per drum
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

constexpr int kPads = 16, kModes = 12, kBands = 8, kAnch = 5, kVoices = 25, kAudition = 16, kKeyVoice = 17;
constexpr int kSeg = 60, kD0 = 64, kDense = 48, kRes = 112, kOuts = 17;   // resonators per voice: 60 morphing + 48 plate modes
enum Key { P, BOOM, BP, BL, BD, BODY, MAT, TAIL, CLICK, CT, SMACK, AIR, AT, AL, MB, W, kKeys };
constexpr int kSnd = kKeys + kModes * 3 + kBands * 2;           // 68 numbers describe one sound
enum PadParam { X, Y, T_CLICK, T_SMACK, T_AIR, T_BODY, T_TAIL, T_BOOM, T_PITCH, LVL, PAN, kPP };
enum FxParam { F_FILTER, F_RESO, F_ECHO, kFx };
enum { G_ROOM = kPads * kPP, G_FIN, G_DUST, G_DUCK, FX0, kParams = FX0 + kPads * kFx };
constexpr int kPadFlat = 508, kSrc = 9, kSrcFlat = 24, kGlobFlat = 8 + kSrc * kSrcFlat, kMaxSeq = 512, kSnip = 96000;
constexpr int kPadFlat1 = 492, kSrc1 = 7, kGlobFlat1 = 8 + kSrc1 * kSrcFlat, kParams1 = 180; // version 1 layouts, which are the start of today's
constexpr double kRollBeats[9] = { 1, .5, 1 / 3., .25, 1 / 6., .125, 1 / 12., 1 / 16., 1 / 32. }, kBackBeats[6] = { 0, .25, .5, 1, 2, 4 }, kEchoBeats[8] = { .125, 1 / 6., .25, 1 / 3., .5, .75, 1, 1.5 };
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

struct alignas (16) Sound { float k[kKeys]; float m[kModes * 3]; float b[kBands * 2]; };
static_assert (sizeof (Sound) == kSnd * sizeof (float), "Sound must stay a flat block of floats");

struct alignas (16) PadState {
    Sound a[kAnch] {}; float sc = 0, tw[9] {}, ch[3] { 1, 0, 0 }; bool pathOn = false; int by = 2, np = 0; float pts[48][2] {};
    int nm = 0; struct Mod { int s, d; float a; } mods[12] {}; int choke = 0, out = 0; bool audible = true;
    // what one note does
    bool gate = false; int rollN = 0, rollRate = 3, back = 0, backLen = 0, echoT = 4; float rollAcc = 0, rollPit = 0, rollLev = 0, aFlt = 0, aRes = 0; // rollN: 0 off, -1 while held, else how many
    // optimal transport plan between the five sounds' resonances, built once per change
    int ns = 0; float q[kAnch][kSeg] {}, dl[kAnch][kSeg] {}, mass[kSeg] {}, mid[kSeg] {}, atot[kAnch] {};

    void read (const float* f) {
        std::memcpy (a, f, sizeof a); f += kAnch * kSnd; sc = *f++; for (auto& t : tw) t = *f++; for (auto& c : ch) c = *f++;
        pathOn = *f++ > .5f; by = (int) *f++; np = std::min (48, std::max (0, (int) *f++)); std::memcpy (pts, f, sizeof pts); f += 96;
        nm = std::min (12, std::max (0, (int) *f++)); for (auto& m : mods) { m.s = std::min (kSrc - 1, std::max (0, (int) f[0])); m.d = (int) f[1]; m.a = f[2]; f += 3; }
        choke = (int) *f++; out = std::min (kOuts - 1, std::max (0, (int) *f++)); audible = *f++ > .5f;
        gate = *f++ > .5f; rollN = std::min (64, std::max (-1, (int) *f++)); rollRate = std::min (8, std::max (0, (int) *f++)); rollAcc = *f++; rollPit = *f++; rollLev = *f++; back = std::min (2, std::max (0, (int) *f++)); backLen = std::min (5, std::max (0, (int) *f++)); echoT = std::min (7, std::max (0, (int) *f++)); aFlt = *f++; aRes = *f++; plan();
    }
    void plan() {
        float cdf[kAnch][kModes + 1]; int ord[kAnch][kModes]; float br[kAnch * kModes + 2]; int nb = 0; br[nb++] = 0;
        for (int i = 0; i < kAnch; ++i) {
            for (int j = 0; j < kModes; ++j) ord[i][j] = j;
            const float* m = a[i].m; std::sort (ord[i], ord[i] + kModes, [m] (int x, int y) { return m[x * 3] < m[y * 3]; });
            float t = 1e-6f; for (int j = 0; j < kModes; ++j) t += std::max (0.f, m[j * 3 + 1]); atot[i] = t; cdf[i][0] = 0;
            for (int j = 0; j < kModes; ++j) { cdf[i][j + 1] = cdf[i][j] + std::max (0.f, m[ord[i][j] * 3 + 1]) / t; br[nb++] = std::min (1.f, cdf[i][j + 1]); }
        }
        std::sort (br, br + nb); ns = 0; int at[kAnch] {};
        for (int n = 0; n + 1 < nb && ns < kSeg; ++n) {
            const float w = br[n + 1] - br[n]; if (w < 2e-5f) continue; const float u = br[n] + w * .5f; mass[ns] = w; mid[ns] = u;
            for (int i = 0; i < kAnch; ++i) { while (at[i] < kModes - 1 && cdf[i][at[i] + 1] < u) ++at[i]; const float* m = a[i].m + ord[i][at[i]] * 3; q[i][ns] = m[0]; dl[i][ns] = std::log2 (std::max (.01f, m[2])); }
            ++ns;
        }
    }
};
struct Src { float v[kSrcFlat] {}; };
struct Globals { int key = -1, scale = 0, dpad = 0; bool rep = false; int keys = -1; float bpm = 112, bendRange = 2; Src src[kSrc]; void read (const float* f) { bendRange = f[6] > 0 ? f[6] : 2; key = (int) f[0]; scale = (int) f[1]; dpad = (int) f[2]; rep = f[3] > .5f; keys = (int) f[4]; bpm = std::max (20.f, f[5]); for (int i = 0; i < kSrc; ++i) for (int k = 0; k < kSrcFlat; ++k) src[i].v[k] = f[8 + i * kSrcFlat + k]; } };

// Wait-free handover of a value from one writer thread to the audio thread
template <class T> struct Handover {
    T buf[3]; std::atomic<int> mid { 1 }; int w = 0, r = 2;
    T& back() { return buf[w]; }
    void publish() { w = mid.exchange (w | 4, std::memory_order_acq_rel) & 3; }
    bool fetch() { if (! (mid.load (std::memory_order_acquire) & 4)) return false; r = mid.exchange (r, std::memory_order_acq_rel) & 3; return true; }
    const T& get() const { return buf[r]; }
};

struct HitInfo { int pad = 0; float vel = 0, x = 0, y = 0, dur = 0, fromX = -1, fromY = -1, n = 0, semis = 0, flt = 0, res = 0; Sound s {}; };
struct SeqEvent { float beat, pad, vel; };
struct Snip { int n = 0; float rate = 48000; float d[kSnip] {}; }; // a piece of a recording, to hear what was found in it
struct Transport { bool playing = false; double ppq = 0, bpm = 0; };

class Engine {
public:
    std::atomic<float> param[kParams];
    Handover<PadState> pad[kPads + 1]; Handover<Globals> glob;
    struct Seq { int n = 0; float len = 4; SeqEvent e[kMaxSeq] {}; }; Handover<Seq> seq; std::atomic<bool> preview { false };
    bool dry = false, still = false; // no kit effects, no hit-to-hit variation (used when matching samples)
    std::atomic<float> meter[kPads] {}, peakL { 0 }, peakR { 0 }, wheelNow { 0 }, pressNow[kPads] {};
    Handover<Snip> snip;

    Engine() { for (auto& p : param) p = 0; for (int i = 0; i < kPads; ++i) { param[i * kPP + X] = .5f; param[i * kPP + Y] = .5f; param[i * kPP + LVL] = .8f; param[i * kPP + PAN] = .5f; } param[G_ROOM] = .28f; param[G_FIN] = .45f; prepare (48000); }

    void prepare (double rate, bool full = true) {
        sr = rate; dt = 1 / rate; for (auto& v : voice) v = Voice(); now = 0; beats = 0; seqOn = false; duckEnv = 0; roomG = param[G_ROOM]; finG = param[G_FIN]; dustG = param[G_DUST]; dHold[0] = dHold[1] = 0; mnz.s = 22222; for (auto& h : mUp2) h.reset(); for (auto& h : mDn2) h.reset(); duckAt = 0; count = 1; phase = 0; for (auto& r : rt) r = Rt();
        if (full) { static const float fc[kBands] = { 250, 500, 1000, 2000, 4000, 7000, 11000, 15500 };
        for (int i = 0; i < kBands; ++i) { const double f = std::min ((double) fc[i], sr * .46), g = std::tan (kPi * f / sr), k = i < 4 ? 1.7 : 2.1, a1 = 1 / (1 + g * (g + k)); bg1[i] = (float) a1; bg2[i] = (float) (g * a1); bg3[i] = (float) (g * g * a1);
            // measure the band's own noise gain once, so levels mean the same at every sample rate
            float s1 = 0, s2 = 0, s3 = 0, s4 = 0; double e = 0; FastNoise nz; for (int n = 0; n < 24000; ++n) { const float x = nz(), v3 = x - s2, v1 = bg1[i] * s1 + bg2[i] * v3, v2 = s2 + bg2[i] * s1 + bg3[i] * v3; s1 = 2 * v1 - s1; s2 = 2 * v2 - s2; const float u3 = v1 - s4, u1 = bg1[i] * s3 + bg2[i] * u3, u2 = s4 + bg2[i] * s3 + bg3[i] * u3; s3 = 2 * u1 - s3; s4 = 2 * u2 - s4; if (n > 4000) e += u1 * u1; } bnorm[i] = (float) (1 / std::sqrt (e / 20000)); } }
        for (auto& r : roll) r = Roll(); for (int i = 0; i < kPads; ++i) { pressT[i] = pressS[i] = 0; held[i] = false; } wheelT = wheelS = bendT = bendS = 0; snOn = false;
        if (full && ! dry) { const size_t cap = (size_t) (sr * 2.02) + 8; for (auto& e : echo) { e.d.assign (cap, 0); e.clear(); } } else for (auto& e : echo) e.on = false;
        static const int dl[8] = { 1031, 1327, 1523, 1871, 2053, 2381, 2677, 3109 }; for (int i = 0; i < 8; ++i) { fdnLen[i] = std::min (kFdn - 1, (int) (dl[i] * sr / 48000 * .62)); fdnG[i] = (float) std::pow (10, -3 * fdnLen[i] / (sr * .55)); fdnLp[i] = 0; fdnPos[i] = 0; } if (full) std::memset (fdn, 0, sizeof fdn);
        std::memset (sRe, 0, sizeof sRe); std::memset (sIm, 0, sizeof sIm); symDirty = true; compEnv = 0; for (auto& h : mUp) h.reset(); for (auto& h : mDn) h.reset(); mClip[0] = mClip[1] = SoftClip(); dHold[0] = dHold[1] = 0; dLp[0] = dLp[1] = 0; dPhase = 1; hiss = 0;
    }

    // ───────── triggering (audio thread) ─────────
    void noteOn (int note, float vel) { sync(); const auto& g = glob.get(); if (g.keys >= 0) keyOn (g.keys, note - 60, vel, note); else if (note >= 36 && note < 36 + kPads) hit (note - 36, vel, true); }
    void noteOff (int note) { if (glob.get().keys < 0) { if (note >= 36 && note < 36 + kPads) release (note - 36); return; } pressT[glob.get().keys & 15] = 0; for (int i = kKeyVoice; i < kVoices; ++i) if (voice[i].on && voice[i].note == note) { voice[i].note = -1; voice[i].damp = (float) (1 - std::exp (-32 * dt / .09)); if (voice[i].back) voice[i].ogk = (float) std::exp (-dt / .02); } }
    // held: a release will follow, so "while held" rolls and "stops with the note" can work
    void hit (int i, float vel, bool isHeld = false) {
        sync(); if (i < 0 || i >= kPads) return; const auto& p = pad[i].get(); Roll& r = roll[i]; r = Roll(); held[i] = isHeld; lastPad = i; pressT[i] = pressS[i] = 0;
        if (p.rollN && p.audible) { r.on = true; r.held = isHeld; r.n = p.rollN > 0 ? p.rollN : isHeld ? 1 << 30 : 4; r.k = 1; r.vel = vel; r.gap = gapOf (p, 0); r.next = now + r.gap; if (r.n < 2) r.on = false; }
        trigger (voice[i], i, vel * rollLevel (p, 0), 0, i);
    }
    void release (int i) { if (i < 0 || i >= kPads) return; held[i] = false; pressT[i] = 0; const auto& p = pad[i].get(); if (p.rollN < 0 || p.gate) roll[i].on = false; if (p.gate && voice[i].on) voice[i].ogk = (float) std::exp (-dt / .009); }
    void bend (float x) { bendT = std::max (-1.f, std::min (1.f, x)); }   // -1..1, the range is a kit setting
    void wheel (float x) { wheelT = clamp01 (x); }
    void pressure (int note, float x) { const int k = glob.get().keys; if (k >= 0) pressT[k & 15] = clamp01 (x); else if (note >= 36 && note < 36 + kPads) pressT[note - 36] = clamp01 (x); }
    void channelPressure (float x) { x = clamp01 (x); const int k = glob.get().keys; if (k >= 0) { pressT[k & 15] = x; return; } bool any = false; for (int i = 0; i < kPads; ++i) if (held[i]) { pressT[i] = x; any = true; } if (! any) pressT[lastPad] = x; }
    void audition (float vel) { sync(); trigger (voice[kAudition], kPads, vel, 0, 0); }
    void keyOn (int i, float semis, float vel, int note) {
        sync(); int best = kKeyVoice; float bs = 1e9f;
        for (int v = kKeyVoice; v < kVoices; ++v) { if (voice[v].on && voice[v].semis == semis) { best = v; break; } const float s = voice[v].on ? voice[v].level + (voice[v].note >= 0 ? 10.f : 0.f) - (float) voice[v].t * .01f : -1; if (s < bs) { bs = s; best = v; } }
        trigger (voice[best], i, vel, semis, i); voice[best].note = note;
    }
    void panic() { for (auto& v : voice) if (v.on) { v.damp = .5f; v.ogk = (float) std::exp (-dt / .004); } for (auto& r : roll) r.on = false; for (auto& e : echo) e.clear(); snOn = false; }

    // out: kOuts stereo pairs (main first); null pairs are skipped and folded into main
    void process (float* const* out, int numOuts, int n, Transport tr) {
        sync(); if (tr.bpm <= 0) tr.bpm = glob.get().bpm; bpm = tr.bpm;
        if (tr.playing) { const double exp_ = beats; if (! wasPlaying || std::abs (tr.ppq - exp_) > .02) { if (! wasPlaying) restart (true); else if (tr.ppq < exp_ - .02) restart (false); } beats = tr.ppq; } else if (wasPlaying) for (auto& r : roll) r.on = false; wasPlaying = tr.playing; hostPlaying = tr.playing;
        const bool pv = preview.load(); if (pv && ! seqOn) { seqOn = true; if (! tr.playing) { beats = 0; restart (true); } seqCur = beats - 1e-9; } if (! pv) seqOn = false;
        int pos = 0; const double bps = bpm / 60 * dt;
        while (pos < n) {
            int len = std::min (n - pos, kBlk - phase);
            if (seqOn) len = runSeq (len, bps); len = runTimers (len);
            render (out, numOuts, pos, len); pos += len; phase = (phase + len) % kBlk; now += len * dt; beats += len * bps;
        }
        playSnip (out, n);
    }
    bool popHit (HitInfo& h) { const int r = hr.load(); if (r == hw.load (std::memory_order_acquire)) return false; h = hq[r]; hr.store ((r + 1) % kHq, std::memory_order_release); return true; }
    double beatNow() const { return beats; }
    double timeNow() const { return driftTime(); }

private:
    static constexpr int kBlk = 32, kFdn = 4096, kHq = 64;
    struct Pend { int in; float amp; int kind; };
    struct Voice {
        bool on = false; int pi = 0, note = -1; float semis = 0, damp = 0, level = 0; double t = 0; float vel = 1, jx = 0, jy = 0, hx = .5f, hy = .5f; float cn = 0, cgap = 0; float str = 1;
        alignas (32) float re[kRes] {}, im[kRes] {}, c[kRes] {}, s[kRes] {}, sg[kRes] {}, jit[kRes] {}, det[kRes] {}, gl[kRes] {}; int nr = 0, nd = 0; bool coef = false; float lastSig[8] {};
        double bph[2] {}, benv[2] {}; double bt[2] {}; int bs = 0; float bfade[2] {};
        alignas (32) float n1[kBands] {}, n2[kBands] {}, n3[kBands] {}, n4[kBands] {}, eMain[kBands] {}, ePre[kBands] {}, gb[kBands] {}, gbT[kBands] {}; FastNoise nz; Noise8 nb; float sq[6] {};
        float eSm = 0, eCl = 0, sm1 = 0, sm2 = 0, chp = 0, cx = 0; double chPh = 0; float chF = 0; float ap[128] {}; int app = 0;
        Halfband up, dn; SoftClip clip; SinFold fold; float norm = 1, normT = 1, bodyG = 0, bodyGT = 0, boomG = 0, boomGT = 0, gL = 0, gR = 0, drv = 1, foldA = 0, e0 = 1, amod = 0; float lqv[kSeg] {};
        Pend pend[12] {}; int np = 0; Rng rng; float mt = 0; bool fresh = false; int out = 0;
        Sound cur {}; float w[kAnch] { 1, 0, 0, 0, 0 };
        int back = 0; double u = 0; float ra[kRes] {}, lr[kRes] {}, rn[kBands] {}, rstr = 0, rsm = 0, rcl = 0; // backwards: time left until the strike, and what each part grows to
        float og = 1, ogk = 1, flt = 0, res = 0, fs[2][4] {}, fg = 0, ll = 0, lr2 = 0, dcL = 0, dcR = 0; int fm = 0;
    };
    struct Roll { bool on = false, held = false; int k = 0, n = 0; double next = 0, gap = 0; float vel = 0; } roll[kPads];
    struct Echo { // y = x + g² y[2T]: the tap at T is every odd repeat, the tap at 2T every even one, which is a ping-pong from one line
        std::vector<float> d; int w = 0; bool on = false; float env = 0, lp = 0, hp = 0, lp1 = 0; double T = 0;
        void clear() { if (on) std::fill (d.begin(), d.end(), 0.f); w = 0; on = false; env = lp = hp = lp1 = 0; T = 0; }
        float read (double at) const { const int c = (int) d.size(); double x = w - at; if (x < 0) x += c; const int i = (int) x; const float f = (float) (x - i); const int j = i + 1 >= c ? i + 1 - c : i + 1; return d[(size_t) i] + (d[(size_t) j] - d[(size_t) i]) * f; }
    } echo[kPads]; float echoAmt[kPads] {}, echoIn[kPads][32] {}; int echoOut[kPads] {}; bool echoDk[kPads] {};
    float pressT[kPads] {}, pressS[kPads] {}, wheelT = 0, wheelS = 0, bendT = 0, bendS = 0; bool held[kPads] {}; int lastPad = 0; bool snOn = false; double snPos = 0;
    double sr = 48000, dt = 1 / 48000., now = 0, beats = 0, bpm = 112; bool wasPlaying = false, hostPlaying = false, seqOn = false; int phase = 0; uint64_t count = 1;
    Voice voice[kVoices]; struct Rt { float n = 0; double last = -1e6; float vel = 0; } rt[kPads + 1];
    float bg1[kBands], bg2[kBands], bg3[kBands], bnorm[kBands];
    HitInfo hq[kHq]; std::atomic<int> hw { 0 }, hr { 0 };
    // master
    float fdn[8][kFdn], fdnLp[8]; int fdnLen[8], fdnPos[8]; float fdnG[8]; alignas (32) float sRe[32], sIm[32], sC[32], sS[32], sA[32]; bool symDirty = true;
    float duckEnv = 0, duckAt = 0, compEnv = 0, dHold[2] {}, dLp[2] {}, dPhase = 1, hiss = 0; Halfband mUp[2], mDn[2], mUp2[2], mDn2[2]; SoftClip mClip[2]; FastNoise mnz; float mGain = 1, roomG = 0, dustG = 0, finG = 0;

    void sync() { for (auto& p : pad) if (p.fetch()) { symDirty = true; } glob.fetch(); seq.fetch(); if (snip.fetch()) { snOn = snip.get().n > 0; snPos = 0; } }
    void restart (bool clean) { // the song starts or loops. With "same every time" on, a start also clears whatever was still ringing
        for (auto& r : rt) { r.n = 0; r.last = -1e6; } for (auto& r : roll) if (! r.held) r.on = false; if (! clean || ! glob.get().rep) return;
        count = 1; now = 0; phase = 0; for (auto& v : voice) v = Voice(); for (auto& e : echo) e.clear(); for (auto& r : roll) r.on = false; clearMaster();
    }
    void clearMaster() { std::memset (fdn, 0, sizeof fdn); for (int i = 0; i < 8; ++i) { fdnLp[i] = 0; fdnPos[i] = 0; } std::memset (sRe, 0, sizeof sRe); std::memset (sIm, 0, sizeof sIm); compEnv = duckEnv = duckAt = hiss = 0; mnz.s = 22222; roomG = param[G_ROOM]; finG = param[G_FIN]; dustG = param[G_DUST]; for (int c = 0; c < 2; ++c) { mUp[c].reset(); mDn[c].reset(); mUp2[c].reset(); mDn2[c].reset(); mClip[c] = SoftClip(); dHold[c] = dLp[c] = 0; } dPhase = 1; }
    double lfoBeats() const { return beats; }
    double driftTime() const { return hostPlaying || seqOn ? beats * 60 / bpm : now; }

    double seqCur = 0; // events before this beat have been played
    int runSeq (int len, double bps) {
        const auto& q = seq.get(); if (q.n == 0) return len; const double a = beats, eps = bps * .5; if (std::abs (a - seqCur) > .25) seqCur = a - eps;
        const double bar = std::floor (a / q.len) * q.len; double nextAt = 1e18;
        for (int lap = -1; lap < 2; ++lap) { const double at0 = bar + lap * q.len; const float from = (float) (std::max (0., seqCur) - at0); // events are sorted by beat
            for (const SeqEvent* e = std::lower_bound (q.e, q.e + q.n, from, [] (const SeqEvent& x, float b) { return x.beat < b; }); e < q.e + q.n; ++e) { const double at = at0 + e->beat; if (at < seqCur) continue; if (at < a + eps) hit ((int) e->pad, e->vel); else { nextAt = std::min (nextAt, at); break; } } }
        seqCur = a + eps; return std::max (1, std::min (len, (int) std::ceil ((nextAt - a) / bps - .5)));
    }

    // ───────── rolls and backwards hits: things that happen later than the note that asked for them ─────────
    double gapOf (const PadState& p, int k) const { const double b = kRollBeats[p.rollRate] * 60 / bpm; return std::max (.006, std::min (b * 4, b * std::exp2 (-p.rollAcc * .3 * k))); }
    static float rollLevel (const PadState& p, int k) { if (! p.rollN || p.rollLev == 0) return 1; if (p.rollLev < 0) return std::exp2 (p.rollLev * .45f * k); const float a = 1 - .85f * p.rollLev; return std::min (1.f, a + (1 - a) * k / 8); }
    int runTimers (int len) {
        double nx = 1e18; const double eps = dt * .5;
        for (int i = 0; i < kPads; ++i) { Roll& r = roll[i]; if (! r.on) continue; if (r.next <= now + eps) { const auto& p = pad[i].get(); const float lv = rollLevel (p, r.k); if (! p.rollN || (p.rollLev < 0 && lv < .02f)) { r.on = false; continue; } trigger (voice[i], i, r.vel * lv, std::max (-24.f, std::min (24.f, p.rollPit * 2 * r.k)), i); r.gap = gapOf (p, r.k); r.next += r.gap; if (++r.k >= r.n) { r.on = false; continue; } } nx = std::min (nx, r.next); }
        for (auto& v : voice) if (v.on && v.back) { if (v.u <= eps) land (v); else nx = std::min (nx, now + v.u); }
        return std::max (1, std::min (len, (int) std::min (1e6, std::ceil ((nx - now) / dt - .5))));
    }
    void land (Voice& v) { // a backwards hit reaches its strike: stop there, or let the real hit land
        const int m = v.back; v.back = 0; v.u = 0; v.coef = false; if (m == 1) { v.ogk = (float) std::exp (-dt / .002); return; }
        for (int k = 0; k < kRes; ++k) { v.re[k] *= .25f; v.im[k] *= .25f; } for (auto& x : v.eMain) x *= .3f; v.t = 0; update (v, true); strike (v, v.rstr, 1); if (v.pi == glob.get().dpad) duckAt = std::max (duckAt, .35f + .65f * v.vel);
    }
    void playSnip (float* const* out, int n) { if (! snOn) return; const Snip& q = snip.get(); const double st = q.rate * dt; for (int i = 0; i < n; ++i) { const int k = (int) snPos; if (k + 2 >= q.n) { snOn = false; return; } const float f = (float) (snPos - k), x = q.d[std::max (0, k - 1)], a = q.d[k], b = q.d[k + 1], c = q.d[k + 2], y = a + .5f * f * (b - x + f * (2 * x - 5 * a + 4 * b - c + f * (3 * (a - b) + c - x))); out[0][i] += y * .8f; out[1][i] += y * .8f; snPos += st; } }

    // ───────── modulators ─────────
    struct Ctx { float n, gap, vel; double th; int pi; };
    float srcVal (int i, const Ctx& h, bool& live) const {
        const float* v = glob.get().src[i].v;
        switch (i) {
            case 0: case 1: { live = true; const double ph = lfoBeats() / std::max (.05f, v[1]), f = ph - std::floor (ph); switch ((int) v[0]) { case 0: return (float) std::sin (2 * kPi * f); case 1: { double z = f + .75; z -= std::floor (z); return (float) (1 - 4 * std::abs (z - .5)); } case 2: return (float) (1 - 2 * f); case 3: return f < .5 ? 1.f : -1.f; default: return hash01 ((float) std::fmod (std::floor (ph), 4096.)) * 2 - 1; } }
            case 2: { live = true; const float x = (float) (h.th / std::max (.01f, v[0])); const int n = (int) v[1]; const float* q = v + 2; if (x <= 0) return q[1]; for (int k = 1; k < n; ++k) if (x <= q[k * 2]) return mixf (q[k * 2 - 1], q[k * 2 + 1], (x - q[k * 2 - 2]) / std::max (.001f, q[k * 2] - q[k * 2 - 2])); return q[n * 2 - 1]; }
            case 3: { live = true; const double x = driftTime() * (.1 + v[0] * 3) + 27, k = std::floor (x), f = x - k; const float u = (float) (f * f * (3 - 2 * f)); return mixf (hash01 ((float) std::fmod (k, 8192.)), hash01 ((float) std::fmod (k + 1, 8192.)), u) * 2 - 1; }
            case 4: { const int n = std::max (1, (int) v[0]); return v[1 + (((int) h.n - 1) % n + n) % n]; }
            case 5: { live = true; const int p = std::min (kPads - 1, std::max (0, (int) v[0])); return (float) std::exp (-std::max (0., now - rt[p].last) / (.05 + v[1])); }
            case 7: live = true; return std::pow (clamp01 (h.pi < kPads ? pressS[h.pi] : 0), std::exp2 (v[0] * 4 - 2));
            case 8: live = true; return wheelS;
            default: return v[0] < .5f ? std::pow (clamp01 (h.vel), std::exp2 (v[1] * 4 - 2)) : std::pow (clamp01 (h.gap / std::max (.02f, v[2])), std::exp2 (v[1] * 4 - 2));
        }
    }
    static void weights (float x, float y, float* w) { static const float px[5] = { .5f, 0, 1, 0, 1 }, py[5] = { .5f, 0, 0, 1, 1 }; float t = 0; for (int i = 0; i < 5; ++i) { const float d = (x - px[i]) * (x - px[i]) + (y - py[i]) * (y - py[i]) + 2e-4f; w[i] = std::pow (d, -1.35f); t += w[i]; } for (int i = 0; i < 5; ++i) w[i] /= t; }
    float snap (float f) const {
        static const int sc[3][7] = { { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 4, 5, 7, 9, 11 }, { 0, 3, 5, 7, 10, 10, 10 } }; const auto& g = glob.get(); const float m = 69 + 12 * std::log2 (f / 440); float b = m, bd = 99;
        for (int n = (int) std::floor (m) - 4; n <= (int) std::floor (m) + 5; ++n) { const int r = ((n - g.key) % 12 + 12) % 12; for (int s : sc[std::min (2, std::max (0, g.scale))]) if (s == r && std::abs (n - m) < bd) { bd = std::abs (n - m); b = (float) n; } } return 440 * std::exp2 ((b - 69) / 12);
    }
    void padPos (const PadState& p, int i, double n, float& x, float& y) const {
        x = i < kPads ? param[i * kPP + X].load (std::memory_order_relaxed) : .5f; y = i < kPads ? param[i * kPP + Y].load (std::memory_order_relaxed) : .5f; if (! p.pathOn || p.np < 2) return;
        static const double by[4] = { 0, 4, 8, 16 }; const double b = by[std::min (3, std::max (0, p.by))], u = b > 0 ? beats / b : std::max (0., n - 1) / 8, f = (u - std::floor (u)) * (p.np - 1); const int k = std::min (p.np - 2, (int) f); const float t = (float) (f - k); x = mixf (p.pts[k][0], p.pts[k + 1][0], t); y = mixf (p.pts[k][1], p.pts[k + 1][1], t);
    }
    // The sound at this moment: position, mixing, tweaks, modulation, tuning
    bool resolve (Voice& v) {
        const int i = v.pi; const PadState& p = pad[i].get(); float x, y; if (p.pathOn && p.np > 1) { x = v.hx; y = v.hy; } else padPos (p, i, v.cn, x, y); bool live = false; float add[7] {}, af[3] {}, dx = 0, dy = 0; const Ctx h { v.cn, v.cgap, v.vel, v.t, i };
        for (int k = 0; k < p.nm; ++k) { const float a = srcVal (p.mods[k].s, h, live) * p.mods[k].a; const int d = p.mods[k].d; if (d == 7) dx += a * .5f; else if (d == 8) dy -= a * .5f; else if (d >= 0 && d < 7) add[d] += a; else if (d >= 9 && d < 12) af[d - 9] += a; }
        if (i < kPads) { const auto fx = [&] (int k) { return param[FX0 + i * kFx + k].load (std::memory_order_relaxed) + af[k]; }; v.flt = std::max (-1.f, std::min (1.f, fx (F_FILTER))); v.res = clamp01 (fx (F_RESO)); echoAmt[i] = clamp01 (fx (F_ECHO)); } else { v.flt = p.aFlt; v.res = p.aRes; }
        x = clamp01 (x + v.jx + dx); y = clamp01 (y + v.jy + dy); weights (x, y, v.w); Sound& s = v.cur;
        for (int k = 0; k < kKeys; ++k) { float t = 0; for (int a = 0; a < kAnch; ++a) t += v.w[a] * p.a[a].k[k]; s.k[k] = t; } for (int k = 0; k < kBands * 2; ++k) { float t = 0; for (int a = 0; a < kAnch; ++a) t += v.w[a] * p.a[a].b[k]; s.b[k] = t; }
        const float at0 = s.k[AT]; static const int pk[7] = { CLICK, SMACK, AIR, BODY, TAIL, BOOM, P }, tk[9] = { BP, BL, AT, AL, CT, BD, MAT, MB, W };
        for (int k = 0; k < 7; ++k) { const float t = i < kPads ? param[i * kPP + T_CLICK + k].load (std::memory_order_relaxed) : 0; s.k[pk[k]] = clamp01 (s.k[pk[k]] + t); } for (int k = 0; k < 9; ++k) s.k[tk[k]] = clamp01 (s.k[tk[k]] + p.tw[k]);
        for (int k = 0; k < 7; ++k) if (add[k] != 0) s.k[pk[k]] = clamp01 (s.k[pk[k]] + add[k] * (k == 6 ? .5f : 1.f));
        if (glob.get().key >= 0 && i < kPads) { s.k[P] = clamp01 (iF0 (snap (F0 (s.k[P])))); s.k[BP] = clamp01 (iFB (snap (FB (s.k[BP])))); }
        const float sh = (s.k[AT] - at0) * 4.6f; if (std::abs (sh) > .01f) shiftBands (s.b, sh); float e = 1e-9f; for (int k = 0; k < kBands; ++k) e += s.b[k] * s.b[k]; e = 1 / std::sqrt (e); for (int k = 0; k < kBands; ++k) s.b[k] *= e;
        lastX = x; lastY = y; return live;
    }
    float lastX = .5f, lastY = .5f;
    static void shiftBands (float* b, float oct) { static const float lf[kBands] = { 0, 1, 2, 3, 4, 4.807f, 5.459f, 5.954f }; float o[kBands * 2]; for (int k = 0; k < kBands; ++k) { const float f = lf[k] - oct; int j = 0; while (j < kBands - 2 && lf[j + 1] < f) ++j; const float t = clamp01 ((f - lf[j]) / (lf[j + 1] - lf[j])); const float edge = f < 0 ? std::exp2 (f * 2) : f > lf[kBands - 1] ? std::exp2 ((lf[kBands - 1] - f) * .5f) : 1; o[k] = mixf (b[j], b[j + 1], t) * edge; o[k + kBands] = mixf (b[j + kBands], b[j + 1 + kBands], t); } std::memcpy (b, o, sizeof o); }

    static float genQ (float mat, float u, float& dec) { // quantile function of an ideal skin, bar or plate
        static const float R[3][12] = { { 1, 1.594f, 2.136f, 2.296f, 2.653f, 2.918f, 3.156f, 3.501f, 3.6f, 3.652f, 4.06f, 4.154f }, { 1, 2.756f, 3.9f, 5.404f, 6.6f, 8.933f, 10.1f, 11.7f, 13.3f, 14.6f, 16, 17.5f }, { 1, 1.34f, 1.83f, 2.41f, 2.92f, 3.47f, 4.15f, 4.86f, 5.6f, 6.5f, 7.6f, 8.9f } };
        const int a = mat < .5f ? 0 : 1; const float t = mat < .5f ? mat * 2 : mat * 2 - 1; float tot = 0, am[12]; for (int i = 0; i < 12; ++i) tot += am[i] = std::pow ((float) (i + 1), -(1.5f - mat * 1.1f)); float c = 0; int i = 0; for (; i < 11; ++i) { c += am[i] / tot; if (c >= u) break; }
        dec = -std::log2 (1 + i * (.6f - .5f * mat)); return mixf (std::log2 (R[a][i]), std::log2 (R[a + 1][i]), t);
    }
    static float airGain (const float* s) { const float a2 = s[AT] * s[AT]; return std::pow (s[AIR], 1.3f) * .62f * (.47f + 1.1f * a2 * a2); }
    static float avgE (float tau) { const float T = .04f; return tau * .5f / T * (1 - std::exp (-2 * T / tau)); }

    void trigger (Voice& v, int i, float vel, float semis, int rtI) {
        const PadState& p = pad[i].get(); const auto& g = glob.get(); vel = clamp01 (vel); Rt& r = rt[i]; r.n += 1; const double gap = now - r.last;
        const bool rolling = hostPlaying || seqOn; uint64_t seed = g.rep && rolling ? (uint64_t) (std::llround (beats * 96) * 1315423911ll) ^ ((uint64_t) (i + 1) << 40) ^ ((uint64_t) (int) (semis + 64) << 48) : (count++ * 6364136223846793005ull) ^ (uint64_t) (now * 1e4); v.rng.seed (seed); v.nz.s = v.rng.next(); v.nb.seed (v.rng);
        if (p.choke) for (int k = 0; k < kPads; ++k) if (k != i && voice[k].on && pad[k].get().choke == p.choke) { voice[k].damp = (float) (1 - std::exp (-kBlk * dt / .008)); roll[k].on = false; if (voice[k].back) voice[k].ogk = (float) std::exp (-dt / .004); }
        const bool was = v.on && v.pi == i && (v.semis == semis || &v < voice + kPads); if (v.og < 1 && was) { for (int k = 0; k < kRes; ++k) { v.re[k] *= v.og; v.im[k] *= v.og; } for (auto& x : v.benv) x *= v.og; for (auto& x : v.eMain) x *= v.og; v.eSm *= v.og; v.eCl *= v.og; } if (! v.on) { v.ll = v.lr2 = v.dcL = v.dcR = 0; std::memset (v.fs, 0, sizeof v.fs); v.fg = 0; } else if (! was) { v.dcL += v.ll; v.dcR += v.lr2; } v.og = v.ogk = 1;
        const bool bk = p.back > 0; if (bk && was) { v.dcL += v.ll; v.dcR += v.lr2; } if (! was || bk || v.back) { std::memset (v.re, 0, sizeof v.re); std::memset (v.im, 0, sizeof v.im); v.bfade[0] = v.bfade[1] = 0; v.benv[0] = v.benv[1] = 0; for (auto& e : v.eMain) e = 0; for (auto& e : v.ePre) e = 0; v.coef = false; }
        v.pi = i; v.semis = semis; v.note = -1; v.damp = 0; v.t = 0; v.vel = vel; v.cn = r.n; v.cgap = (float) std::min (gap, 1e4); v.out = p.out; v.fresh = ! was;
        const float a = v.rng.uni() * 2 * (float) kPi, rad = std::sqrt (v.rng.uni()) * p.sc; v.jx = std::cos (a) * rad; v.jy = std::sin (a) * rad; float bx, by_; padPos (p, i, r.n, bx, by_); if (p.pathOn) { v.hx = bx; v.hy = by_; }
        const float o = p.ch[0]; for (int k = 0; k < kRes; ++k) { v.jit[k] = still ? 1 : std::max (.1f, 1 + v.rng.bi() * .5f * o); v.det[k] = (hash01 (k * 1.7f + 3) * 2 - 1) * o * .0042f; v.gl[k] = hash01 (k * 3.3f + p.a[0].k[P] * 50) * 2 - 1; }
        resolve (v); const Sound& s = v.cur; r.last = now; r.vel = vel; v.back = 0; v.u = 0; update (v, true);
        v.normT = targetNorm (v); if (v.fresh || bk) { v.norm = v.normT; v.bodyG = v.bodyGT; v.boomG = v.boomGT; std::memcpy (v.gb, v.gbT, sizeof v.gb); }
        v.str = std::pow (vel, 1.3f); if (v.on && ! bk) { for (int k = 0; k < kRes; ++k) { v.re[k] *= .86f; v.im[k] *= .86f; } } v.on = p.audible; v.np = 0; const float XX = foldAmt (v), mb = s.k[MB];
        if (bk) { // aim every part at the strike that is still to come
            const double own = std::min (1.6, std::max (.12, std::max (s.k[BOOM] > .03f ? TB (s.k[BL]) * 3. : 0., std::max (s.k[BODY] > .03f ? TT (s.k[TAIL]) * 3. : 0., s.k[AIR] > .03f ? TA (s.k[AL]) * 3. : 0.)))); double T = p.backLen > 0 ? kBackBeats[p.backLen] * 60 / bpm : own; if (i < kPads && roll[i].on) T = std::min (T, roll[i].gap * .97); v.back = p.back; v.u = std::max (.012, std::min (4., T)); v.coef = false; strike (v, v.str, 1); update (v, true); std::memcpy (v.gb, v.gbT, sizeof v.gb);
            if (i == g.dpad && i < kPads && p.back == 1) duckAt = std::max (duckAt, .35f + .65f * vel); report (v, rtI, vel, p, bx, by_); if (! p.audible) v.on = false; return;
        }
        if (mb > .05f) { const float j = o * .0022f; for (int k = 0; k < 3; ++k) pend (v, (float) (k * .0115f + (k && ! still ? v.rng.bi() * j : 0)), mb, 1); pend (v, .0345f + (still ? 0 : v.rng.bi() * j), mb, 2); }
        strike (v, v.str, 1 - (mb > .05f ? mb : 0)); if (XX > .3f) for (int k = 0; k < 3; ++k) pend (v, .05f + v.rng.uni() * .16f, (XX - .25f) * .8f * (v.rng.uni() * .7f + .3f), 3);
        if (i == g.dpad && i < kPads) { duckAt = std::max (duckAt, .35f + .65f * vel); }
        if (i < kPads || true) report (v, rtI, vel, p, bx, by_);
        if (! p.audible) v.on = false;
    }
    void pend (Voice& v, float sec, float amp, int kind) { if (v.np < 12) v.pend[v.np++] = { std::max (0, (int) (sec * sr)), amp, kind }; }
    float foldAmt (const Voice& v) const { return clamp01 (pad[v.pi].get().ch[2] * .8f + v.cur.k[W] * .7f); }
    void report (Voice& v, int i, float vel, const PadState& p, float bx, float by_) {
        const int w = hw.load(), nx = (w + 1) % kHq; if (nx == hr.load (std::memory_order_acquire)) return; HitInfo& h = hq[w]; h.pad = v.pi == kPads ? -1 : i; h.vel = vel; h.x = lastX; h.y = lastY; h.n = v.cn; h.semis = v.pi < kPads && &v >= voice + kKeyVoice ? v.semis + 1000 : 0; h.flt = v.flt; h.res = v.res; h.fromX = p.pathOn ? bx : -1; h.fromY = by_; h.s = v.cur; for (int k = 0; k < kModes * 3; ++k) { float t = 0; for (int a = 0; a < kAnch; ++a) t += v.w[a] * p.a[a].m[k]; h.s.m[k] = t; }
        const auto& s = v.cur.k; h.dur = std::min (2.6f, std::max (.12f, std::max (s[BOOM] > .03f ? TB (s[BL]) * 4.5f : 0, std::max (s[BODY] > .03f ? TT (s[TAIL]) * 5 : 0, s[AIR] > .03f ? TA (s[AL]) * 5 : 0)))); hw.store (nx, std::memory_order_release);
    }

    // Energy enters the voice here. The body keeps whatever it was still doing, so rolls build up on their own.
    void strike (Voice& v, float str, float air, bool low = true) {
        const PadState& p = pad[v.pi].get(); const auto& s = v.cur.k; const float e = p.ch[1]; float at = 0; for (int a = 0; a < kAnch; ++a) at += v.w[a] * p.atot[a];
        // Hertzian contact: a harder hit is a shorter contact, which reaches higher modes
        const float hard = clamp01 (std::pow (std::max (.02f, str), 1 / 1.3f)), Tc = .0009f * std::exp2 ((.6f - s[CT]) * 1.3f) * std::pow (hard / .8f, -.9f), Tr = .0009f * std::exp2 ((.6f - s[CT]) * 1.3f); float E = 0;
        for (int k = 0; k < v.nr; ++k) { const float f = v.sg[k], lo = (1 + (f * Tr) * (f * Tr) * 2.5f) / (1 + (f * Tc) * (f * Tc) * 2.5f), up = sstep (.05f, .45f, v.lqv[k]), a = at * p.mass[k] * mixf (1.15f, 1 - .82f * e, up) * v.jit[k] * std::sqrt (lo); if (v.back) v.ra[k] = a * str; else v.re[k] += a * str; E += a * a; }
        const float dm = dense (v); if (dm > .01f) for (int k = kD0; k < kD0 + kDense; ++k) { const float f = v.sg[k], lo = (1 + (f * Tr) * (f * Tr) * 2) / (1 + (f * Tc) * (f * Tc) * 2), a = dm * .34f * v.jit[k] * std::sqrt (lo) * std::pow (std::max (1.f, f / 900.f), -.25f), ph = hash01 (k * 7.1f) * 6.2831853f; if (v.back) v.ra[k] = a * str * .3f; else v.re[k] += a * str * .55f * std::cos (ph) * .8f; }
        v.e0 = std::max (1e-6f, E); if (v.back) { const float hs = hard / .85f, nb = std::pow (std::max (.02f, str), .92f); v.rstr = str; v.bs ^= 1; v.bph[v.bs] = 0; v.bfade[v.bs] = 1; v.bfade[v.bs ^ 1] = 0; for (int k = 0; k < kBands; ++k) v.rn[k] = nb * std::pow (hs, .16f * (k - 2)); v.rsm = str * std::pow (hs, .3f); v.rcl = str * std::pow (hs, .6f); v.chPh = 0; v.chF = 0; return; }
        if (low) { const int b = v.bs ^= 1; v.bph[b] = 0; v.benv[b] = str; v.bt[b] = 0; v.bfade[b] = 1; v.bfade[b ^ 1] = std::min (v.bfade[b ^ 1], .999f); }
        const float na = std::pow (std::max (.02f, str), .92f); for (int k = 0; k < kBands; ++k) { const float tilt = std::pow (hard / .85f, .16f * (k - 2)); v.eMain[k] = std::max (v.eMain[k] * .5f, na * air * tilt); }
        v.eSm = std::max (v.eSm, str * std::pow (hard / .85f, .3f)); v.eCl = str * std::pow (hard / .85f, .6f); v.chPh = 0; v.chF = 1;
    }
    float dense (const Voice& v) const { return sstep (.55f, .95f, v.cur.k[MAT]) * clamp01 (v.cur.k[AIR] * 1.3f + .04f) * std::pow (v.cur.k[BODY], .5f); }

    // Slow-moving values: resonator tuning, gains, filters. Runs every 32 samples.
    void update (Voice& v, bool force) {
        const PadState& p = pad[v.pi].get(); const auto& s = v.cur.k; const float o = p.ch[0], e = p.ch[1], XX = foldAmt (v); const float t = (float) (v.back ? v.u : v.t);
        float E = 0; for (int k = 0; k < v.nr; ++k) E += v.re[k] * v.re[k] + v.im[k] * v.im[k]; const float en = std::min (2.2f, E / v.e0), key = std::exp2 ((v.semis + bendOf (v)) / 12);
        const float bend = 1 + .055f * o * (1 - .8f * s[MAT]) * en + s[BD] * e * .3f * std::exp (-t / .03f) + .02f * (1 - s[MAT]) * en, f0 = F0 (s[P]) * key * bend, tail = TT (s[TAIL]) * (v.semis > 0 ? std::exp2 (-v.semis / 40) : 1), glide = XX * .45f * (1 - std::exp (-t / .16f));
        const float sig[8] = { f0, tail, glide * 40 + XX, v.w[0] + v.w[1] * 3, v.w[2] + v.w[3] * 3, s[MAT], (float) p.ns, p.mass[0] }; bool ch = force || ! v.coef; for (int k = 0; k < 8; ++k) if (std::abs (sig[k] - v.lastSig[k]) > 5e-4f * (std::abs (sig[k]) + .01f)) ch = true;
        if (ch) {
            std::memcpy (v.lastSig, sig, sizeof sig); v.coef = true; const int n = p.ns; if (n < v.nr) for (int k = n; k < v.nr; ++k) v.re[k] = v.im[k] = 0; v.nr = n; const float w1 = (float) (2 * kPi * dt), nyq = (float) (sr * .46), r1 = (float) (-dt * 1.442695), st = 1 + XX * .3f; const float dMat = std::min (1.f, std::abs (p.tw[6]) * 1.7f);
            float lq[kSeg], ld[kSeg]; for (int k = 0; k < n; ++k) lq[k] = v.w[0] * p.q[0][k] + v.w[1] * p.q[1][k] + v.w[2] * p.q[2][k] + v.w[3] * p.q[3][k] + v.w[4] * p.q[4][k]; for (int k = 0; k < n; ++k) ld[k] = v.w[0] * p.dl[0][k] + v.w[1] * p.dl[1][k] + v.w[2] * p.dl[2][k] + v.w[3] * p.dl[3][k] + v.w[4] * p.dl[4][k];
            if (dMat > .01f) for (int k = 0; k < n; ++k) { float d; const float g = genQ (s[MAT], p.mid[k], d); lq[k] = mixf (lq[k], g, dMat); ld[k] = mixf (ld[k], d, dMat); } std::memcpy (v.lqv, lq, sizeof lq);
            for (int k = 0; k < n; ++k) { const float f = f0 * fexp2 (lq[k] * st + v.det[k] * 1.4427f) * (1 + glide * v.gl[k]); v.sg[k] = f; }
            for (int k = 0; k < n; ++k) { const float f = std::min (v.sg[k], nyq); v.lr[k] = r1 / (tail * fexp2 (ld[k])); const float r = fexp2 (v.back ? -v.lr[k] : v.lr[k]); float sn, cs; fsincos (f * w1, sn, cs); const float g = r / std::sqrt (sn * sn + cs * cs); v.c[k] = g * cs; v.s[k] = g * sn; }
            for (int k = 0; k < n; ++k) if (v.sg[k] >= nyq) { v.c[k] = v.s[k] = 0; v.re[k] = v.im[k] = 0; }
            const bool dn = dense (v) > .01f; v.nd = dn ? kDense : 0; if (dn) { const float lo = std::max (300.f, f0 * 2.1f), hi = std::min (17000.f, nyq); for (int j = 0; j < kDense; ++j) { const int k = kD0 + j; const float f = lo + (hi - lo) * (j + hash01 (j * 2.3f + 1)) / kDense; v.lr[k] = r1 / (tail * 1.1f * std::pow (f / lo, -.42f)); const float r = fexp2 (v.back ? -v.lr[k] : v.lr[k]); v.sg[k] = f; float sn, cs; fsincos (f * w1, sn, cs); const float g = r / std::sqrt (sn * sn + cs * cs); v.c[k] = g * cs; v.s[k] = g * sn; } }
        }
        // metal: low modes hand energy to the plate cluster at random phase, which is what makes gongs and crashes bloom
        if (v.back) { // set every part to where it is, u seconds before its strike
            const float n = (float) (v.u / dt), al = TA (s[AL]); const auto grow = [&] (int a, int b) { for (int k = a; k < b; ++k) { const float m = v.ra[k] * fexp2 (std::max (-60.f, v.lr[k] * n)), q = v.re[k] * v.re[k] + v.im[k] * v.im[k]; if (m < 1e-7f || (v.c[k] == 0 && v.s[k] == 0)) v.re[k] = v.im[k] = 0; else if (q < 1e-16f) { v.re[k] = m; v.im[k] = 0; } else { const float g = m / std::sqrt (q); v.re[k] *= g; v.im[k] *= g; } } }; grow (0, v.nr); if (v.nd) grow (kD0, kD0 + kDense);
            v.benv[v.bs] = v.rstr * std::exp (-v.u / TB (s[BL])); v.bt[v.bs] = v.u; for (int k = 0; k < kBands; ++k) { v.eMain[k] = v.rn[k] * std::exp (-(float) v.u / (al * std::max (.05f, v.cur.b[k + kBands]))); v.ePre[k] = 0; } v.eSm = v.rsm * (float) std::exp (-v.u / .026); v.eCl = v.rcl * (float) std::exp (-v.u / (.0014 + .003 * (1 - s[CT])));
        }
        if (v.nd && en > .002f && ! v.back) { const float k1 = dense (v) * std::min (1.4f, std::sqrt (en) * v.str) * .016f * (.3f + .7f * std::min (1.f, t / .02f)); for (int k = kD0; k < kD0 + kDense; ++k) { v.re[k] += v.rng.bi() * k1; v.im[k] += v.rng.bi() * k1; } }
        v.bodyGT = std::pow (s[BODY], 1.4f) * .5f; v.boomGT = std::pow (s[BOOM], 1.2f) * .95f; const float ag = airGain (s), am = XX > .35f && t > .02f ? 1 + XX * .6f * std::sin (t * 6.2831853f * (9 + 40 * s[AT])) : 1; const float al = TA (s[AL]);
        for (int k = 0; k < kBands; ++k) { v.gbT[k] = ag * am * s_b (v, k) * (v.eMain[k] + v.ePre[k]); if (! v.back) v.eMain[k] *= std::exp ((float) (-kBlk * dt) / (al * std::max (.05f, v.cur.b[k + kBands]))); v.ePre[k] *= std::exp ((float) (-kBlk * dt) / .0032f); }
        v.drv = 1 + s[SMACK] * 1.8f + XX * 1.2f; v.foldA = XX * .5f; v.amod = o * .45f * sstep (.15f, .5f, s[BODY]) * sstep (.2f, .6f, s[AIR]);
        const float lvl = v.pi < kPads ? param[v.pi * kPP + LVL].load (std::memory_order_relaxed) : .8f, pn = v.pi < kPads ? param[v.pi * kPP + PAN].load (std::memory_order_relaxed) : .5f, g = std::pow (lvl, 1.5f); v.gL = g * std::cos (pn * 1.5707963f) * 1.4142f; v.gR = g * std::sin (pn * 1.5707963f) * 1.4142f;
    }
    float bendOf (const Voice& v) const { return glob.get().keys >= 0 && &v < voice + kPads ? 0 : bendS; } // in Keys mode only the notes bend
    float s_b (const Voice& v, int k) const { return v.cur.b[k] * bnorm[k]; }
    // Loudness is predicted from the envelopes, so turning a knob changes tone and not volume
    float targetNorm (const Voice& v) const {
        const PadState& p = pad[v.pi].get(); const auto& s = v.cur.k; const float e = p.ch[1], bg = std::pow (s[BODY], 1.4f) * .5f, tail = TT (s[TAIL]); float at = 0; for (int a = 0; a < kAnch; ++a) at += v.w[a] * p.atot[a]; float E = 0;
        for (int k = 0; k < v.nr; ++k) { float ld = 0; for (int a = 0; a < kAnch; ++a) ld += v.w[a] * p.dl[a][k]; const float a = at * p.mass[k] * mixf (1.15f, 1 - .82f * e, sstep (.05f, .45f, v.lqv[k])) * bg; E += a * a * avgE (tail * std::exp2 (ld)); } // segments of one partial add in phase
        E *= .5f * coherence (p, v); const float dm = dense (v); E += dm * dm * .02f * bg * bg * avgE (tail * .7f) * kDense * .5f;
        const float bm = std::pow (s[BOOM], 1.2f) * .95f; E += bm * bm * .5f * avgE (TB (s[BL])); const float ag = airGain (s); for (int k = 0; k < kBands; ++k) { const float l = ag * v.cur.b[k]; E += l * l * avgE (TA (s[AL]) * std::max (.05f, v.cur.b[k + kBands])); }
        const float sm = std::pow (s[SMACK], 1.2f) * .22f; E += sm * sm * avgE (.026f); const float cl = std::pow (s[CLICK], 1.2f) * .3f; E += cl * cl * avgE (.002f);
        const float dr = 1 + s[SMACK] * 1.8f + foldAmt (v) * 1.2f, r = std::sqrt (E) * dr, y = r / std::sqrt (1 + 1.5f * r * r); return std::min (3.2f, .45f * (1 + .6f * s[BOOM]) / (y + 1e-4f));
    }
    float coherence (const PadState& p, const Voice& v) const { // how much adjacent segments share a frequency
        float a = 0, b = 1e-9f, run = 0, last = -99; for (int k = 0; k < v.nr; ++k) { const float q = v.lqv[k]; if (q - last < .008f) run += p.mass[k]; else { a += run * run; run = p.mass[k]; } last = q; b += p.mass[k] * p.mass[k]; } a += run * run; return a / b;
    }

    void render (float* const* out, int numOuts, int pos, int n) {
        float bus[2][kBlk] {}; const float duckP = param[G_DUCK].load (std::memory_order_relaxed); float duck[kBlk];
        { const float at = (float) (1 - std::exp (-dt / .0012)), rl = (float) std::exp (-dt / .13), hold = (float) std::exp (-dt / .02); for (int j = 0; j < n; ++j) { duckEnv += duckAt > duckEnv ? (duckAt - duckEnv) * at : 0; duckEnv *= duckAt > .02f ? 1 : rl; duckAt *= hold; duck[j] = 1 - duckP * .92f * std::min (1.f, duckEnv); } }
        const int dp = glob.get().dpad;
        if (phase == 0) { const float k = (float) (1 - std::exp (-kBlk * dt / .012)), kr = (float) (1 - std::exp (-kBlk * dt / .06)), kw = (float) (1 - std::exp (-kBlk * dt / (.004 + 1.2 * glob.get().src[8].v[0] * glob.get().src[8].v[0]))); for (int i = 0; i < kPads; ++i) { pressS[i] += (pressT[i] - pressS[i]) * (pressT[i] > pressS[i] ? k : kr); pressNow[i].store (pressS[i], std::memory_order_relaxed); } wheelS += (wheelT - wheelS) * kw; wheelNow.store (wheelS, std::memory_order_relaxed); bendS += (bendT * glob.get().bendRange - bendS) * (float) (1 - std::exp (-kBlk * dt / .004)); }
        for (int i = 0; i < kPads; ++i) if (! voice[i].on) echoAmt[i] = param[FX0 + i * kFx + F_ECHO].load (std::memory_order_relaxed);
        std::memset (echoIn, 0, sizeof echoIn);
        for (int vi = 0; vi < kVoices; ++vi) { Voice& v = voice[vi]; if (! v.on) { if (vi < kPads) meter[vi].store (meter[vi].load (std::memory_order_relaxed) * .97f, std::memory_order_relaxed); continue; }
            if (phase == 0 && v.t > 0) { resolve (v); update (v, false); } float L[kBlk], R[kBlk]; voiceBlock (v, L, R, n);
            const int o = v.out < numOuts && out[v.out * 2] != nullptr ? v.out : 0; const bool dk = v.pi != dp && duckP > .001f; float pk = 0; if (! dry && v.pi < kPads) { echoOut[v.pi] = o; echoDk[v.pi] = dk; if (echoAmt[v.pi] > .002f) { float* e = echoIn[v.pi]; for (int j = 0; j < n; ++j) e[j] += L[j] + R[j]; if (! echo[v.pi].on) { echo[v.pi].on = true; echo[v.pi].T = 0; } echo[v.pi].env = 1; } } if (dk) for (int j = 0; j < n; ++j) { L[j] *= duck[j]; R[j] *= duck[j]; } for (int j = 0; j < n; ++j) pk = std::max (pk, std::abs (L[j]) + std::abs (R[j]));
            if (o == 0) for (int j = 0; j < n; ++j) { bus[0][j] += L[j]; bus[1][j] += R[j]; } else for (int j = 0; j < n; ++j) { out[o * 2][pos + j] += L[j]; out[o * 2 + 1][pos + j] += R[j]; }
            v.level = std::max (pk, v.level * .98f); if (v.pi < kPads) { auto& m = meter[v.pi]; m.store (std::max (pk * .5f, m.load (std::memory_order_relaxed) * .985f), std::memory_order_relaxed); } if ((v.t > .05 && v.level < 2e-5f && v.np == 0 && ! v.back) || v.og < 1e-4f) { v.on = false; v.og = v.ogk = 1; if (! v.back) v.coef = false; v.back = 0; } }
        if (! dry) for (int i = 0; i < kPads; ++i) if (echo[i].on) { const int o = echoOut[i] < numOuts && out[echoOut[i] * 2] != nullptr ? echoOut[i] : 0; runEcho (i, o ? out[o * 2] + pos : bus[0], o ? out[o * 2 + 1] + pos : bus[1], echoDk[i] ? duck : nullptr, n); }
        if (! dry) master (bus, n); float pl = 0, pr = 0; for (int j = 0; j < n; ++j) { out[0][pos + j] += bus[0][j]; out[1][pos + j] += bus[1][j]; pl = std::max (pl, std::abs (bus[0][j])); pr = std::max (pr, std::abs (bus[1][j])); } peakL.store (std::max (pl, peakL.load() * .985f)); peakR.store (std::max (pr, peakR.load() * .985f));
    }

    void runEcho (int i, float* L, float* R, const float* duck, int n) {
        Echo& e = echo[i]; if (e.d.empty()) { e.on = false; return; } const int cap = (int) e.d.size(); double tt = kEchoBeats[pad[i].get().echoT] * 60 / bpm * sr; while (tt * 2 > cap - 8) tt *= .5; tt = std::max (64., tt); if (e.T == 0) e.T = tt; const float amt = echoAmt[i], g = .16f + .66f * amt, g2 = g * g, a = 1 - (float) std::exp (-2 * kPi * 5200 * dt), h = 1 - (float) std::exp (-2 * kPi * 130 * dt); const double kt = 1 - std::exp (-dt / .06); float pk = 0;
        for (int j = 0; j < n; ++j) { e.T += (tt - e.T) * kt; const float y1 = e.read (e.T), y2 = e.read (e.T * 2); float x = echoIn[i][j] * .5f * amt + g2 * y2; e.lp += (x - e.lp) * a; e.hp += (e.lp - e.hp) * h; x = e.lp - e.hp; e.d[(size_t) e.w] = x / std::sqrt (1 + .15f * x * x); if (++e.w >= cap) e.w = 0; const float d = duck ? duck[j] : 1, q = g * y2; L[j] += (y1 * .95f + q * .22f) * d; R[j] += (q * .95f + y1 * .22f) * d; pk = std::max (pk, std::abs (y1) + std::abs (x)); }
        e.env = std::max (pk, e.env * (float) std::exp (-n * dt / .7)); if (e.env < 1e-5f) e.on = false;
    }
    // four poles, left of centre closes a low-pass, right opens a high-pass
    void filter (Voice& v, float* L, float* R, int n) {
        const float f = v.flt, af = std::abs (f); const int m = af < .012f ? 0 : f < 0 ? 1 : 2; if (! m && ! v.fm) return; const double hz = m == 2 || (! m && v.fm == 2) ? 18 * std::exp2 (af * 8.7) : 20500 * std::exp2 (-af * 8.1); const float gt = (float) std::tan (kPi * std::min (hz, sr * .46) * dt), k1 = 1.8478f, k2 = mixf (.7654f, .11f, std::pow (v.res, .7f)), mk = 1 / (1 + v.res * .5f);
        if (m && v.fm && m != v.fm) std::memset (v.fs, 0, sizeof v.fs); if (! v.fm) { std::memset (v.fs, 0, sizeof v.fs); v.fg = gt; } const int md = m ? m : v.fm; const float gd = (gt - v.fg) / n; float g = v.fg; float* io[2] = { L, R };
        for (int j = 0; j < n; ++j) { g += gd; const float a1 = 1 / (1 + g * (g + k1)), b1 = 1 / (1 + g * (g + k2)); for (int c = 0; c < 2; ++c) { float* z = v.fs[c]; float x = io[c][j]; const auto pole = [&] (float a, float k, float& s1, float& s2) { const float v3 = x - s2, v1 = a * s1 + g * a * v3, v2 = s2 + g * v1; s1 = 2 * v1 - s1; s2 = 2 * v2 - s2; x = md == 1 ? v2 : x - k * v1 - v2; }; pole (a1, k1, z[0], z[1]); pole (b1, k2, z[2], z[3]); io[c][j] = x * mk; } }
        v.fg = gt; v.fm = m;
    }

    void voiceBlock (Voice& v, float* L, float* R, int n) {
        alignas (32) float mid[kBlk] {}, side[kBlk] {}, bod[kBlk] {}; const PadState& p = pad[v.pi].get(); const auto& s = v.cur.k; const float o = p.ch[0], e = p.ch[1];
        for (int k = 0; k < v.np;) { auto& q = v.pend[k]; q.in -= n; if (q.in < 0) { if (q.kind == 1) { for (auto& x : v.ePre) x = std::max (x, q.amp * v.str); v.eCl = std::max (v.eCl, .6f * q.amp * v.str); } else if (q.kind == 2) for (auto& x : v.eMain) x = std::max (x, q.amp * v.str); else { const float amp = q.amp; q = v.pend[--v.np]; strike (v, v.str * amp, .8f, false); continue; } q = v.pend[--v.np]; } else ++k; }
        // resonators, eight at a time
        if (v.bodyG > 1e-5f || v.bodyGT > 1e-5f) { auto bank = [&] (int a, int b, float sd) { for (int g = a; g < b; g += 8) { float en = 0; for (int k = g; k < g + 8; ++k) en += v.re[k] * v.re[k] + v.im[k] * v.im[k]; if (en < 1e-13f) { for (int k = g; k < g + 8; ++k) v.re[k] = v.im[k] = 0; continue; } F4 r0 = F4::load (v.re + g), r1 = F4::load (v.re + g + 4), i0 = F4::load (v.im + g), i1 = F4::load (v.im + g + 4); const F4 c0 = F4::load (v.c + g), c1 = F4::load (v.c + g + 4), s0 = F4::load (v.s + g), s1 = F4::load (v.s + g + 4);
                for (int j = 0; j < n; ++j) { const F4 a0 = r0 * c0 - i0 * s0, a1 = r1 * c1 - i1 * s1; i0 = r0 * s0 + i0 * c0; i1 = r1 * s1 + i1 * c1; r0 = a0; r1 = a1; float x, y; (i0 + i1).pair (x, y); bod[j] += x + y; side[j] += (x - y) * sd; }
                r0.store (v.re + g); r1.store (v.re + g + 4); i0.store (v.im + g); i1.store (v.im + g + 4); } };
            bank (0, (v.nr + 7) & ~7, .16f * o); if (v.nd) bank (kD0, kD0 + kDense, .5f); }
        const float inv = 1.f / kBlk; float bgv = v.bodyG; const float bd = (v.bodyGT - v.bodyG) * inv; for (int j = 0; j < n; ++j) { bgv += bd; bod[j] *= bgv; mid[j] = bod[j]; side[j] *= bgv; } v.bodyG = bgv;
        // boom
        if (v.boomG > 1e-4f || v.boomGT > 1e-4f) { const double base = FB (s[BP]) * std::exp2 ((v.semis + bendOf (v)) / 12.), dp = s[BD] * (2.5 + 6 * e), kd = dt / (.011 + .02 * (1 - s[BD])), dec = std::exp ((v.back ? dt : -dt) / (TB (s[BL]))), h2 = .05 * o + .03; float g = v.boomG; const float gd = (v.boomGT - v.boomG) * inv; const double fr = std::exp (-dt / .004);
            for (int b = 0; b < 2; ++b) { if (v.bfade[b] < 1e-4f || v.benv[b] < 1e-6) continue; double ph = v.bph[b], en = v.benv[b], sw = std::exp (-v.bt[b] * kd / dt); const double swk = std::exp (v.back ? kd : -kd); float g1 = g, fade = v.bfade[b]; for (int j = 0; j < n; ++j) { ph += base * (1 + dp * sw) * dt; sw *= swk; g1 += gd; if (fade < 1) fade *= (float) fr; mid[j] += (sinTurn (ph) + (float) h2 * sinTurn (2 * ph)) * (float) en * g1 * fade; en *= dec; } ph -= std::floor (ph); v.bph[b] = ph; v.benv[b] = en; v.bt[b] += v.back ? -n * dt : n * dt; v.bfade[b] = fade; } v.boomG = g + gd * n; }
        // air: eight bands of noise, or a cluster of squares for machine hats
        { float any = 0; for (int k = 0; k < kBands; ++k) any += std::abs (v.gb[k]) + std::abs (v.gbT[k]); if (any > 1e-6f) { float gd[kBands]; for (int k = 0; k < kBands; ++k) gd[k] = (v.gbT[k] - v.gb[k]) * inv; const float met = clamp01 (e * 1.1f - .1f) * s[MAT], am = v.amod; static const float sf[6] = { 1, 1.342f, 1.236f, 1.652f, 1.968f, 2.53f }; const float fb = (180 + 520 * s[AT]) * (float) dt; F4 z1[2], z2[2], z3[2], z4[2], g4[2], d4[2]; for (int h = 0; h < 2; ++h) { z1[h] = F4::load (v.n1 + h * 4); z2[h] = F4::load (v.n2 + h * 4); z3[h] = F4::load (v.n3 + h * 4); z4[h] = F4::load (v.n4 + h * 4); g4[h] = F4::load (v.gb + h * 4); d4[h] = F4::load (gd + h * 4); }
            for (int j = 0; j < n; ++j) { F4 X[2]; v.nb.next (X[0], X[1]); if (met > .02f) { float q = 0; for (int k = 0; k < 6; ++k) { const float d = sf[k] * fb; float ph = v.sq[k] + d; if (ph >= 1) ph -= 1; v.sq[k] = ph; float y = ph < .5f ? 1.f : -1.f; auto blep = [d] (float t) { if (t < d) { t /= d; return t + t - t * t - 1; } if (t > 1 - d) { t = (t - 1) / d; return t * t + t + t + 1; } return 0.f; }; y += blep (ph); float p2 = ph + .5f; if (p2 >= 1) p2 -= 1; y -= blep (p2); q += y; } const F4 Q (q * .28f * met), G (1 - met); X[0] = X[0] * G + Q; X[1] = X[1] * G + Q; }
                float a = 0; { F4 sum; for (int h = 0; h < 2; ++h) { const F4 a1 = F4::load (bg1 + h * 4), a2 = F4::load (bg2 + h * 4), a3 = F4::load (bg3 + h * 4); g4[h] = g4[h] + d4[h];
                    const F4 v3 = X[h] - z2[h], v1 = a1 * z1[h] + a2 * v3, v2 = z2[h] + a2 * z1[h] + a3 * v3; z1[h] = v1 + v1 - z1[h]; z2[h] = v2 + v2 - z2[h]; const F4 u3 = v1 - z4[h], u1 = a1 * z3[h] + a2 * u3, u2 = z4[h] + a2 * z3[h] + a3 * u3; z3[h] = u1 + u1 - z3[h]; z4[h] = u2 + u2 - z4[h]; sum = sum + u1 * g4[h]; } float e0, o0; sum.pair (e0, o0); a = e0 + o0; } // every band has its own noise, so overlapping bands never cancel
                if (am > .01f) a *= 1 - am + am * std::min (2.4f, std::abs (bod[j]) * 7.f + .25f); mid[j] += a; const float dl = v.ap[v.app], w = a + .62f * dl; v.ap[v.app] = w; v.app = v.app == 112 ? 0 : v.app + 1; side[j] += (dl - .62f * w) * .36f; }
                for (int h = 0; h < 2; ++h) { z1[h].store (v.n1 + h * 4); z2[h].store (v.n2 + h * 4); z3[h].store (v.n3 + h * 4); z4[h].store (v.n4 + h * 4); g4[h].store (v.gb + h * 4); } } }
        // smack and click
        if (v.eSm > 1e-5f || v.eCl > 1e-5f) { const float sg = std::pow (s[SMACK], 1.2f) * .85f, cg = std::pow (s[CLICK], 1.2f) * 1.1f, dir = v.back ? 1 : -1, ds = (float) std::exp (dir * dt / .026), dc = (float) std::exp (dir * dt / (.0014 + .003 * (1 - s[CT]))), k = (float) std::exp (-2 * kPi * (1500 + 5000 * s[CT]) * dt), fs = 2 * (float) std::sin (kPi * std::min (1500. * std::exp2 (s[CT] - .5) * (1 + .7 * std::exp (-(v.back ? v.u : v.t) / .007)), sr * .2) * dt); const double cf = 2 * kPi * 1500 * std::exp2 (s[CT] * 1.7) * dt; const float cfd = (float) std::exp (-dt / .0035);
            for (int j = 0; j < n; ++j) { const float x = v.nz(); v.sm1 += fs * v.sm2; const float h = x - v.sm1 - .8f * v.sm2; v.sm2 += fs * h; v.chp = k * (v.chp + x - v.cx); v.cx = x; v.chF *= cfd; v.chPh += cf * (.55 + .9 * v.chF); mid[j] += v.sm2 * sg * v.eSm + (v.chp * .85f + (float) std::sin (v.chPh) * .3f) * cg * v.eCl; v.eSm *= ds; v.eCl *= dc; } }
        // drive and fold at twice the rate, antialiased, then level
        const float nd = (v.normT - v.norm) * (1.f / 64); const bool fd = v.foldA > .02f; const double dr = v.drv, fa = v.foldA; float nm = v.norm; if (v.damp > 0) { const float k = std::pow (1 - v.damp, (float) n / kBlk); for (auto& x : v.re) x *= k; for (auto& x : v.im) x *= k; for (auto& x : v.benv) x *= k; for (auto& x : v.eMain) x *= k; v.eSm *= k; v.np = 0; }
        for (int j = 0; j < n; ++j) { double a, b; v.up.up (mid[j], a, b); a = v.clip (a * dr); b = v.clip (b * dr); if (fd) { a += (v.fold (a) - a) * fa; b += (v.fold (b) - b) * fa; } const float m = (float) v.dn.down (a, b); if (std::abs (v.normT - nm) > std::abs (nd)) nm += nd; const float y = m * nm, sd = side[j] * nm; L[j] = (y + sd) * v.gL; R[j] = (y - sd) * v.gR; } v.norm = nm; v.t += n * dt; if (v.back) v.u -= n * dt;
        filter (v, L, R, n); if (v.ogk < 1 || v.og < 1) for (int j = 0; j < n; ++j) { L[j] *= v.og; R[j] *= v.og; v.og *= v.ogk; }
        if (std::abs (v.dcL) + std::abs (v.dcR) > 1e-5f) { const float k = (float) std::exp (-dt / .0015); for (int j = 0; j < n; ++j) { L[j] += v.dcL; R[j] += v.dcR; v.dcL *= k; v.dcR *= k; } } v.ll = L[n - 1]; v.lr2 = R[n - 1];
    }

    void master (float bus[2][kBlk], int n) {
        const float room = param[G_ROOM].load (std::memory_order_relaxed), fin = param[G_FIN].load (std::memory_order_relaxed), dust = param[G_DUST].load (std::memory_order_relaxed);
        if (symDirty) { symDirty = false; for (int i = 0; i < 16; ++i) { const auto& a = pad[i].get().a[0]; for (int k = 0; k < 2; ++k) { const double f = F0 (a.k[P]) * std::exp2 (a.m[k * 3]), t = std::min (.42, TT (a.k[TAIL]) + .06), r = std::exp (-dt / t), w = 2 * kPi * std::min (f, sr * .45) * dt; sC[i * 2 + k] = (float) (r * std::cos (w)); sS[i * 2 + k] = (float) (r * std::sin (w)); sA[i * 2 + k] = a.k[BODY] > .4f ? (float) ((1 - r) * (k ? .5 : 1) * 1.6) : 0; } } }
        const float rs = 1.f / kBlk, rd = (room - roomG) * rs, fdlt = (fin - finG) * rs, ddl = (dust - dustG) * rs;
        for (int j = 0; j < n; ++j) {
            roomG += rd; finG += fdlt; dustG += ddl; float l = bus[0][j], r = bus[1][j]; const float in = (l + r) * .5f;
            if (roomG > .002f) { float x = 0, y = 0; for (int k = 0; k < 32; ++k) { const float a = sRe[k] * sC[k] - sIm[k] * sS[k] + in * sA[k], b = sRe[k] * sS[k] + sIm[k] * sC[k]; sRe[k] = a; sIm[k] = b; } for (int k = 0; k < 32; k += 2) { x += sRe[k]; y += sRe[k + 1]; } const float g = roomG * roomG * .5f + roomG * .3f; float d[8], sum = 0; for (int k = 0; k < 8; ++k) { d[k] = fdn[k][fdnPos[k]]; sum += d[k]; } sum *= .25f;
                for (int k = 0; k < 8; ++k) { float q = (d[k] - sum); fdnLp[k] += (q - fdnLp[k]) * .42f; q = fdnLp[k] * fdnG[k] + in * (k & 1 ? -.35f : .35f) + 1e-18f; fdn[k][fdnPos[k]] = q; if (++fdnPos[k] >= fdnLen[k]) fdnPos[k] = 0; } l += g * (x * .7f + y * .4f + (d[0] + d[2] - d[4] + d[6]) * .36f); r += g * (x * .7f - y * .4f + (d[1] - d[3] + d[5] + d[7]) * .36f); }
            if (dustG > .002f) { const float env = std::abs (l) + std::abs (r); hiss += (env - hiss) * (env > hiss ? .02f : .0002f); const float rate = (float) (std::exp2 (mixf (15.6f, 13.35f, std::pow (dustG, .6f))) * dt), lp = 1 - (float) std::exp (-2 * kPi * mixf (19000, 6200, dustG) * dt), q = std::exp2 (mixf (15, 7.2f, dustG)); float io[2] = { l, r }; dPhase += rate; const bool tk = dPhase >= 1; if (tk) dPhase -= std::floor (dPhase); for (int c = 0; c < 2; ++c) { dLp[c] += (io[c] * (1 + dustG * .5f) + mnz() * hiss * dustG * .022f - dLp[c]) * lp; if (tk || rate >= 1) dHold[c] = std::round (dLp[c] / std::sqrt (1 + dLp[c] * dLp[c] * dustG * .5f) * q) / q; io[c] = mixf (io[c], dHold[c], std::min (1.f, dustG * 4)); } l = io[0]; r = io[1]; }
            // glue: stereo-linked, release slows down as it works harder
            const float pre = .62f + finG * .7f; l *= pre; r *= pre; const float lv = std::max (std::abs (l), std::abs (r)); const float ka = (float) (1 - std::exp (-dt / .005)), kr = (float) (1 - std::exp (-dt / (.07 + .16 * compEnv))); compEnv += (lv - compEnv) * (lv > compEnv ? ka : kr); const float th = mixf (.7f, .2f, finG), ratio = mixf (1.4f, 4.2f, finG); float g = 1; if (compEnv > th) g = std::pow (compEnv / th, 1 / ratio - 1); g *= mixf (1.f, 1.7f, finG); l *= g; r *= g;
            double io[2] = { l, r }; const double dv = .75 + finG * .9; for (int c = 0; c < 2; ++c) { double a, b, y[4]; mUp[c].up (io[c] * dv, a, b); mUp2[c].up (a, y[0], y[1]); mUp2[c].up (b, y[2], y[3]); for (auto& q : y) q = mClip[c] (q); a = mDn2[c].down (y[0], y[1]); b = mDn2[c].down (y[2], y[3]); io[c] = mDn[c].down (a, b) / std::pow (dv, .72) * .87; }
            bus[0][j] = (float) std::max (-1., std::min (1., io[0])); bus[1][j] = (float) std::max (-1., std::min (1., io[1]));
        }
    }
};
} // namespace cip
