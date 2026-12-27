// ciperki sound engine. Plain C++17, no dependencies, no allocation while running.
// The same file is compiled into the plugin and, as WebAssembly, into the browser preview.
//
//   body     nonlinear modal synthesis: complex rotating resonators, Berger-style tension modulation for skins, saturation
//            when hit hard (the idea is ChowKick's), a nonlinear plate for metal. Or FM, or a loop of delays: see Bodies.h
//   morph    1D optimal transport between the resonances of five sounds, so partials slide and never crossfade
//   texture  noise that lives: see Textures.h. The oldest kind is eight noise bands, each with its own level and decay
//   drive    first-order antiderivative antialiasing on top of oversampling
//   effects  see Fx.h
//   space    sympathetic resonators tuned to the kit, an eight-line feedback delay network and a spring tank, with a send per drum
//   back     a backwards hit is computed, not played back: whatever can be written down grows toward its strike instead of
//            fading from it, and whatever cannot is fed by a swell that does
//   motion   up to sixteen modulators that can move every bar, each other, and the kit: see Motion.h
//   cloth    Simplify and Complicate, which change all of the above before it sounds: see Cloth.h
//   filter   four-pole zero-delay state variable filter per drum; echo: one tape-like ping-pong line per drum
#pragma once
#include "Core.h"
#include "Textures.h"
#include "Bodies.h"
#include "Fx.h"
#include "Cloth.h"
#include "Pattern.h"
#include "Motion.h"

namespace cip {
constexpr int kPads = 16, kModes = 12, kBands = 8, kAnch = 5, kVoices = 25, kAudition = 16, kKeyVoice = 17;
constexpr int kSeg = 60, kD0 = 64, kDense = 48, kRes = 112, kOuts = 17;   // resonators per voice: 60 morphing + 48 plate modes
enum Key { P, BOOM, BP, BL, BD, BODY, MAT, TAIL, CLICK, CT, SMACK, AIR, AT, AL, MB, W, kKeys };
// what the parts are made of. TX TX2 kinds of texture and TMIX how much of the second, TC its character; BK BK2 BMIX the same for the body,
// BC its grit; HB how much a hard hit bends it; SH shimmer; MV how particles move; SL how long the smack lasts (0: as in version 2)
enum Extra { TX, TC, TX2, TMIX, BK, BC, BK2, BMIX, HB, SH, MV, SL, kExtra };
enum BodyKind { BK_DRUM, BK_IMPOSSIBLE, BK_FM, BK_LOOP, BK_SIGNAL, BK_GATE, kBodies };
constexpr int kSnd2 = kKeys + kModes * 3 + kBands * 2, kSnd = kSnd2 + kExtra;           // 80 numbers describe one sound, 68 in version 2
enum PadParam { X, Y, T_CLICK, T_SMACK, T_AIR, T_BODY, T_TAIL, T_BOOM, T_PITCH, LVL, PAN, kPP };
enum FxParam { F_FILTER, F_RESO, F_ECHO, kFx };
enum FyParam { Y_WIDTH, Y_ATTACK, Y_SUSTAIN, Y_RING, Y_DRIVE, Y_CRUSH, Y_SQUASH, Y_OPEN, Y_SPACE, kFy };
enum { G_ROOM = kPads * kPP, G_FIN, G_DUST, G_DUCK, FX0, G_SPRING = FX0 + kPads * kFx, FY0, RM0 = FY0 + kPads * kFy, SP0 = RM0 + kPads, SM0 = SP0 + kPads, SK0 = SM0 + kPads, MC0 = SK0 + kPads, kParams = MC0 + kOwn }; // RM0 and SP0: how much Space and Spring each drum has. Y_SPACE and G_SPRING belong to the shared room of projects from before version 5. SM0: Simplify, below zero, or Complicate, above. SK0: Skip. MC0: the kit's four own bars
constexpr int kPadRest6 = 1 + kTw + 3 + 3 + 96 + 1 + 36 + 3 + 11 + kFy + 6 + kDeep0 + 2 + kCloth, kPadFlat6 = kAnch * kSnd + kPadRest6, kPadNew7 = (kRoutes - 12) * 3 + kDeep - kDeep0 + 2, kPadFlat = kPadFlat6 + kPadNew7, kGlobFlat = 8 + kSlots * kSlotFlat + 1 + kLinks * 4, kSnip = 96000;
// layouts of earlier versions: see upgradePad
constexpr int kPadFlat1 = 492, kGlobFlat1 = 8 + 7 * 24, kGlobFlat2 = 8 + 9 * 24, kParams1 = 180, kPadFlat2 = 508, kParams2 = 228, kPadFlat3 = 579, kPadFlat4 = 580, kParams4 = 373, kPadFlat5 = 620, kParams5 = 405, kParams6 = 421;
constexpr double kRollBeats[9] = { 1, .5, 1 / 3., .25, 1 / 6., .125, 1 / 12., 1 / 16., 1 / 32. }, kBackBeats[6] = { 0, .25, .5, 1, 2, 4 }, kEchoBeats[8] = { .125, 1 / 6., .25, 1 / 3., .5, .75, 1, 1.5 };

struct alignas (16) Sound { float k[kKeys]; float m[kModes * 3]; float b[kBands * 2]; float x[kExtra]; };
static_assert (sizeof (Sound) == kSnd * sizeof (float), "Sound must stay a flat block of floats");
static_assert (kPadFlat6 == 625 && kPadFlat == 668 && kParams == 441 && kGlobFlat == 713, "the layout of saved kits changed: add an upgrade");

struct alignas (16) PadState {
    Sound a[kAnch] {}; float sc = 0, tw[kTw] {}, ch[3] { 1, 0, 0 }; bool pathOn = false; int by = 2, np = 0; float pts[48][2] {};
    int nm = 0; struct Mod { int s, d; float a; } mods[kRoutes] {}; int choke = 0, out = 0; bool audible = true;
    // what one note does
    bool gate = false; int rollN = 0, rollRate = 3, back = 0, backLen = 0, echoT = 4; float rollAcc = 0, rollPit = 0, rollLev = 0, aFlt = 0, aRes = 0; // rollN: 0 off, -1 while held, else how many
    // effects: what the automatable amounts do not say. aFx: the amounts, only for hits played outside the kit. gen: 0 for drums made before version 3
    float aFx[kFy] { .5f, 0, 0, 0, 0, 0, 0, 0, .5f }, ringP = 0; int drive = 0, crush = 0, flt = 0, gen = 0; float hum = 0; // hum: how much hits differ because a hand plays them
    float aCl = 0, cl[kCloth] {}; int byHand = 0; // aCl: Simplify, only for hits played outside the kit. cl: what each pair adds to it. byHand: effects that were set on purpose, so Silk leaves them alone
    float dp[kDeep]; PadState() { std::memcpy (dp, kDeepDef, sizeof dp); }
    int skip = 0; float aSk = 0; // skip: which kind. aSk: the amount, only for hits played outside the kit
    float seed = 0, calL[kAnch] { 1, 1, 1, 1, 1 }, calP[kAnch] { 1, 1, 1, 1, 1 }, calKey[kAnch][8] {}; bool loops = false, plates = false; // how loud the loop and the plate come out
    // optimal transport plan between the five sounds' resonances, built once per change
    int ns = 0; float q[kAnch][kSeg] {}, dl[kAnch][kSeg] {}, mass[kSeg] {}, mid[kSeg] {}, atot[kAnch] {};

    static float lim (float v, float lo, float hi) { return v > lo ? (v < hi ? v : hi) : lo; }
    // every number is kept inside its range, so a damaged project can sound odd but never break anything
    void read (const float* f) {
        std::memcpy (a, f, sizeof a); f += kAnch * kSnd; for (auto& q : a) { for (auto& v : q.k) v = lim (v, 0, 1); for (int j = 0; j < kModes; ++j) { q.m[j * 3] = lim (q.m[j * 3], -3, 8); q.m[j * 3 + 1] = lim (q.m[j * 3 + 1], 0, 8); q.m[j * 3 + 2] = lim (q.m[j * 3 + 2], .001f, 16); } for (auto& v : q.b) v = lim (v, 0, 64); for (int j = 0; j < kExtra; ++j) q.x[j] = lim (q.x[j], 0, j == TX || j == TX2 || j == BK || j == BK2 ? 64.f : 1.f); }
        sc = lim (*f++, 0, 1); for (auto& t : tw) t = lim (*f++, -2, 2); for (auto& c : ch) c = lim (*f++, 0, 1);
        pathOn = *f++ > .5f; by = (int) lim (*f++, 0, 3); np = (int) lim (*f++, 0, 48); for (auto& q : pts) for (auto& v : q) v = lim (*f++, 0, 1);
        nm = (int) lim (*f++, 0, kRoutes); const auto route = [&f] (Mod& m) { m.s = (int) lim (f[0], 0, kSlots + kOwn - 1); m.d = (int) lim (f[1], 0, kDests); m.a = lim (f[2], -4, 4); f += 3; }; for (int k = 0; k < 12; ++k) route (mods[k]);
        choke = (int) lim (*f++, 0, 99); out = (int) lim (*f++, 0, kOuts - 1); audible = *f++ > .5f;
        gate = *f++ > .5f; rollN = (int) lim (*f++, -1, 64); rollRate = (int) lim (*f++, 0, 8); rollAcc = lim (*f++, -1, 1); rollPit = lim (*f++, -1, 1); rollLev = lim (*f++, -1, 1); back = (int) lim (*f++, 0, 2); backLen = (int) lim (*f++, 0, 5); echoT = (int) lim (*f++, 0, 7); aFlt = lim (*f++, -1, 1); aRes = lim (*f++, 0, 1); for (auto& v : aFx) v = lim (*f++, -1, 1); ringP = lim (*f++, -4, 4); drive = (int) lim (*f++, 0, kDrive - 1); crush = (int) lim (*f++, 0, 1); flt = (int) lim (*f++, 0, 1); gen = (int) lim (*f++, 0, 99); hum = clamp01 (*f++); for (int k = 0; k < kDeep0; ++k) dp[k] = clamp01 (*f++); aCl = lim (*f++, -1, 1); for (auto& v : cl) v = lim (*f++, -2, 2); byHand = (int) lim (*f++, 0, 255);
        for (int k = 12; k < kRoutes; ++k) route (mods[k]); for (int k = kDeep0; k < kDeep; ++k) dp[k] = clamp01 (*f++); skip = (int) lim (*f++, 0, 2); aSk = clamp01 (*f++);
        for (auto& q : a) { const auto in = [] (float v, int n) { return (float) std::min (n - 1, std::max (0, (int) v)); }; q.x[TX] = in (q.x[TX], kTex); q.x[TX2] = in (q.x[TX2], kTex); q.x[BK] = in (q.x[BK], kBodies); q.x[BK2] = in (q.x[BK2], kBodies); }
        plan(); calib();
    }
    // The loop and the plate are too nonlinear to predict, so each is played silently once, for 40 ms, and measured
    void calib() {
        seed = hash01 (a[0].k[P] * 50 + a[0].k[AT] * 31 + a[0].k[TAIL] * 17); loops = plates = false; for (auto& q : a) { loops |= q.x[BK] == BK_LOOP || (q.x[BK2] == BK_LOOP && q.x[BMIX] > .02f); plates |= q.x[SH] > .01f; } if (tw[6] > 0) plates |= gen > 2; for (int k = 0; k < nm; ++k) if (mods[k].d == DE_TW + 6) plates |= gen > 2;
        if (! loops && ! plates) return; const int N = 1920; const float sr = 48000; std::vector<float> o, sd, buf;
        for (int i = 0; i < kAnch; ++i) { const auto& q = a[i]; const float key[8] = { q.k[P], q.k[MAT], q.x[BC], q.k[W], q.k[CT], q.k[TAIL], q.x[SH] + 2 * loops + 4 * plates, seed }; if (std::memcmp (key, calKey[i], sizeof key) == 0) continue; std::memcpy (calKey[i], key, sizeof key); if (i && std::memcmp (key, calKey[i - 1], sizeof key) == 0) { calL[i] = calL[i - 1]; calP[i] = calP[i - 1]; continue; } if (o.empty()) { o.resize (N); sd.resize (N); } const auto rms = [&] { double e = 0; for (float v : o) e += v * v; return (float) std::sqrt (e / N) + 1e-3f; };
            if (loops) { buf.resize ((size_t) (Loop::K * Loop::kLen)); Loop l; Rng r; r.seed (3); const auto c = loopCtl (q, seed, 1, 0); l.reset (buf.data(), r, c, sr); l.strike (.85f); for (int n = 0; n < N; n += 32) l.run (c, buf.data(), nullptr, o.data() + n, sd.data() + n, 32, sr); calL[i] = rms() / .85f; }
            if (plates) { Plate l; FastNoise nz; const auto c = plateCtl (q, seed, 1, 0); l.reset (c, sr); l.strike (c, .85f, sr); for (int n = 0; n < N; n += 32) l.run (c, nullptr, o.data() + n, sd.data() + n, 32, sr, nz); calP[i] = rms() / .85f; } }
    }
    static Loop::Ctl loopCtl (const Sound& q, float seed, float hard, float semis) { Loop::Ctl c; c.f0 = std::min (3000.f, F0 (q.k[P]) * std::exp2 (semis / 12)); c.mat = q.k[MAT]; c.grit = q.x[BC]; c.move = q.k[W]; c.hard = hard; c.ct = q.k[CT]; c.tail = TT (q.k[TAIL]); c.seed = seed; return c; }
    static Plate::Ctl plateCtl (const Sound& q, float seed, float hard, float semis) { Plate::Ctl c; c.f0 = std::min (2200.f, std::max (90.f, F0 (q.k[P]) * std::exp2 (semis / 12) * .72f)); c.tail = TT (q.k[TAIL]); c.amt = q.x[SH]; c.hard = hard; c.ct = q.k[CT]; c.seed = seed; return c; }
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
// shared: the room of projects from before version 5, which all drums send into. Without it, only their ringing along is shared
struct Globals { int key = -1, scale = 0, dpad = 0; bool rep = false; int keys = -1; float bpm = 112, bendRange = 2; bool shared = true; Slot src[kSlots]; int nl = 0; Link links[kLinks]; void read (const float* f) { const auto lim = PadState::lim; shared = f[7] < .5f; bendRange = f[6] > 0 ? lim (f[6], 0, 48) : 2; key = (int) lim (f[0], -1, 11); scale = (int) lim (f[1], 0, 2); dpad = (int) lim (f[2], 0, kPads - 1); rep = f[3] > .5f; keys = (int) lim (f[4], -1, kPads - 1); bpm = lim (f[5], 20, 999); f += 8; for (auto& q : src) { for (auto& v : q.v) v = lim (*f++, -4096, 4096); if (! (q.v[0] >= 0 && q.v[0] < kModKinds)) q.v[0] = 0; } nl = (int) lim (*f++, 0, kLinks); for (auto& l : links) { l.s = (int) lim (f[0], 0, kSlots + kOwn - 1); l.to = (int) lim (f[1], -1, 200); l.what = (int) lim (f[2], 0, 1); l.a = lim (f[3], -4, 4); f += 4; } } };

// Wait-free handover of a value from one writer thread to the audio thread
template <class T> struct Handover {
    T buf[3]; std::atomic<int> mid { 1 }; int w = 0, r = 2;
    T& back() { return buf[w]; }
    void publish() { w = mid.exchange (w | 4, std::memory_order_acq_rel) & 3; }
    bool fetch() { if (! (mid.load (std::memory_order_acquire) & 4)) return false; r = mid.exchange (r, std::memory_order_acq_rel) & 3; return true; }
    const T& get() const { return buf[r]; }
};

struct HitInfo { int pad = 0; float vel = 0, x = 0, y = 0, dur = 0, fromX = -1, fromY = -1, n = 0, semis = 0, flt = 0, res = 0, fx[kFy] {}; Sound s {}; float cl[kCloth] {}, skip = 0, moved = 0, deep[kDeep] {}; }; // deep: the deep settings as they were for this hit, if anything moves them
struct Snip { int n = 0; float rate = 48000; float d[kSnip] {}; }; // a piece of a recording, to hear what was found in it
struct Transport { bool playing = false; double ppq = 0, bpm = 0; };

// numbers saved by versions 1 and 2, in today's layout. Everything new is at the setting that changes nothing
inline std::vector<float> upgradePad6 (const std::vector<float>& f) {
    constexpr size_t kNew = 2 + kCloth; if (f.size() == (size_t) kPadFlat5) { auto o = f; o.insert (o.end(), kNew, 0.f); return o; }
    if (f.size() == (size_t) kPadFlat3 || f.size() == (size_t) kPadFlat4) { auto o = f; if (f.size() == (size_t) kPadFlat3) o.push_back (0.f); o.insert (o.end(), kDeepDef, kDeepDef + kDeep0); o.insert (o.end(), kNew, 0.f); return o; }
    if (f.size() != (size_t) kPadFlat1 && f.size() != (size_t) kPadFlat2) return f; std::vector<float> o; o.reserve ((size_t) kPadFlat); const float* p = f.data();
    for (int i = 0; i < kAnch; ++i) { o.insert (o.end(), p, p + kSnd2); o.insert (o.end(), (size_t) kExtra, 0.f); p += kSnd2; }
    o.insert (o.end(), p, p + 10); p += 10; o.insert (o.end(), (size_t) (kTw - 9), 0.f); o.insert (o.end(), p, f.data() + kPadFlat1); if (f.size() == (size_t) kPadFlat2) o.insert (o.end(), f.data() + kPadFlat1, f.data() + kPadFlat1 + 11); else o.insert (o.end(), 11, 0.f);
    const float fx[kFy] = { .5f, 0, 0, 0, 0, 0, 0, 0, .5f }; o.insert (o.end(), fx, fx + kFy); o.insert (o.end(), 6, 0.f); o.insert (o.end(), kDeepDef, kDeepDef + kDeep0); o.insert (o.end(), kNew, 0.f); return o;
}
inline std::vector<float> upgradePad (const std::vector<float>& f) { auto o = upgradePad6 (f); if (o.size() == (size_t) kPadFlat6) { o.insert (o.end(), (size_t) (kRoutes - 12) * 3, 0.f); o.insert (o.end(), kDeepDef + kDeep0, kDeepDef + kDeep); o.insert (o.end(), 2, 0.f); } return o; }
inline std::vector<float> upgradeParams (std::vector<float> f, const std::vector<std::vector<float>>& pads) { // pads: already upgraded
    if (f.size() == (size_t) kParams1) f.resize ((size_t) kParams2, 0.f); if (f.size() == (size_t) kParams4 || f.size() == (size_t) kParams5 || f.size() == (size_t) kParams6) f.resize ((size_t) kParams, 0.f); if (f.size() != (size_t) kParams2) return f; f.resize ((size_t) kParams, 0.f);
    for (int i = 0; i < kPads; ++i) { f[(size_t) (FY0 + i * kFy + Y_WIDTH)] = .5f; const auto& p = pads[(size_t) i]; f[(size_t) (FY0 + i * kFy + Y_SPACE)] = p.size() == (size_t) kPadFlat && p[(size_t) (kAnch * kSnd + 1 + kTw + 3 + 3 + 96 + 1 + 36 + 1)] > .5f ? 0.f : .5f; } return f; // drums on their own output used to skip the room
}

class Engine {
public:
    std::atomic<float> param[kParams];
    Handover<PadState> pad[kPads + 1]; Handover<Globals> glob;
    Handover<Patterns> pats; PatternPlayer player;
    bool dry = false, still = false; // no kit effects, no hit-to-hit variation (used when matching samples)
    std::atomic<float> meter[kPads] {}, peakL { 0 }, peakR { 0 }, wheelNow { 0 }, pressNow[kPads] {}, springNow[kPads] {}, roomNow[kPads] {}, srcNow[kSlots] {}, srcAt[kSlots] {}; // srcNow and srcAt: how high every modulator stands, and how far along it is, for the window
    Handover<Snip> snip;

    Engine() { for (auto& p : param) p = 0; for (int i = 0; i < kPads; ++i) { param[i * kPP + X] = .5f; param[i * kPP + Y] = .5f; param[i * kPP + LVL] = .8f; param[i * kPP + PAN] = .5f; param[FY0 + i * kFy + Y_WIDTH] = .5f; param[FY0 + i * kFy + Y_SPACE] = .5f; } param[G_ROOM] = .28f; param[G_FIN] = .45f; prepare (48000); }

    void prepare (double rate, bool full = true) {
        sr = rate; dt = 1 / rate; for (auto& v : voice) v = Voice(); now = 0; beats = 0; seqOn = false; duckEnv = 0; roomG = param[G_ROOM]; springG = param[G_SPRING]; finG = param[G_FIN]; dustG = param[G_DUST]; dHold[0] = dHold[1] = 0; mnz.s = 22222; for (auto& h : mUp2) h.reset(); for (auto& h : mDn2) h.reset(); duckAt = 0; count = 1; phase = 0; for (auto& r : rt) r = Rt(); clearMotion(); sideS = sidePk = 0;
        if (full) { static const float fc[kBands] = { 250, 500, 1000, 2000, 4000, 7000, 11000, 15500 };
        for (int i = 0; i < kBands; ++i) { const double f = std::min ((double) fc[i], sr * .46), g = std::tan (kPi * f / sr), k = i < 4 ? 1.7 : 2.1, a1 = 1 / (1 + g * (g + k)); bg1[i] = (float) a1; bg2[i] = (float) (g * a1); bg3[i] = (float) (g * g * a1);
            // measure the band's own noise gain once, so levels mean the same at every sample rate
            float s1 = 0, s2 = 0, s3 = 0, s4 = 0; double e = 0; FastNoise nz; for (int n = 0; n < 24000; ++n) { const float x = nz(), v3 = x - s2, v1 = bg1[i] * s1 + bg2[i] * v3, v2 = s2 + bg2[i] * s1 + bg3[i] * v3; s1 = 2 * v1 - s1; s2 = 2 * v2 - s2; const float u3 = v1 - s4, u1 = bg1[i] * s3 + bg2[i] * u3, u2 = s4 + bg2[i] * s3 + bg3[i] * u3; s3 = 2 * u1 - s3; s4 = 2 * u2 - s4; if (n > 4000) e += u1 * u1; } bnorm[i] = (float) (1 / std::sqrt (e / 20000)); } }
        for (auto& r : roll) r = Roll(); for (int i = 0; i < kPads; ++i) { pressT[i] = pressS[i] = 0; held[i] = false; } wheelT = bendT = bendS = 0; for (auto& q : slotS) q = 0; snOn = false;
        if (full && ! dry) { const size_t cap = (size_t) (sr * 2.02) + 8; for (auto& e : echo) { e.d.assign (cap, 0); e.clear(); } tank.prepare (sr); for (auto& a : amb) { a.room.prepare (sr); a.spring.prepare (sr); a.dry = 1; a.rm = a.sp = 0; } } else for (auto& e : echo) e.on = false;
        if (skipBuf.empty()) skipBuf.assign ((size_t) kVoices * Skip::kCap * 2, 0.f); if (loopBuf.empty()) loopBuf.assign ((size_t) (kVoices * Loop::K * Loop::kLen), 0.f);
        static const int dl[8] = { 1031, 1327, 1523, 1871, 2053, 2381, 2677, 3109 }; for (int i = 0; i < 8; ++i) { fdnLen[i] = std::min (kFdn - 1, (int) (dl[i] * sr / 48000 * .62)); fdnG[i] = (float) std::pow (10, -3 * fdnLen[i] / (sr * .55)); fdnLp[i] = 0; fdnPos[i] = 0; } if (full) std::memset (fdn, 0, sizeof fdn);
        std::memset (sRe, 0, sizeof sRe); std::memset (sIm, 0, sizeof sIm); symDirty = true; compEnv = 0; for (auto& h : mUp) h.reset(); for (auto& h : mDn) h.reset(); mClip[0] = mClip[1] = SoftClip(); dHold[0] = dHold[1] = 0; dLp[0] = dLp[1] = 0; dPhase = 1; hiss = 0;
    }

    // ───────── triggering (audio thread) ─────────
    void noteOn (int note, float vel) { sync(); const auto& g = glob.get(); if (g.keys >= 0) keyOn (g.keys, note - 60, vel, note); else if (note >= kPatNote && note < kPatNote + kPatKeys) player.note (note - kPatNote, vel); else if (note >= 36 && note < 36 + kPads) hit (note - 36, vel, true); }
    void noteOff (int note) { if (note >= kPatNote && note < kPatNote + kPatKeys) player.noteOff (note - kPatNote); if (glob.get().keys < 0) { if (note >= 36 && note < 36 + kPads) release (note - 36); return; } pressT[glob.get().keys & 15] = 0; for (int i = kKeyVoice; i < kVoices; ++i) if (voice[i].on && voice[i].note == note) { voice[i].note = -1; voice[i].damp = (float) (1 - std::exp (-32 * dt / .09)); if (voice[i].back) voice[i].ogk = (float) std::exp (-dt / .02); } }
    // held: a release will follow, so "while held" rolls and "stops with the note" can work
    void hit (int i, float vel, bool isHeld = false, bool byPattern = false) {
        sync(); if (i < 0 || i >= kPads) return; const auto& p = pad[i].get(); Roll& r = roll[i]; r = Roll(); held[i] = isHeld; if (! byPattern) lastPad = i; pressT[i] = pressS[i] = 0;
        if (p.rollN && p.audible) { r.on = true; r.held = isHeld; r.n = p.rollN > 0 ? p.rollN : isHeld ? 1 << 30 : 4; r.k = 1; r.vel = vel; r.gap = gapOf (p, 0); r.next = now + r.gap; if (r.n < 2) r.on = false; }
        trigger (voice[i], i, vel * rollLevel (p, 0), 0, i);
    }
    float spotX = -1, spotY = 0; // the spot of the step being played, for the next trigger only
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
    void panic() { for (auto& v : voice) if (v.on) { v.damp = .5f; v.ogk = (float) std::exp (-dt / .004); } for (auto& r : roll) r.on = false; for (auto& e : echo) e.clear(); snOn = false; player.clear(); }

    // out: kOuts stereo pairs (main first); null pairs are skipped and folded into main
    // side: another track, one channel, for modulators that follow it
    void process (float* const* out, int numOuts, int n, Transport tr, const float* side = nullptr) {
        sync(); if (tr.bpm <= 0) tr.bpm = glob.get().bpm; bpm = tr.bpm;
        if (tr.playing) { const double exp_ = beats; if (! wasPlaying || std::abs (tr.ppq - exp_) > .02) { if (! wasPlaying) restart (true); else if (tr.ppq < exp_ - .02) restart (false); } beats = tr.ppq; } else if (wasPlaying) for (auto& r : roll) r.on = false; wasPlaying = tr.playing; hostPlaying = tr.playing;
        player.salt.store (glob.get().rep ? 0 : luck, std::memory_order_relaxed); const bool pv = player.on(); if (pv && ! seqOn) { seqOn = true; if (! tr.playing) { beats = 0; restart (true); } player.rewind (true); } if (! pv) { seqOn = false; player.shown.store (0, std::memory_order_relaxed); }
        int pos = 0; const double bps = bpm / 60 * dt;
        while (pos < n) {
            int len = std::min (n - pos, kBlk - phase);
            if (seqOn) len = player.run (pats.get(), beats, bps, len, [this] (const PatternPlayer::Hit& h) { spotX = h.x; spotY = h.y; hit (h.pad, h.vel, false, true); spotX = -1; }); len = runTimers (len);
            if (side) for (int j = pos; j < pos + len; ++j) sidePk = std::max (sidePk, std::abs (side[j])); render (out, numOuts, pos, len); pos += len; phase = (phase + len) % kBlk; now += len * dt; beats += len * bps;
        }
        playSnip (out, n);
    }
    bool popHit (HitInfo& h) { const int r = hr.load(); if (r == hw.load (std::memory_order_acquire)) return false; h = hq[r]; hr.store ((r + 1) % kHq, std::memory_order_release); return true; }
    double beatNow() const { return beats; }
    double timeNow() const { return driftTime(); }

private:
    static constexpr int kBlk = 32, kFdn = 4096, kHq = 64; static constexpr float kTank = .26f, kSpring = .6f, kRoom = 1.9f;
    struct Pend { int in; float amp; int kind; };
    struct Voice {
        bool on = false; int pi = 0, note = -1; float semis = 0, damp = 0, level = 0; double t = 0; float vel = 1, jx = 0, jy = 0, hx = .5f, hy = .5f, sx = -1, sy = 0; float cn = 0, cgap = 0; float str = 1; float hj[kRes] {}; bool hOn = false; float hTail = 0, hSm = 1, hAt = 0, alk = 1, ck[4] {}, ckA = 0, cx2 = 0, cx3 = 0, dim = 1, dimT = 1, dl_[2] {}; bool ckOn = false; // what the hand did this time; the stick
        alignas (32) float re[kRes] {}, im[kRes] {}, c[kRes] {}, s[kRes] {}, sg[kRes] {}, jit[kRes] {}, det[kRes] {}, gl[kRes] {}; int nr = 0, nd = 0; bool coef = false; float lastSig[8 + kCloth] {};
        double bph[2] {}, benv[2] {}; double bt[2] {}; int bs = 0; float bfade[2] {};
        alignas (32) float n1[kBands] {}, n2[kBands] {}, n3[kBands] {}, n4[kBands] {}, eMain[kBands] {}, ePre[kBands] {}, gb[kBands] {}, gbT[kBands] {}; FastNoise nz; Noise8 nb; float sq[6] {};
        float eSm = 0, eCl = 0, sm1 = 0, sm2 = 0, chp = 0, cx = 0; double chPh = 0; float chF = 0; float ap[128] {}; int app = 0;
        Halfband up, dn; SoftClip clip; SinFold fold; float norm = 1, normT = 1, bodyG = 0, bodyGT = 0, boomG = 0, boomGT = 0, gL = 0, gR = 0, drv = 1, foldA = 0, e0 = 1, amod = 0; float lqv[kSeg] {};
        Pend pend[12] {}; int np = 0; Rng rng; float mt = 0; bool fresh = false; int out = 0;
        Sound cur {}; Sound raw {}; float w[kAnch] { 1, 0, 0, 0, 0 }, rm = 0, spr = 0, cl[kCloth] {}, fraw[4] {}, gk[kSeg] {}, dlv[kSeg] {}, wob[2] { 1, 1 }; bool clo = false; Drift dw[2]; Rattle rat; Chink chk; Static stc; float mx = .5f, my = .5f, barAt = 0, dice[kSlots] {}, tw[kTw] {}, dpm[kDeep] {}, alv = 0, apn = 0, skip = 0; bool dm = false; /* where the hit landed, on the map and in the bar; what this hit rolled; the values of Detail and the deep settings with everything that moves them */ // raw: the sound before Simplify and Complicate, for the record
        // rm, spr: how much Space and Spring
        // texture and body kinds: two of each may sound at once, while the map slides between them
        Texture tex[2]; TexCtl tc; float te = 0, teT = 0, teTop = 0, texW = 0, hissG = 1, hissT = 1, flut[kBands + 1] {}; Drift fl[kBands + 1]; float wm = 1, wmT = 1, wf = 0, wfT = 0, wl = 0, wlT = 0, wp = 0, wpT = 0, wg = 0, wgT = 0, xb = 0, xTop = 1, dg = 1, link = 0, hb = 0, hitLen = .012f, smT = .026f, jv = 1; int jn = 0; FmBody fmb; SignalBody sig; GateBody gate; float wk = 0, wkT = 0; Loop loop; Plate plate; DrumFx fx; float fa[kFy] { .5f, 0, 0, 0, 0, 0, 0, 0, .5f }, ws = 1;
        int back = 0; double u = 0; float ra[kRes] {}, lr[kRes] {}, rn[kBands] {}, rstr = 0, rsm = 0, rcl = 0; // backwards: time left until the strike, and what each part grows to
        float og = 1, ogk = 1, flt = 0, res = 0, fs[2][4] {}, fg = 0, ll = 0, lr2 = 0, dcL = 0, dcR = 0; int fm = 0;
    };
    struct Roll { bool on = false, held = false; int k = 0, n = 0; double next = 0, gap = 0; float vel = 0; } roll[kPads];
    struct Echo { // y = x + g² y[2T]: the tap at T is every odd repeat, the tap at 2T every even one, which is a ping-pong from one line
        std::vector<float> d; int w = 0; bool on = false; float env = 0, lp = 0, hp = 0, lp1 = 0; double T = 0, ph = 0;
        void clear() { if (on) std::fill (d.begin(), d.end(), 0.f); w = 0; on = false; env = lp = hp = lp1 = 0; T = 0; }
        float read (double at) const { const int c = (int) d.size(); double x = w - at; if (x < 0) x += c; const int i = (int) x; const float f = (float) (x - i); const int j = i + 1 >= c ? i + 1 - c : i + 1; return d[(size_t) i] + (d[(size_t) j] - d[(size_t) i]) * f; }
    } echo[kPads]; float echoAmt[kPads] {}, echoIn[kPads][32] {}; int echoOut[kPads] {}; bool echoDk[kPads] {};
    float pressT[kPads] {}, pressS[kPads] {}, wheelT = 0, bendT = 0, bendS = 0; bool held[kPads] {}; int lastPad = 0; bool snOn = false; double snPos = 0;
    double sr = 48000, dt = 1 / 48000., now = 0, beats = 0, bpm = 112; bool wasPlaying = false, hostPlaying = false, seqOn = false; int phase = 0; uint64_t count = 1;
    Voice voice[kVoices]; struct Rt { float n = 0; double last = -1e6; float vel = 0; } rt[kPads + 1];
    float bg1[kBands], bg2[kBands], bg3[kBands], bnorm[kBands];
    HitInfo hq[kHq]; std::atomic<int> hw { 0 }, hr { 0 };
    // master
    float fdn[8][kFdn], fdnLp[8]; int fdnLen[8], fdnPos[8]; float fdnG[8]; alignas (32) float sRe[32], sIm[32], sC[32], sS[32], sA[32]; bool symDirty = true;
    float duckEnv = 0, duckAt = 0, compEnv = 0, dHold[2] {}, dLp[2] {}, dPhase = 1, hiss = 0; Halfband mUp[2], mDn[2], mUp2[2], mDn2[2]; SoftClip mClip[2]; FastNoise mnz; float mGain = 1, roomG = 0, dustG = 0, finG = 0, springG = 0; float roomIn[kBlk] {}; Tank tank;
    struct Around_ { Room room; Spring spring; float in[2][kBlk] {}, rm = 0, sp = 0, dry = 1; bool any = false, dk = false; int out = 0; } amb[kPads]; // a room and a spring for every drum
    std::vector<float> loopBuf, skipBuf;
    // motion
    double warp[kSlots] {}; float slotS[kSlots] {}, ring[kSlots][kPads + 1][16] {}, kitAdd[4] {}, sidePk = 0, sideS = 0; uint16_t rolled[kSlots][kPads + 1] {}; int lastHit = 0, srcTick = 0; float dpN[kPads][kDeep] {}; bool dpM[kPads] {}; const float* dpOf (int i) const { return dpM[i] ? dpN[i] : pad[i].get().dp; }
    void clearMotion() { for (auto& w : warp) w = 0; std::memset (rolled, 0, sizeof rolled); }

    void sync() { for (int i = 0; i <= kPads; ++i) if (pad[i].fetch()) { symDirty = true; if (i < kPads) dpM[i] = false; } glob.fetch(); if (pats.fetch()) player.changed(); if (snip.fetch()) { snOn = snip.get().n > 0; snPos = 0; } }
    void restart (bool clean) { // the song starts or loops. With "same every time" on, a start also clears whatever was still ringing
        for (auto& r : rt) { r.n = 0; r.last = -1e6; } for (auto& r : roll) if (! r.held) r.on = false; for (auto& w : warp) w = 0; if (clean) luck = (int) (count * 7919 % 9973); player.rewind (clean); if (! clean || ! glob.get().rep) return;
        count = 1; now = 0; phase = 0; for (auto& v : voice) v = Voice(); for (auto& e : echo) e.clear(); for (auto& r : roll) r.on = false; clearMotion(); clearMaster();
    }
    // the last net: whatever goes wrong inside, one drum or one block falls silent and not the whole song. Looks at the bits, because fast maths assumes this never happens
    static bool broken (const float* a, int n) { float t = 0; for (int j = 0; j < n; ++j) t += a[j]; uint32_t b; std::memcpy (&b, &t, 4); return (b & 0x7f800000u) == 0x7f800000u; }
    void clearMaster() { std::memset (fdn, 0, sizeof fdn); for (int i = 0; i < 8; ++i) { fdnLp[i] = 0; fdnPos[i] = 0; } std::memset (sRe, 0, sizeof sRe); std::memset (sIm, 0, sizeof sIm); compEnv = duckEnv = duckAt = hiss = 0; mnz.s = 22222; roomG = param[G_ROOM]; springG = param[G_SPRING]; if (! tank.ap.empty()) tank.clear(); for (auto& a : amb) { if (a.room.on) a.room.clear(); if (a.spring.on) a.spring.clear(); a.room.again(); a.spring.again(); a.dry = 1; } finG = param[G_FIN]; dustG = param[G_DUST]; for (int c = 0; c < 2; ++c) { mUp[c].reset(); mDn[c].reset(); mUp2[c].reset(); mDn2[c].reset(); mClip[c] = SoftClip(); dHold[c] = dLp[c] = 0; } dPhase = 1; }
    double lfoBeats() const { return beats; }
    double driftTime() const { return hostPlaying || seqOn ? beats * 60 / bpm : now; }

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
        for (int k = 0; k < kRes; ++k) { v.re[k] *= .25f; v.im[k] *= .25f; } for (auto& x : v.eMain) x *= .3f; v.t = 0; update (v, true); strike (v, v.rstr, 1); stuck (v, pad[v.pi].get(), v.rng.next()); if (v.pi == glob.get().dpad) duckAt = std::max (duckAt, .35f + .65f * v.vel);
    }
    void playSnip (float* const* out, int n) { if (! snOn) return; const Snip& q = snip.get(); const double st = q.rate * dt; for (int i = 0; i < n; ++i) { const int k = (int) snPos; if (k + 2 >= q.n) { snOn = false; return; } const float f = (float) (snPos - k), x = q.d[std::max (0, k - 1)], a = q.d[k], b = q.d[k + 1], c = q.d[k + 2], y = a + .5f * f * (b - x + f * (2 * x - 5 * a + 4 * b - c + f * (3 * (a - b) + c - x))); out[0][i] += y * .8f; out[1][i] += y * .8f; snPos += st; } }

    // ───────── modulators ─────────
    struct Ctx { float n, gap, vel; double th; int pi; float mx = .5f, my = .5f, bar = 0; const float* dice = nullptr; int depth = 0; };
    static float curve (float x, float c) { return std::pow (clamp01 (x), std::exp2 (c * 4 - 2)); }
    // what other modulators do to this one: how fast it goes (three octaves each way), and how much of it is left
    float faster (int i, const Ctx& h, bool& live) const { const auto& g = glob.get(); if (h.depth > 2) return 1; float t = 0; Ctx q = h; ++q.depth; for (int k = 0; k < g.nl; ++k) if (g.links[k].to == i && g.links[k].what == 0) t += g.links[k].a * srcVal (g.links[k].s, q, live); return t == 0 ? 1.f : std::exp2 (3 * std::max (-2.f, std::min (2.f, t))); }
    float strength (int i, const Ctx& h, bool& live) const { const auto& g = glob.get(); if (h.depth > 2) return 1; float t = 1; Ctx q = h; ++q.depth; for (int k = 0; k < g.nl; ++k) if (g.links[k].to == i && g.links[k].what == 1) { const float a = g.links[k].a; float u = srcVal (g.links[k].s, q, live); if (twoWay (g.links[k].s)) u = (u + 1) * .5f; t *= a >= 0 ? 1 - a * (1 - clamp01 (u)) : 1 + a * clamp01 (u); } return t; }
    bool twoWay (int i) const { if (i >= kSlots) return false; const int k = glob.get().src[i].kind(); return k == M_LFO || k == M_DRIFT || k == M_DICE; } // the others go from 0 to 1
    static float wave (const float* v, double ph, double salt) { // one LFO shape, from a phase counted in turns
        const double f = ph - std::floor (ph); switch ((int) v[1]) { case 0: return (float) std::sin (2 * kPi * f); case 1: { double z = f + .75; z -= std::floor (z); return (float) (1 - 4 * std::abs (z - .5)); } case 2: return (float) (1 - 2 * f); case 3: return f < .5 ? 1.f : -1.f; case 4: return hash01 ((float) (std::fmod (std::floor (ph), 4096.) + salt)) * 2 - 1; case 5: return (float) (2 * f - 1);
            default: { const int n = std::min (31, std::max (2, (int) v[6])); const double x = f * n; const int k = std::min (n - 1, (int) x); const float a = v[9 + k]; return (v[8] > .5f ? mixf (a, v[9 + (k + 1) % n], (float) (x - k)) : a) * 2 - 1; } } }
    float srcVal (int i, const Ctx& h, bool& live) const {
        if (i >= kSlots) { live = true; return clamp01 (param[MC0 + std::min (kOwn - 1, i - kSlots)].load (std::memory_order_relaxed)); }
        const auto& g = glob.get(); const float* v = g.src[i].v; if (g.nl == 0) return PadState::lim (rawVal (i, v, h, live), -1, 1); const float a = strength (i, h, live); return a == 0 ? 0 : a * PadState::lim (rawVal (i, v, h, live), -1, 1);
    }
    // how many turns an LFO has made: with the song, or since the hit (and then once, or for as long as it rings)
    double lfoAt (int i, const float* v, const Ctx& h, bool& live) const {
        const int md = (int) v[3]; double ph; if (md == 0) ph = (v[7] > .5f ? driftTime() * v[2] : lfoBeats() / std::max (.05f, v[2])) + warp[i];
        else { ph = h.th * (v[7] > .5f ? v[2] : bpm / 60 / std::max (.05f, v[2])) * faster (i, h, live); if (md == 2) ph = std::min (ph, .99999); }
        return v[4] != 0 ? ph + v[4] : ph;
    }
    double riseAt (int i, const float* v) const { double u = (lfoBeats() + warp[i]) / std::max (1.f, v[1]); const int md = (int) v[3]; if (md == 2) return std::max (0., std::min (1., u)); u -= std::floor (u); return md == 1 ? 1 - std::abs (2 * u - 1) : u; }
    // how far along a modulator is, so the window can put its dot in the right place
    float whereAt (int i, const float* v, const Ctx& h) const {
        bool live = false; switch ((int) v[0]) {
            case M_LFO: return (float) std::fmod (lfoAt (i, v, h, live), 4096.); case M_ENV: return (float) std::min (2., h.th / std::max (.01f, v[1]) * faster (i, h, live)); case M_DRIFT: return (float) std::fmod ((driftTime() + warp[i]) * (.1 + v[1] * 3) + v[2], 8192.);
            case M_STEPS: { const int n = std::min (16, std::max (1, (int) v[1])), k = ((int) h.n - 1) / std::max (1, (int) v[18]); return (float) ((k % n + n) % n); } case M_RISE: return (float) riseAt (i, v);
            case M_BAR: { const int b = std::min (16, std::max (1, (int) v[2])); double x = std::fmod ((double) h.bar, b); if (x < 0) x += b; return (float) (x / b); } default: return h.n; }
    }
    float rawVal (int i, const float* v, const Ctx& h, bool& live) const {
        switch ((int) v[0]) {
            case M_LFO: { live = true; return wave (v, lfoAt (i, v, h, live), v[5] + (v[3] > .5f ? h.n * 17 : 0)); }
            case M_ENV: { live = true; const float x = (float) (h.th / std::max (.01f, v[1])) * faster (i, h, live); const int n = std::min (12, std::max (1, (int) v[2])); const float* q = v + 3; if (x <= 0) return q[1]; for (int k = 1; k < n; ++k) if (x <= q[k * 2]) return mixf (q[k * 2 - 1], q[k * 2 + 1], (x - q[k * 2 - 2]) / std::max (.001f, q[k * 2] - q[k * 2 - 2])); return q[n * 2 - 1]; }
            case M_DRIFT: { live = true; const double x = (driftTime() + warp[i]) * (.1 + v[1] * 3) + v[2], k = std::floor (x), f = x - k; const float u = (float) (f * f * (3 - 2 * f)); return mixf (hash01 ((float) std::fmod (k, 8192.)), hash01 ((float) std::fmod (k + 1, 8192.)), u) * 2 - 1; }
            case M_STEPS: { const int n = std::min (16, std::max (1, (int) v[1])), e = std::max (1, (int) v[18]), k = ((int) h.n - 1) / e; return v[2 + (k % n + n) % n]; }
            case M_FOLLOW: { live = true; const int w = (int) v[1]; if (w == 17) return slotS[i]; const double tau = std::max (.01, .05 + v[2]) / faster (i, h, live); if (w == 16) { float t = 0; for (int p = 0; p < kPads; ++p) t = std::max (t, (float) std::exp (-std::max (0., now - rt[p].last) / tau)); return t; } return (float) std::exp (-std::max (0., now - rt[std::min (kPads - 1, std::max (0, w))].last) / tau); }
            case M_TOUCH: return v[1] < .5f ? curve (h.vel, v[2]) : curve (h.gap / std::max (.02f, v[3]), v[2]);
            case M_PRESS: live = true; return curve (h.pi < kPads ? pressS[h.pi] : 0, v[1]);
            case M_WHEEL: live = true; return slotS[i];
            case M_PACE: { const float x = h.gap / std::max (.02f, v[1]); return curve (v[3] > .5f ? x : 1 - x, v[2]); }
            case M_DICE: return h.dice ? h.dice[i] : 0;
            case M_RISE: live = true; return curve ((float) riseAt (i, v), v[2]);
            case M_MAP: { live = true; const int w = (int) v[1]; return w == 0 ? h.mx : w == 1 ? 1 - h.my : clamp01 (2 * std::sqrt ((h.mx - .5f) * (h.mx - .5f) + (h.my - .5f) * (h.my - .5f))); }
            case M_BAR: { const int b = std::min (16, std::max (1, (int) v[2])); double x = std::fmod ((double) h.bar, b); if (x < 0) x += b; if (v[1] > .5f) return (float) (x / b); const int q = (int) std::lround (x * 4) % (b * 4); return q == 0 ? 1.f : b % 2 == 0 && q == b * 2 ? .75f : q % 4 == 0 ? .5f : q % 2 == 0 ? .25f : 0.f; }
            default: return 0;
        }
    }
    // the hit that was played last, for everything that belongs to no hit in particular
    Ctx lastCtx() const { const Voice& v = voice[lastHit]; Ctx h { v.cn, v.cgap, v.vel, std::max (0., now - rt[lastHit].last), lastHit }; h.mx = v.mx; h.my = v.my; h.bar = v.barAt; h.dice = v.dice; return h; }
    // once every 32 samples: what other modulators push along, what follows another track, and what moves the bars of the whole kit
    void motion() {
        const auto& g = glob.get(); const double sec = kBlk * dt; const Ctx h = lastCtx(); bool live = false, wheel = false; sideS = sidePk; sidePk = 0;
        for (int i = 0; i < kSlots; ++i) { const float* v = g.src[i].v; const int kind = (int) v[0]; if (kind == M_WHEEL) { slotS[i] += (wheelT - slotS[i]) * (float) (1 - std::exp (-sec / (.004 + 1.2 * v[1] * v[1]))); if (! wheel) { wheel = true; wheelNow.store (slotS[i], std::memory_order_relaxed); } } else if (kind == M_FOLLOW && (int) v[1] == 17) { const float x = std::min (1.f, sideS * 1.4f); slotS[i] = x > slotS[i] ? slotS[i] + (x - slotS[i]) * .5f : slotS[i] * (float) std::exp (-sec / std::max (.005, .03 + v[2] * .7)); }
            if (g.nl && (kind == M_LFO || kind == M_DRIFT || kind == M_RISE)) { bool any = false; for (int k = 0; k < g.nl; ++k) any |= g.links[k].to == i && g.links[k].what == 0; if (! any) warp[i] = 0; else { const double f = faster (i, h, live) - 1; warp[i] += f * (kind == M_DRIFT ? sec : kind == M_RISE ? sec * bpm / 60 : v[7] > .5f ? sec * v[2] : sec * bpm / 60 / std::max (.05f, v[2])); } } }
        for (auto& a : kitAdd) a = 0; for (int k = 0; k < g.nl; ++k) if (const int t = g.links[k].to - kToKit; t >= 0 && t < 4) kitAdd[t] += g.links[k].a * srcVal (g.links[k].s, h, live);
        if ((++srcTick & 7) == 0) for (int i = 0; i < kSlots; ++i) { const bool on = g.src[i].kind() != M_NONE; srcNow[i].store (on ? srcVal (i, h, live) : 0.f, std::memory_order_relaxed); srcAt[i].store (on ? whereAt (i, g.src[i].v, h) : 0.f, std::memory_order_relaxed); }
    }
    void rollDice (Voice& v, uint64_t seed) { // a new value for this hit, or one of the last few again
        const auto& g = glob.get(); for (int i = 0; i < kSlots; ++i) { const float* q = g.src[i].v; if ((int) q[0] != M_DICE) { v.dice[i] = 0; continue; } Rng r; r.seed (seed * 31 + (uint64_t) (i * 7919 + 13)); const float nw = r.uni(), luck_ = r.uni(); const int L = std::min (16, std::max (0, (int) q[2])); float x = nw; if (L > 0) { const int at = (((int) v.cn - 1) % L + L) % L; auto& seen = rolled[i][v.pi]; float& c = ring[i][v.pi][at]; if (! (seen >> at & 1) || luck_ > q[3]) { c = nw; seen = (uint16_t) (seen | 1u << at); } x = c; } const int lv = (int) q[1]; if (lv > 1) x = std::min (1.f, std::floor (x * lv) / (lv - 1)); v.dice[i] = x * 2 - 1; } }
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
        const int i = v.pi; const PadState& p = pad[i].get(); float x, y; if (p.pathOn && p.np > 1) { x = v.hx; y = v.hy; } else padPos (p, i, v.cn, x, y); if (v.sx >= 0) { x = v.sx; y = v.sy; } bool live = false; float add[7] {}, af[3] {}, ay[kFy + 3] {}, acl[kCloth] {}, ask = 0, dx = 0, dy = 0; v.mx = clamp01 (x + v.jx); v.my = clamp01 (y + v.jy); v.alv = v.apn = 0; std::memcpy (v.tw, p.tw, sizeof v.tw); bool dm = false; Ctx h { v.cn, v.cgap, v.vel, v.t, i }; h.mx = v.mx; h.my = v.my; h.bar = v.barAt; h.dice = v.dice;
        for (int k = 0; k < p.nm; ++k) { const float a = srcVal (p.mods[k].s, h, live) * p.mods[k].a; const int d = p.mods[k].d; if (d == 7) dx += a * .5f; else if (d == 8) dy -= a * .5f; else if (d >= 0 && d < 7) add[d] += a; else if (d >= 9 && d < 12) af[d - 9] += a; else if (d >= 12 && d < 15 + kFy) ay[d - 12] += a; else if (d < DE_CLOTH) v.tw[d - DE_TW] += a; else if (d < DE_LVL) acl[d - DE_CLOTH] += a; else if (d == DE_LVL) v.alv += a; else if (d == DE_PAN) v.apn += a * .5f; else if (d == DE_SKIP) ask += a; else if (d < kDests) { if (! dm) { dm = true; std::memcpy (v.dpm, p.dp, sizeof v.dpm); } v.dpm[d - DE_DEEP] += a; } }
        v.dm = dm; if (dm) for (auto& q : v.dpm) q = clamp01 (q); if (i < kPads && &v < voice + kPads) { dpM[i] = dm; if (dm) std::memcpy (dpN[i], v.dpm, sizeof v.dpm); } v.skip = clamp01 ((i < kPads ? param[SK0 + i].load (std::memory_order_relaxed) : p.aSk) + ask);
        cloths (v, p, ay[kFy + 2], acl);
        for (int k = 0; k < kFy; ++k) { const float a = (i < kPads ? param[FY0 + i * kFy + k].load (std::memory_order_relaxed) : p.aFx[k]) + ay[k]; v.fa[k] = k == Y_ATTACK || k == Y_SUSTAIN ? std::max (-1.f, std::min (1.f, a)) : clamp01 (a); } v.rm = i < kPads ? clamp01 (param[RM0 + i].load (std::memory_order_relaxed) + ay[kFy]) : 0; v.spr = i < kPads ? clamp01 (param[SP0 + i].load (std::memory_order_relaxed) + ay[kFy + 1]) : 0;
        if (i < kPads) { const auto fx = [&] (int k) { return param[FX0 + i * kFx + k].load (std::memory_order_relaxed) + af[k]; }; v.flt = std::max (-1.f, std::min (1.f, fx (F_FILTER))); v.res = clamp01 (fx (F_RESO)); echoAmt[i] = clamp01 (fx (F_ECHO)); } else { v.flt = p.aFlt; v.res = p.aRes; }
        x = clamp01 (x + v.jx + dx); y = clamp01 (y + v.jy + dy); weights (x, y, v.w); Sound& s = v.cur;
        for (int k = 0; k < kKeys; ++k) { float t = 0; for (int a = 0; a < kAnch; ++a) t += v.w[a] * p.a[a].k[k]; s.k[k] = t; } for (int k = 0; k < kBands * 2; ++k) { float t = 0; for (int a = 0; a < kAnch; ++a) t += v.w[a] * p.a[a].b[k]; s.b[k] = t; }
        if (v.clo) { const float reach = 1 + .9f * std::max (0.f, -(v.cl[0] + v.cl[1] + v.cl[2]) / 3); static const int kk[5] = { P, BP, TAIL, BL, AL }; for (int k : kk) { const float c = p.a[0].k[k]; s.k[k] = clamp01 (c + (s.k[k] - c) * reach); } } // the simpler, the more what is left has to differ
        const float at0 = s.k[AT]; static const int pk[7] = { CLICK, SMACK, AIR, BODY, TAIL, BOOM, P }, tk[9] = { BP, BL, AT, AL, CT, BD, MAT, MB, W };
        for (int k = 0; k < 7; ++k) { const float t = i < kPads ? param[i * kPP + T_CLICK + k].load (std::memory_order_relaxed) : 0; s.k[pk[k]] = clamp01 (s.k[pk[k]] + t); } blend (v, p); if (p.gen > 2 && v.tw[6] != 0 && (s.x[SH] > 0 || s.k[MAT] + v.tw[6] > 1)) { const float m = s.k[MAT] + s.x[SH] / 2.5f; s.x[SH] = clamp01 ((m + v.tw[6] - 1) * 2.5f); s.k[MAT] = m; } for (int k = 0; k < 9; ++k) s.k[tk[k]] = clamp01 (s.k[tk[k]] + v.tw[k]);
        if (v.hTail != 0) { s.k[TAIL] = clamp01 (s.k[TAIL] + v.hTail); s.k[AT] = clamp01 (s.k[AT] + v.hAt); } for (int k = 0; k < 7; ++k) if (add[k] != 0) s.k[pk[k]] = clamp01 (s.k[pk[k]] + add[k] * (k == 6 ? .5f : 1.f));
        if (glob.get().key >= 0 && i < kPads) { s.k[P] = clamp01 (iF0 (snap (F0 (s.k[P])))); s.k[BP] = clamp01 (iFB (snap (FB (s.k[BP])))); }
        const float sh = (s.k[AT] - at0) * 4.6f; if (std::abs (sh) > .01f) shiftBands (s.b, sh); float e = 1e-9f; for (int k = 0; k < kBands; ++k) e += s.b[k] * s.b[k]; e = 1 / std::sqrt (e); for (int k = 0; k < kBands; ++k) s.b[k] *= e;
        if (v.clo) cloth (v, p);
        lastX = x; lastY = y; return live;
    }
    // how much of each material: the drum's Simplify bar moves all three pairs, and each has its own on top
    void cloths (Voice& v, const PadState& p, float mod, const float* own = nullptr) const { const float a = (v.pi < kPads ? param[SM0 + v.pi].load (std::memory_order_relaxed) : p.aCl) + mod; v.clo = false; for (int k = 0; k < kCloth; ++k) { v.cl[k] = std::max (-1.f, std::min (1.f, a + p.cl[k] + (own ? own[k] : 0))); if (std::abs (v.cl[k]) < .004f) v.cl[k] = 0; else v.clo = true; } }
    // Simplify and Complicate, as far as they are a matter of numbers. The rest is in trigger, update and voiceBlock
    void cloth (Voice& v, const PadState& p) {
        Sound& s = v.cur; v.raw = s; float* k = s.k, *x = s.x; const auto neg = [&] (int c) { return std::max (0.f, -v.cl[c]); }; const auto pos = [&] (int c) { return std::max (0.f, v.cl[c]); }; const float silk = neg (C_TONE), rust = pos (C_TONE), wool = neg (C_HIT), porc = pos (C_HIT), poly = neg (C_AMOUNT), bark = pos (C_AMOUNT);
        const float dr = bodyShare (s, BK_DRUM) + bodyShare (s, BK_IMPOSSIBLE), fm = bodyShare (s, BK_FM), lo = bodyShare (s, BK_LOOP), ga = bodyShare (s, BK_GATE); float at = k[AT]; const float at1 = at;
        std::memcpy (v.fraw, v.fa + Y_RING, sizeof v.fraw); if (silk > 0) { static const float much[4] = { .95f, .85f, .9f, .5f }; for (int e = 0; e < 4; ++e) if (! (p.byHand >> e & 1)) v.fa[Y_RING + e] *= 1 - much[e] * silk; }
        if (silk > 0) { x[SH] *= 1 - silk; k[W] *= 1 - silk; const float clean = k[MAT] < 2 / 7.f ? 1 / 7.f : 3 / 7.f; k[MAT] = mixf (k[MAT], dr * k[MAT] * .1f + fm * clean, silk); x[BC] *= 1 - silk * (.85f * fm + .75f * lo); x[TC] *= 1 - .6f * silk * (share (s, TX_FOIL) + share (s, TX_GLASS) + share (s, TX_BUBBLES) + share (s, TX_DIGITAL)); }
        if (ga > 0) { k[MAT] = clamp01 (k[MAT] + .45f * rust * ga * (1 - k[MAT])); x[BC] = clamp01 (x[BC] * (1 - ga * (.55f * wool + .3f * silk)) + .35f * porc * ga * (1 - x[BC])); }
        if (rust > 0) { k[W] += .22f * rust * (1 - k[W]); k[MAT] = clamp01 (k[MAT] + rust * (.055f * fm + .3f * lo)); x[BC] = clamp01 (x[BC] + .25f * rust * (fm + lo) * (1 - x[BC])); }
        if (wool > 0) { k[CLICK] *= 1 - .97f * wool; k[CT] *= 1 - wool; k[SMACK] *= 1 - .9f * wool; at *= 1 - .42f * wool; k[AL] = std::max (.02f, k[AL] - .13f * wool); k[TAIL] = std::max (.04f, k[TAIL] - .11f * wool); k[BL] = std::max (.02f, k[BL] - .09f * wool); k[AIR] *= 1 - .3f * wool; x[HB] *= 1 - .7f * wool; }
        if (porc > 0) { k[CT] += .9f * porc * (1 - k[CT]); k[CLICK] += .55f * porc * std::max (0.f, .8f - k[CLICK]); at += .4f * porc * (1 - at); k[TAIL] = std::min (1.f, k[TAIL] + .12f * porc * (1 - k[TAIL])); k[AL] += .05f * porc; }
        if (std::abs (at - at1) > 1e-4f) { shiftBands (s.b, (at - at1) * 4.6f); float e = 1e-9f; for (int i = 0; i < kBands; ++i) e += s.b[i] * s.b[i]; e = 1 / std::sqrt (e); for (int i = 0; i < kBands; ++i) s.b[i] *= e; k[AT] = at; }
        if (poly > 0) { x[TMIX] *= 1 - poly; x[BMIX] *= 1 - poly; k[MB] *= 1 - poly; x[HB] *= 1 - poly; k[BD] *= 1 - .4f * poly; if (share (s, TX_HISS) > .5f) x[TC] *= 1 - poly; }
        if (silk > 0 && lo > 0) { if ((int) x[BK] == BK_LOOP) { x[BK2] = BK_DRUM; x[BMIX] = mixf (x[BMIX], 1, silk); } else x[BMIX] *= 1 - silk; } // echoes that feed each other have no plain tone in them: the drum takes over
        if (bark > 0) { x[HB] += .3f * bark * (1 - x[HB]); x[MV] = std::min (1.f, x[MV] + .4f * bark); x[TC] += .3f * bark * (1 - x[TC]) * share (s, TX_HISS); k[AIR] = std::max (k[AIR], .24f * bark); }
        if (poly + bark > 0) { // the parts against each other, in dB: the strongest pushes the others out, or lifts them up
            const float pw[5] = { 1.4f, 1.2f, 1.3f, 1.2f, 1.2f }; const int id[5] = { BODY, BOOM, AIR, SMACK, CLICK }; const float bg = std::pow (k[BODY], 1.4f) * .5f, bm = std::pow (k[BOOM], 1.2f) * .95f, ag = airGain (k), sm = std::pow (k[SMACK], 1.2f) * .22f;
            float E[5] = { bg * bg * .6f * avgE (TT (k[TAIL])), bm * bm * .5f * avgE (TB (k[BL])), ag * ag * .7f * avgE (TA (k[AL])), sm * sm * avgE (smackLen (s)), 0 }; const float cl = std::pow (k[CLICK], 1.35f) * .6f; E[4] = cl * cl * .14f * (E[0] + E[1] + E[2] + E[3] + 1e-7f); float top = -90, L[5]; for (int i = 0; i < 5; ++i) { L[i] = 10 * std::log10 (E[i] + 1e-9f); top = std::max (top, L[i]); }
            for (int i = 0; i < 5; ++i) { const float d = std::min (45.f, top - L[i]), g = poly > 0 ? -poly * 3.2f * d - poly * poly * std::min (24.f, 6 * d) : d < 44 ? bark * .5f * std::min (22.f, d) : 0; k[id[i]] = std::min (1.1f, k[id[i]] * std::pow (10.f, g / (20 * pw[i]))); } }
    }
    static float harmonic (float lq) { static const float h[9] = { 0, 1, 1.58496f, 2, 2.32193f, 2.58496f, 3, 3.58496f, 4 }; float b = h[0]; for (float q : h) if (std::abs (lq - q) < std::abs (lq - b)) b = q; return b; }
    float lastX = .5f, lastY = .5f, hand = 0; int luck = 0;
    // which kinds of texture and body sound here: the two strongest of each, at equal power
    void blend (Voice& v, const PadState& p) {
        Sound& s = v.cur; float t[kTex] {}, b[kBodies] {}; for (int k = 0; k < kExtra; ++k) { float q = 0; for (int a = 0; a < kAnch; ++a) q += v.w[a] * p.a[a].x[k]; s.x[k] = q; }
        for (int a = 0; a < kAnch; ++a) { const float* x = p.a[a].x; const float w = v.w[a]; t[(int) x[TX]] += w * (1 - x[TMIX]); t[(int) x[TX2]] += w * x[TMIX]; b[(int) x[BK]] += w * (1 - x[BMIX]); b[(int) x[BK2]] += w * x[BMIX]; }
        const auto top2 = [] (const float* q, int n, int& i, int& j) { i = 0; for (int k = 1; k < n; ++k) if (q[k] > q[i]) i = k; j = i ? 0 : 1; for (int k = 0; k < n; ++k) if (k != i && q[k] > q[j]) j = k; const float r = q[j] / (q[i] + q[j] + 1e-9f); return r < .05f ? 0.f : r; }; int i, j;
        const float r = top2 (t, kTex, i, j); s.x[TX] = (float) i; s.x[TX2] = (float) j; s.x[TMIX] = r; const float r2 = top2 (b, kBodies, i, j); s.x[BK] = (float) i; s.x[BK2] = (float) j; s.x[BMIX] = r2;
        s.x[TC] = clamp01 (s.x[TC] + v.tw[9]); s.x[BC] = clamp01 (s.x[BC] + v.tw[10]); if (p.gen > 2) s.x[HB] = clamp01 (s.x[HB] + v.tw[8]);
    }
    static float share (const Sound& s, int kind) { return (s.x[TX] == kind ? 1 - s.x[TMIX] : 0) + (s.x[TX2] == kind ? s.x[TMIX] : 0); }
    static float bodyShare (const Sound& s, int kind) { return (s.x[BK] == kind ? 1 - s.x[BMIX] : 0) + (s.x[BK2] == kind ? s.x[BMIX] : 0); }
    static float smackLen (const Sound& s) { return s.x[SL] > 0 ? .007f * std::exp2 (s.x[SL] * 3.2f) : .026f; }
    static constexpr float kGateAmp = 1.6f, kFmAmp = 1.5f, kLoopAmp = 1.15f, kPlateAmp = 1.05f, kSigAmp = 1.2f;
    static void shiftBands (float* b, float oct) { static const float lf[kBands] = { 0, 1, 2, 3, 4, 4.807f, 5.459f, 5.954f }; float o[kBands * 2]; for (int k = 0; k < kBands; ++k) { const float f = lf[k] - oct; int j = 0; while (j < kBands - 2 && lf[j + 1] < f) ++j; const float t = clamp01 ((f - lf[j]) / (lf[j + 1] - lf[j])); const float edge = f < 0 ? std::exp2 (f * 2) : f > lf[kBands - 1] ? std::exp2 ((lf[kBands - 1] - f) * .5f) : 1; o[k] = mixf (b[j], b[j + 1], t) * edge; o[k + kBands] = mixf (b[j + kBands], b[j + 1 + kBands], t); } std::memcpy (b, o, sizeof o); }

    static float genQ (float mat, float u, float& dec) { // quantile function of an ideal skin, bar or plate
        static const float R[3][12] = { { 1, 1.594f, 2.136f, 2.296f, 2.653f, 2.918f, 3.156f, 3.501f, 3.6f, 3.652f, 4.06f, 4.154f }, { 1, 2.756f, 3.9f, 5.404f, 6.6f, 8.933f, 10.1f, 11.7f, 13.3f, 14.6f, 16, 17.5f }, { 1, 1.34f, 1.83f, 2.41f, 2.92f, 3.47f, 4.15f, 4.86f, 5.6f, 6.5f, 7.6f, 8.9f } };
        const int a = mat < .5f ? 0 : 1; const float t = mat < .5f ? mat * 2 : mat * 2 - 1; float tot = 0, am[12]; for (int i = 0; i < 12; ++i) tot += am[i] = std::pow ((float) (i + 1), -(1.5f - mat * 1.1f)); float c = 0; int i = 0; for (; i < 11; ++i) { c += am[i] / tot; if (c >= u) break; }
        dec = -std::log2 (1 + i * (.6f - .5f * mat)); return mixf (std::log2 (R[a][i]), std::log2 (R[a + 1][i]), t);
    }
    static float airGain (const float* s) { const float a2 = s[AT] * s[AT]; return std::pow (s[AIR], 1.3f) * .62f * (.47f + 1.1f * a2 * a2); }
    static float sq (float x) { return x * x; }
    static float avgE (float tau) { const float T = .04f; return tau * .5f / T * (1 - std::exp (-2 * T / tau)); }

    void trigger (Voice& v, int i, float vel, float semis, int rtI) {
        const PadState& p = pad[i].get(); const auto& g = glob.get(); vel = clamp01 (vel); Rt& r = rt[i]; r.n += 1; const double gap = now - r.last;
        const bool rolling = hostPlaying || seqOn; uint64_t seed = g.rep && rolling ? (uint64_t) (std::llround (beats * 96) * 1315423911ll) ^ ((uint64_t) (i + 1) << 40) ^ ((uint64_t) (int) (semis + 64) << 48) : (count++ * 6364136223846793005ull) ^ (uint64_t) (now * 1e4); v.rng.seed (seed); v.nz.s = v.rng.next(); v.nb.seed (v.rng);
        if (p.choke) for (int k = 0; k < kPads; ++k) if (k != i && voice[k].on && pad[k].get().choke == p.choke) { voice[k].damp = (float) (1 - std::exp (-kBlk * dt / .008)); roll[k].on = false; if (voice[k].back) voice[k].ogk = (float) std::exp (-dt / .004); }
        const bool was = v.on && v.pi == i && (v.semis == semis || &v < voice + kPads); if (v.og < 1 && was) { for (int k = 0; k < kRes; ++k) { v.re[k] *= v.og; v.im[k] *= v.og; } for (auto& x : v.benv) x *= v.og; for (auto& x : v.eMain) x *= v.og; v.eSm *= v.og; v.eCl *= v.og; v.xb *= v.og; v.te *= v.og; if (v.plate.on) v.plate.damp (v.og); if (v.og < .5f) v.loop.on = false; } if (! v.on) { v.ll = v.lr2 = v.dcL = v.dcR = 0; std::memset (v.fs, 0, sizeof v.fs); v.fg = 0; } else if (! was) { v.dcL += v.ll; v.dcR += v.lr2; } v.og = v.ogk = 1;
        const bool bk = p.back > 0; if (bk && was) { v.dcL += v.ll; v.dcR += v.lr2; } if (! was || bk || v.back) { std::memset (v.re, 0, sizeof v.re); std::memset (v.im, 0, sizeof v.im); v.bfade[0] = v.bfade[1] = 0; v.benv[0] = v.benv[1] = 0; for (auto& e : v.eMain) e = 0; for (auto& e : v.ePre) e = 0; v.coef = false; v.xb = 0; v.te = 0; v.fmb.reset(); v.gate.reset(); v.fx.skip.on = false; v.loop.on = v.plate.on = false; if (! was) { for (auto& q : v.tex) { q.kind = -1; q.g = q.gT = 0; } v.fx = DrumFx(); } } if (v.dg < 1) { v.dg = 1; v.loop.on = v.plate.on = false; }
        v.pi = i; v.semis = semis; v.note = -1; v.damp = 0; v.t = 0; cloths (v, p, 0); const float poly = std::max (0.f, -v.cl[C_AMOUNT]), bark = still ? 0 : std::max (0.f, v.cl[C_AMOUNT]); { const float hd = (p.gen > 3 && ! still && i < kPads ? p.hum * std::sqrt (p.ch[0]) : 0) * (1 - poly) + bark * .45f; v.hTail = v.hAt = 0; v.hSm = 1; hand = 0; if (hd > .01f) { const bool left = gap < .24 && ((int) r.n & 1) == 0; const float at = v.rng.bi(); hand = hd * (at * .8f + (left ? -.5f : 0)); v.hTail = hd * (v.rng.bi() * .06f - at * .05f); v.hSm = std::exp2 (hd * (at * .7f + v.rng.bi() * .3f)); v.hAt = hd * at * .07f; if (left) vel *= 1 - .2f * hd; v.semis = semis + hd * v.rng.bi() * .16f; } } v.vel = vel; v.cn = r.n; v.cgap = (float) std::min (gap, 1e4); v.out = p.out; v.fresh = ! was; v.dimT = 1; if (v.fresh) v.dim = 1;
        const float a = v.rng.uni() * 2 * (float) kPi, rad = std::sqrt (v.rng.uni()) * p.sc * (1 - poly); v.jx = std::cos (a) * rad; v.jy = std::sin (a) * rad; float bx, by_; padPos (p, i, r.n, bx, by_); v.sx = spotX; v.sy = spotY; if (v.sx >= 0) { bx = v.sx; by_ = v.sy; } if (p.pathOn) { v.hx = bx; v.hy = by_; }
        const float o = p.ch[0]; for (int k = 0; k < kRes; ++k) { v.jit[k] = still ? 1 : std::max (.1f, 1 + v.rng.bi() * (.5f * o * (1 - poly) + .55f * bark)); v.det[k] = (hash01 (k * 1.7f + 3) * 2 - 1) * o * .0042f * (1 - poly); v.gl[k] = hash01 (k * 3.3f + p.a[0].k[P] * 50) * 2 - 1; }
        v.hOn = hand != 0; if (v.hOn) for (int k = 0; k < p.ns; ++k) v.hj[k] = std::exp2 (hand * 4.5f * (std::min (1.f, k / 20.f) - .3f) + std::abs (hand) * v.rng.bi() * 1.2f); // a hand that lands elsewhere wakes other overtones, not more of them
        v.barAt = (float) std::fmod (beats, 5040.); rollDice (v, seed); resolve (v); const Sound& s = v.cur; r.last = now; r.vel = vel; v.back = 0; v.u = 0; if (i < kPads) lastHit = i; { const float hard = clamp01 (vel); const float dom = std::max (s.k[BODY] > .1f ? TT (s.k[TAIL]) * s.k[BODY] : 0.f, std::max (s.k[AIR] > .1f ? TA (s.k[AL]) * s.k[AIR] : 0.f, s.k[BOOM] > .1f ? TB (s.k[BL]) * s.k[BOOM] * .6f : 0.f)); v.hitLen = std::max (.005f, std::min (.03f, dom * .2f)); v.tc.hard = hard; v.tc.seed = p.seed; v.tc.dt = dt; } update (v, true); pickTextures (v, was && ! bk);
        v.normT = targetNorm (v); if (v.fresh || bk) { v.norm = v.normT; v.bodyG = v.bodyGT; v.boomG = v.boomGT; std::memcpy (v.gb, v.gbT, sizeof v.gb); v.wm = v.wmT; v.wf = v.wfT; v.wl = v.wlT; v.wp = v.wpT; v.wg = v.wgT; v.wk = v.wkT; v.hissG = v.hissT; }
        v.str = std::pow (vel, 1.3f); if (v.on && ! bk) { for (int k = 0; k < kRes; ++k) { v.re[k] *= .86f; v.im[k] *= .86f; } } v.on = p.audible; v.np = 0; const float XX = foldAmt (v), mb = s.k[MB]; v.fx.skip.on = false; if (! bk) stuck (v, p, seed);
        if (bk) { // aim every part at the strike that is still to come
            const double own = std::min (1.6, std::max (.12, std::max (s.k[BOOM] > .03f ? TB (s.k[BL]) * 3. : 0., std::max (s.k[BODY] > .03f ? TT (s.k[TAIL]) * 3. : 0., s.k[AIR] > .03f ? TA (s.k[AL]) * 3. : 0.)))); double T = p.backLen > 0 ? kBackBeats[p.backLen] * 60 / bpm : own; if (i < kPads && roll[i].on) T = std::min (T, roll[i].gap * .97); v.back = p.back; v.u = std::max (.012, std::min (4., T)); v.coef = false; strike (v, v.str, 1); update (v, true); std::memcpy (v.gb, v.gbT, sizeof v.gb); v.te = v.teT;
            if (i == g.dpad && i < kPads && p.back == 1) duckAt = std::max (duckAt, .35f + .65f * vel); report (v, rtI, vel, p, bx, by_); if (! p.audible) v.on = false; return;
        }
        if (mb > .05f) { const float j = o * .0022f; for (int k = 0; k < 3; ++k) pend (v, (float) (k * .0115f + (k && ! still ? v.rng.bi() * j : 0)), mb, 1); pend (v, .0345f + (still ? 0 : v.rng.bi() * j), mb, 2); }
        strike (v, v.str, 1 - (mb > .05f ? mb : 0)); if (bark > .05f) for (int k = 0; k < 1 + (int) (bark * 2.4f); ++k) pend (v, .007f + .03f * (k + 1) * v.rng.uni(), bark * (.1f + .22f * v.rng.uni()), 3); if (p.gen > 2) { airLevels (v); v.te = std::max (v.te, v.teT); if (v.fresh) std::memcpy (v.gb, v.gbT, sizeof v.gb); } if (XX > .3f) for (int k = 0; k < 3; ++k) pend (v, .05f + v.rng.uni() * .16f, (XX - .25f) * .8f * (v.rng.uni() * .7f + .3f), 3);
        if (i == g.dpad && i < kPads) { duckAt = std::max (duckAt, .35f + .65f * vel); }
        if (i < kPads || true) report (v, rtI, vel, p, bx, by_);
        if (! p.audible) v.on = false;
    }
    void stuck (Voice& v, const PadState& p, uint64_t seed) { if (v.skip > .003f) v.fx.skip.start (skipBuf.data() + (size_t) (&v - voice) * Skip::kCap * 2, p.skip == 2 ? seed ^ 0x5bd1e995u : (uint64_t) (p.seed * 1e6) + 5); } // only Shuffle differs from hit to hit
    void pend (Voice& v, float sec, float amp, int kind) { if (v.np < 12) v.pend[v.np++] = { std::max (0, (int) (sec * sr)), amp, kind }; }
    float foldAmt (const Voice& v) const { const float a = clamp01 (pad[v.pi].get().ch[2] * .8f + v.cur.k[W] * .7f); return v.cl[C_TONE] < 0 ? a * (1 + .95f * v.cl[C_TONE]) : a; }
    void report (Voice& v, int i, float vel, const PadState& p, float bx, float by_) {
        const int w = hw.load(), nx = (w + 1) % kHq; if (nx == hr.load (std::memory_order_acquire)) return; HitInfo& h = hq[w]; h.pad = v.pi == kPads ? -1 : i; h.vel = vel; h.x = lastX; h.y = lastY; h.n = v.cn; h.semis = v.pi < kPads && &v >= voice + kKeyVoice ? v.semis + 1000 : 0; h.flt = v.flt; h.res = v.res; std::memcpy (h.fx, v.fa, sizeof h.fx); h.fromX = p.pathOn ? bx : -1; h.fromY = by_; h.s = v.clo ? v.raw : v.cur; std::memcpy (h.cl, v.cl, sizeof h.cl); h.skip = v.skip; h.moved = v.dm; if (v.dm) std::memcpy (h.deep, v.dpm, sizeof h.deep); if (v.clo) std::memcpy (h.fx + Y_RING, v.fraw, sizeof v.fraw); for (int k = 0; k < kModes * 3; ++k) { float t = 0; for (int a = 0; a < kAnch; ++a) t += v.w[a] * p.a[a].m[k]; h.s.m[k] = t; }
        const auto& s = v.cur.k; h.dur = std::min (2.6f, std::max (.12f, std::max (s[BOOM] > .03f ? TB (s[BL]) * 4.5f : 0, std::max (s[BODY] > .03f ? TT (s[TAIL]) * 5 : 0, s[AIR] > .03f ? TA (s[AL]) * 5 : 0)))); hw.store (nx, std::memory_order_release);
    }

    // Energy enters the voice here. The body keeps whatever it was still doing, so rolls build up on their own.
    void strike (Voice& v, float str, float air, bool low = true) {
        const PadState& p = pad[v.pi].get(); const auto& s = v.cur.k; const float e = p.ch[1]; float at = 0; for (int a = 0; a < kAnch; ++a) at += v.w[a] * p.atot[a];
        // Hertzian contact: a harder hit is a shorter contact, which reaches higher modes
        const float hard = clamp01 (std::pow (std::max (.02f, str), 1 / 1.3f)), Tc = .0009f * std::exp2 ((.6f - s[CT]) * 1.3f) * std::pow (hard / .8f, -.9f), Tr = .0009f * std::exp2 ((.6f - s[CT]) * 1.3f); float E = 0;
        const auto amp = [&] (int k) { const float f = v.sg[k], lo = (1 + (f * Tr) * (f * Tr) * 2.5f) / (1 + (f * Tc) * (f * Tc) * 2.5f), up = sstep (.05f, .45f, v.lqv[k]); return at * p.mass[k] * mixf (1.15f, 1 - .82f * e, up) * v.jit[k] * std::sqrt (lo); }; float hg = 1; if (v.hOn) { float a = 1e-12f, b = 1e-12f; for (int k = 0; k < v.nr; ++k) { const float q = amp (k) * std::sqrt (avgE ((float) (dt * 1.442695) / std::max (1e-9f, -v.lr[k]))), h = q * v.hj[k]; a += q * q; b += h * h; } hg = std::sqrt (a / b); }
        for (int k = 0; k < v.nr; ++k) { float a = amp (k) * (v.hOn ? v.hj[k] * hg : 1); if (v.clo) a *= v.gk[k]; if (v.back) v.ra[k] = a * str; else v.re[k] += a * str; E += a * a; }
        if (v.clo && low) { v.chk.strike (p.seed, v.back ? 0 : hard, (float) sr); v.stc.strike (p.seed); if (v.cl[C_TONE] > 0 && ! v.rat.on) v.rat.start (p.seed, v.rng, (float) sr); } if (low && v.wgT > 0) v.sig.strike (v.rng);
        const float dm = dense (v); if (dm > .01f) for (int k = kD0; k < kD0 + kDense; ++k) { const float f = v.sg[k], lo = (1 + (f * Tr) * (f * Tr) * 2) / (1 + (f * Tc) * (f * Tc) * 2), a = dm * .34f * v.jit[k] * std::sqrt (lo) * std::pow (std::max (1.f, f / 900.f), -.25f), ph = hash01 (k * 7.1f) * 6.2831853f; if (v.back) v.ra[k] = a * str * .3f; else v.re[k] += a * str * .55f * std::cos (ph) * .8f; }
        v.e0 = std::max (1e-6f, E); for (auto& q : v.tex) if (q.kind >= 0 && q.gT > 0) q.strike (v.tc, str); if (v.back) { v.xTop = str; const float hs = hard / .85f, nb = std::pow (std::max (.02f, str), .92f); v.rstr = str; v.bs ^= 1; v.bph[v.bs] = 0; v.bfade[v.bs] = 1; v.bfade[v.bs ^ 1] = 0; for (int k = 0; k < kBands; ++k) v.rn[k] = nb * std::pow (hs, .16f * (k - 2)); v.rsm = str * std::pow (hs, .3f); v.rcl = str * std::pow (hs, .6f); v.chPh = 0; v.chF = 0; return; }
        v.xb = std::max (v.xb * .86f, str); v.xTop = v.xb; if (v.wlT > 0) { openLoop (v); v.loop.strike (str); } if (v.wpT > 0) { openPlate (v); auto c = PadState::plateCtl (v.cur, p.seed, hard, v.semis); v.plate.strike (c, str, (float) sr); }
        if (low) { const int b = v.bs ^= 1; v.bph[b] = 0; v.benv[b] = str; v.bt[b] = 0; v.bfade[b] = 1; v.bfade[b ^ 1] = std::min (v.bfade[b ^ 1], .999f); }
        const float na = std::pow (std::max (.02f, str), .92f), hs = hard / .85f, thin = p.gen > 3 ? sstep (.4f, .75f, s[AT]) * sstep (.12f, .45f, s[AIR] - .45f * s[BODY]) * (.45f + .55f * p.ch[0]) : 0; float same = 1;
        if (thin > .01f) { float a = 1e-9f, b = 1e-9f; for (int k = 0; k < kBands; ++k) { const float g = v.cur.b[k] * std::pow (hs, .16f * (k - 2)), h = g * std::pow (hs, .42f * thin * (k - 2)); a += g * g; b += h * h; } same = std::sqrt (a / b); } v.alk = std::pow (hs, .55f * thin); v.dimT = std::min (1.f, std::pow (hs, .85f * thin * (1 - .65f * share (v.cur, TX_HISS)))); if (v.fresh) { v.dim = v.dimT; v.dl_[0] = v.dl_[1] = 0; } // a harder hat is brighter and rings longer, at the loudness it had
        for (int k = 0; k < kBands; ++k) { const float tilt = std::pow (hs, (.16f + .42f * thin) * (k - 2)) * same; v.eMain[k] = std::max (v.eMain[k] * .5f, na * air * tilt); }
        v.eSm = std::max (v.eSm, str * std::pow (hard / .85f, .3f)); v.eCl = str * std::pow (hard / .85f, .6f); v.chPh = 0; v.chF = 1; if (v.hSm != 1) v.eSm *= v.hSm; if (p.gen > 3) stick (v, v.eCl * std::sqrt (v.hSm));
    }
    // the click: a stick or a beater touching the drum. It is added after the level is set, so it is as clear on a hat as on a kick, and it keeps away from where the drum itself is loud
    void stick (Voice& v, float amp) { v.ck[1] += amp; v.ck[3] += amp * .7f; v.ckA = std::max (v.ckA, amp); v.ckOn = true; }
    void click (Voice& v, float* L, float* R, int n) {
        const auto& s = v.cur.k; const float thin = sstep (.35f, .8f, s[AT]) * sstep (.1f, .5f, s[AIR] - .4f * s[BODY]), lean = std::max (thin, clamp01 (std::log2 (F0 (s[P]) / 110) / 2.2f)), g = std::pow (s[CLICK], 1.35f) * mixf (.55f, 1.05f, lean), f = 1050 * std::exp2 (s[CT] * 2.5f) * std::exp2 (-1.1f * thin) * (1 + .1f * std::exp (-(float) v.t / .002f)), nyq = (float) (sr * .45);
        const float d1 = (float) std::exp (-dt / (.0065f * std::exp2 (-1.8f * s[CT]))), d2 = (float) std::exp (-dt / (.0035f * std::exp2 (-1.6f * s[CT]))), dn = (float) std::exp (-dt / .0008f), nz = .25f + .55f * s[CT]; float s1, c1, s2, c2; fsincos (std::min (nyq, f) * (float) (2 * kPi * dt), s1, c1); fsincos (std::min (nyq, f * 2.63f) * (float) (2 * kPi * dt), s2, c2); c1 *= d1; s1 *= d1; c2 *= d2; s2 *= d2;
        const float kl = 1 - (float) std::exp (-2 * kPi * (4500 + 4500 * s[CT]) * dt); float a = v.ck[0], b = v.ck[1], c = v.ck[2], d = v.ck[3], e = v.ckA, lp = v.cx2, hp = v.cx3; for (int j = 0; j < n; ++j) { const float a1 = a * c1 + b * s1, b1 = b * c1 - a * s1, c0 = c * c2 + d * s2, d0 = d * c2 - c * s2; a = a1; b = b1; c = c0; d = d0; const float w = lp + (v.nz() - lp) * kl, h = w - lp; lp = w; hp += (h - hp) * .5f; const float y = (a + c * .6f + hp * 2 * e * nz) * g; e *= dn; L[j] += y; R[j] += y; } v.ck[0] = a; v.ck[1] = b; v.ck[2] = c; v.ck[3] = d; v.ckA = e; v.cx2 = lp; v.cx3 = hp; if (std::abs (a) + std::abs (b) + std::abs (c) + std::abs (d) + e < 1e-5f) { v.ckOn = false; for (auto& q : v.ck) q = 0; v.ckA = 0; }
    }
    void openLoop (Voice& v) { if (! v.loop.on) v.loop.reset (loopBuf.data() + (size_t) (&v - voice) * Loop::K * Loop::kLen, v.rng, PadState::loopCtl (v.cur, pad[v.pi].get().seed, 1, v.semis), (float) sr); }
    void openPlate (Voice& v) { if (! v.plate.on) v.plate.reset (PadState::plateCtl (v.cur, pad[v.pi].get().seed, 1, v.semis), (float) sr); }
    // keeps the textures that still belong, and starts the ones the map has moved to in a free place
    void pickTextures (Voice& v, bool ringing) {
        const auto& x = v.cur.x; const int want[2] = { (int) x[TX], x[TMIX] > 0 ? (int) x[TX2] : -1 }; const float g[2] = { std::sqrt (1 - x[TMIX]), std::sqrt (x[TMIX]) }; for (auto& q : v.tex) q.gT = 0; v.hissT = 0;
        for (int w = 0; w < 2; ++w) { if (want[w] < 0) continue; if (want[w] == TX_HISS) { v.hissT = g[w]; continue; } Texture* t = nullptr; for (auto& q : v.tex) if (q.kind == want[w]) t = &q; if (! t) for (auto& q : v.tex) if (! t && (q.kind < 0 || ((q.g < .01f || ! ringing) && q.kind != want[0] && q.kind != want[1]))) { t = &q; q.start (want[w], v.tc, v.rng); q.g = 0; } if (t) { t->gT = g[w]; if (! ringing) t->g = g[w]; } }
        if (! ringing) v.hissG = v.hissT;
    }
    // where the noise wants to be: per band for the hiss, one level for the other textures
    void airLevels (Voice& v) {
        const auto& s = v.cur.k; const float XX = foldAmt (v), t = (float) (v.back ? v.u : v.t), ag = airGain (s), am = XX > .35f && t > .02f ? 1 + XX * .6f * std::sin (t * 6.2831853f * (9 + 40 * s[AT])) : 1; float e = 0;
        for (int k = 0; k < kBands; ++k) { const float a = ag * am * (v.eMain[k] + v.ePre[k]); v.gbT[k] = a * s_b (v, k) * v.flut[k] * v.wob[1]; e += a * a * v.cur.b[k] * v.cur.b[k]; } v.teT = std::sqrt (e) * v.wob[1];
        if (v.back) { float q = 0; for (int k = 0; k < kBands; ++k) q += v.rn[k] * v.rn[k] * v.cur.b[k] * v.cur.b[k]; v.teTop = ag * std::sqrt (q); } else v.teTop = std::max (v.teT, v.t < .001 ? v.teT : v.teTop); }
    float dense (const Voice& v) const { const float rust = std::max (0.f, v.cl[C_TONE]); return (rust > 0 ? rust * .22f * std::pow (v.cur.k[BODY], .5f) : 0) + (1 - std::min (1.f, v.cur.x[SH] * 4)) * sstep (.55f, .95f, v.cur.k[MAT]) * clamp01 (v.cur.k[AIR] * 1.3f + .04f) * std::pow (v.cur.k[BODY], .5f); }

    // Slow-moving values: resonator tuning, gains, filters. Runs every 32 samples.
    void update (Voice& v, bool force) {
        const PadState& p = pad[v.pi].get(); const auto& s = v.cur.k; const float o = p.ch[0], e = p.ch[1], XX = foldAmt (v); const float t = (float) (v.back ? v.u : v.t);
        float E = 0; for (int k = 0; k < v.nr; ++k) E += v.re[k] * v.re[k] + v.im[k] * v.im[k]; const float en = std::min (2.2f, E / v.e0), key = std::exp2 ((v.semis + bendOf (v)) / 12);
        v.hb = v.cur.x[HB]; const float bend = 1 + (.055f * o * (1 - .8f * s[MAT]) + v.hb * .16f * (1 - .5f * s[MAT])) * en + s[BD] * e * .3f * std::exp (-t / .03f) + .02f * (1 - s[MAT]) * en, f0 = F0 (s[P]) * key * bend, tail = TT (s[TAIL]) * (v.semis > 0 ? std::exp2 (-v.semis / 40) : 1), glide = XX * .45f * (1 - std::exp (-t / .16f));
        const float sig[8 + kCloth] = { f0, tail, glide * 40 + XX, v.w[0] + v.w[1] * 3, v.w[2] + v.w[3] * 3, s[MAT], (float) p.ns, p.mass[0], v.cl[0], v.cl[1], v.cl[2] }; bool ch = force || ! v.coef; for (int k = 0; k < 8 + kCloth; ++k) if (std::abs (sig[k] - v.lastSig[k]) > 5e-4f * (std::abs (sig[k]) + .01f)) ch = true;
        if (ch) {
            std::memcpy (v.lastSig, sig, sizeof sig); v.coef = true; const int n = p.ns; if (n < v.nr) for (int k = n; k < v.nr; ++k) v.re[k] = v.im[k] = 0; v.nr = n; const float w1 = (float) (2 * kPi * dt), nyq = (float) (sr * .46), r1 = (float) (-dt * 1.442695), st = 1 + XX * .3f; const float dMat = v.cur.x[BK] == BK_IMPOSSIBLE ? 0 : std::min (1.f, std::abs (v.tw[6]) * 1.7f);
            float lq[kSeg], ld[kSeg]; for (int k = 0; k < n; ++k) lq[k] = v.w[0] * p.q[0][k] + v.w[1] * p.q[1][k] + v.w[2] * p.q[2][k] + v.w[3] * p.q[3][k] + v.w[4] * p.q[4][k]; for (int k = 0; k < n; ++k) ld[k] = v.w[0] * p.dl[0][k] + v.w[1] * p.dl[1][k] + v.w[2] * p.dl[2][k] + v.w[3] * p.dl[3][k] + v.w[4] * p.dl[4][k];
            if (dMat > .01f) for (int k = 0; k < n; ++k) { float d; const float g = genQ (s[MAT], p.mid[k], d); lq[k] = mixf (lq[k], g, dMat); ld[k] = mixf (ld[k], d, dMat); } if (v.clo) overtones (v, p, lq, ld, n); std::memcpy (v.lqv, lq, sizeof lq);
            for (int k = 0; k < n; ++k) { const float f = f0 * fexp2 (lq[k] * st + v.det[k] * 1.4427f) * (1 + glide * v.gl[k]); v.sg[k] = f; }
            for (int k = 0; k < n; ++k) { const float f = std::min (v.sg[k], nyq); v.lr[k] = r1 / (tail * fexp2 (ld[k])); const float r = fexp2 (v.back ? -v.lr[k] : v.lr[k]); float sn, cs; fsincos (f * w1, sn, cs); const float g = r / std::sqrt (sn * sn + cs * cs); v.c[k] = g * cs; v.s[k] = g * sn; }
            for (int k = 0; k < n; ++k) if (v.sg[k] >= nyq) { v.c[k] = v.s[k] = 0; v.re[k] = v.im[k] = 0; }
            const bool dn = dense (v) > .01f; v.nd = dn ? kDense : 0; if (dn) { const float lo = std::max (300.f, f0 * 2.1f), hi = std::min (17000.f, nyq); for (int j = 0; j < kDense; ++j) { const int k = kD0 + j; const float f = lo + (hi - lo) * (j + hash01 (j * 2.3f + 1)) / kDense; v.lr[k] = r1 / (tail * 1.1f * std::pow (f / lo, -.42f)); const float r = fexp2 (v.back ? -v.lr[k] : v.lr[k]); v.sg[k] = f; float sn, cs; fsincos (f * w1, sn, cs); const float g = r / std::sqrt (sn * sn + cs * cs); v.c[k] = g * cs; v.s[k] = g * sn; } }
        }
        // metal: low modes hand energy to the plate cluster at random phase, which is what makes gongs and crashes bloom
        if (v.back) { // set every part to where it is, u seconds before its strike
            const float n = (float) (v.u / dt), al = TA (s[AL]); const auto grow = [&] (int a, int b) { for (int k = a; k < b; ++k) { const float m = v.ra[k] * fexp2 (std::max (-60.f, v.lr[k] * n)), q = v.re[k] * v.re[k] + v.im[k] * v.im[k]; if (m < 1e-7f || (v.c[k] == 0 && v.s[k] == 0)) v.re[k] = v.im[k] = 0; else if (q < 1e-16f) { v.re[k] = m; v.im[k] = 0; } else { const float g = m / std::sqrt (q); v.re[k] *= g; v.im[k] *= g; } } }; grow (0, v.nr); if (v.nd) grow (kD0, kD0 + kDense);
            v.benv[v.bs] = v.rstr * std::exp (-v.u / TB (s[BL])); v.bt[v.bs] = v.u; for (int k = 0; k < kBands; ++k) { v.eMain[k] = v.rn[k] * std::exp (-(float) v.u / (al * std::max (.05f, v.cur.b[k + kBands]))); v.ePre[k] = 0; } v.eSm = v.rsm * (float) std::exp (-v.u / v.smT); v.eCl = v.rcl * (float) std::exp (-v.u / (.0014 + .003 * (1 - s[CT]))); v.xb = v.rstr * (float) std::exp (-v.u / tail);
        }
        if (v.nd && en > .002f && ! v.back) { const float k1 = dense (v) * std::min (1.4f, std::sqrt (en) * v.str) * .016f * (.3f + .7f * std::min (1.f, t / .02f)); for (int k = kD0; k < kD0 + kDense; ++k) { v.re[k] += v.rng.bi() * k1; v.im[k] += v.rng.bi() * k1; } }
        { const float bark = std::max (0.f, v.cl[C_AMOUNT]); for (int k = 0; k < 2; ++k) v.wob[k] = bark > 0 ? std::exp (bark * .3f * v.dw[k].step (k ? 26.f : 15.f, (float) (kBlk * dt), v.rng)) : 1; } v.bodyGT = std::pow (s[BODY], 1.4f) * .5f; v.boomGT = std::pow (s[BOOM], 1.2f) * .95f; if (v.clo) v.bodyGT *= v.wob[0]; const float al = TA (s[AL]);
        { // the hiss flutters: all bands together, and each a little on its own
            const float q = share (v.cur, TX_HISS) > 0 ? v.cur.x[TC] : 0; if (q > .01f) { const float sec = (float) (kBlk * dt), c = v.fl[kBands].step (55, sec, v.rng); for (int k = 0; k < kBands; ++k) v.flut[k] = std::exp (q * (.42f * c + .26f * v.fl[k].step (40 + 12.f * k, sec, v.rng)) - q * q * .12f); } else for (auto& x : v.flut) x = 1; }
        airLevels (v); for (int k = 0; k < kBands; ++k) { if (! v.back) v.eMain[k] *= std::exp ((float) (-kBlk * dt) / (al * v.alk * std::max (.05f, v.cur.b[k + kBands]))); v.ePre[k] *= std::exp ((float) (-kBlk * dt) / .0032f); }
        v.drv = 1 + s[SMACK] * 1.8f + XX * 1.2f; v.foldA = XX * .5f; v.amod = o * .45f * sstep (.15f, .5f, s[BODY]) * sstep (.2f, .6f, s[AIR]); v.link = (.2f + .4f * o) * sstep (.15f, .5f, s[BODY]);
        { const auto& x = v.cur; v.tc.at = s[AT]; v.tc.ch = x.x[TC]; v.tc.mv = x.x[MV]; v.tc.hz = F0 (s[P]) * key; v.smT = smackLen (x); const float d = bodyShare (x, BK_DRUM) + bodyShare (x, BK_IMPOSSIBLE), sh = std::min (1.f, x.x[SH] * 4) * d; v.wmT = std::sqrt (d) * (1 - .45f * sh); v.wpT = sh > .02f ? std::sqrt (sh) : 0; v.wfT = std::sqrt (bodyShare (x, BK_FM)); v.wlT = std::sqrt (bodyShare (x, BK_LOOP)); v.wgT = std::sqrt (bodyShare (x, BK_SIGNAL)); v.wkT = std::sqrt (bodyShare (x, BK_GATE)); if (v.t > 0) pickTextures (v, true); }
        const float lvl = v.alv == 0 ? (v.pi < kPads ? param[v.pi * kPP + LVL].load (std::memory_order_relaxed) : .8f) : clamp01 ((v.pi < kPads ? param[v.pi * kPP + LVL].load (std::memory_order_relaxed) : .8f) + v.alv), pn = clamp01 ((v.pi < kPads ? param[v.pi * kPP + PAN].load (std::memory_order_relaxed) : .5f) + v.apn), g = std::pow (lvl, 1.5f); v.ws = v.fa[Y_WIDTH] * 2; v.gL = g * std::cos (pn * 1.5707963f) * 1.4142f; v.gR = g * std::sin (pn * 1.5707963f) * 1.4142f;
    }
    // what the materials do to the overtones: where they are, how loud, how long
    void overtones (Voice& v, const PadState& p, float* lq, float* ld, int n) const {
        const float t = v.cl[C_TONE], h = v.cl[C_HIT], silk = std::max (0.f, -t), rust = std::max (0.f, t), wool = std::max (0.f, -h), porc = std::max (0.f, h), poly = std::max (0.f, -v.cl[C_AMOUNT]);
        if (silk > 0) { const float q = std::pow (silk, .75f); for (int k = 0; k < n; ++k) lq[k] = mixf (lq[k], harmonic (lq[k]), q); }
        if (rust > 0) for (int k = 0; k < n; ++k) lq[k] += rust * ((hash01 (std::floor (p.mid[k] * 11) * 3.1f + p.seed * 7) - .5f) * .34f * std::min (1.f, .1f + std::max (0.f, lq[k]) * 1.4f) + (hash01 (k * 1.9f + p.seed * 3) - .5f) * .03f);
        for (int k = 0; k < n; ++k) { const float l = std::max (0.f, std::min (4.2f, lq[k])); v.gk[k] = std::exp2 (l * (.8f * porc - 1.5f * wool - .55f * silk - 1.1f * poly)); ld[k] += l * (.28f * porc - .5f * wool); }
        if (poly > 0) { float g[kSeg], top = 1e-9f; for (int a = 0; a < n;) { int b = a; float m = 0; while (b < n && std::abs (lq[b] - lq[a]) < .012f) m += p.mass[b++]; for (int k = a; k < b; ++k) g[k] = m; top = std::max (top, m); a = b; } for (int k = 0; k < n; ++k) v.gk[k] *= std::pow (g[k] / top + 1e-6f, 1.9f * poly); }
        std::memcpy (v.dlv, ld, sizeof (float) * (size_t) n);
    }
    float bendOf (const Voice& v) const { return glob.get().keys >= 0 && &v < voice + kPads ? 0 : bendS; } // in Keys mode only the notes bend
    float s_b (const Voice& v, int k) const { return v.cur.b[k] * bnorm[k]; }
    // Loudness is predicted from the envelopes, so turning a knob changes tone and not volume
    float targetNorm (const Voice& v) const {
        const PadState& p = pad[v.pi].get(); const auto& s = v.cur.k; const float e = p.ch[1], bg = std::pow (s[BODY], 1.4f) * .5f, tail = TT (s[TAIL]); float at = 0; for (int a = 0; a < kAnch; ++a) at += v.w[a] * p.atot[a]; float E = 0;
        for (int k = 0; k < v.nr; ++k) { float ld = 0; for (int a = 0; a < kAnch; ++a) ld += v.w[a] * p.dl[a][k]; if (v.clo) ld = v.dlv[k]; const float a = (v.clo ? v.gk[k] : 1) * at * p.mass[k] * mixf (1.15f, 1 - .82f * e, sstep (.05f, .45f, v.lqv[k])) * bg; E += a * a * avgE (tail * std::exp2 (ld)); } // segments of one partial add in phase
        E *= .5f * coherence (p, v) * v.wmT * v.wmT; { const float a = v.wfT * kFmAmp * bg, l = v.wlT * kLoopAmp * bg, q = v.wpT * kPlateAmp * bg; E += a * a * .5f * avgE (tail) + (l * l + q * q) * .72f; if (v.wgT > 0) { const float g = v.wgT * kSigAmp * bg; E += g * g * .5f * std::min (1.f, tail * 26); } if (v.wkT > 0) { const float g = v.wkT * kGateAmp * bg; E += g * g * .5f * avgE (tail * .8f); } } const float dm = dense (v) * v.wmT; E += dm * dm * .02f * bg * bg * avgE (tail * .7f) * kDense * .5f;
        const float bm = std::pow (s[BOOM], 1.2f) * .95f; E += bm * bm * .5f * avgE (TB (s[BL])); const float ag = airGain (s); const auto& x = v.cur.x; const float fill = (1 - x[TMIX]) * sq (Texture::fill ((int) x[TX], x[TC])) + x[TMIX] * sq (Texture::fill ((int) x[TX2], x[TC])); for (int k = 0; k < kBands; ++k) { const float l = ag * v.cur.b[k]; E += l * l * fill * avgE (TA (s[AL]) * std::max (.05f, v.cur.b[k + kBands])); }
        const float sm = std::pow (s[SMACK], 1.2f) * .22f; E += sm * sm * avgE (smackLen (v.cur)); const float cl = std::pow (s[CLICK], 1.2f) * (p.gen > 3 ? .08f : .3f); E += cl * cl * avgE (.002f);
        const float dr = 1 + s[SMACK] * 1.8f + foldAmt (v) * 1.2f, r = std::sqrt (E) * dr, y = r / std::sqrt (1 + 1.5f * r * r); const float busy = v.clo ? std::exp (-.18f * std::max (0.f, v.cl[C_TONE]) - .13f * std::max (0.f, v.cl[C_HIT])) : 1; return busy * std::min (3.2f, .45f * (1 + .6f * s[BOOM]) / (y + 1e-4f)); // busy: brighter sounds louder
    }
    float coherence (const PadState& p, const Voice& v) const { // how much adjacent segments share a frequency
        float a = 0, b = 1e-9f, run = 0, last = -99; for (int k = 0; k < v.nr; ++k) { const float q = v.lqv[k]; if (q - last < .008f) run += p.mass[k]; else { a += run * run; run = p.mass[k]; } last = q; b += p.mass[k] * p.mass[k]; } a += run * run; return a / b;
    }

    void render (float* const* out, int numOuts, int pos, int n) {
        float bus[2][kBlk] {}; std::memset (roomIn, 0, sizeof roomIn); const auto send = [&] (int i) { const float a = i < kPads ? 2 * clamp01 (voice[i].on ? voice[i].fa[Y_SPACE] : param[FY0 + i * kFy + Y_SPACE].load (std::memory_order_relaxed)) : 1; return a * std::sqrt (a) * .5f; }; if (phase == 0) motion(); const float duckP = clamp01 (param[G_DUCK].load (std::memory_order_relaxed) + kitAdd[3]); float duck[kBlk];
        { const float at = (float) (1 - std::exp (-dt / .0012)), rl = (float) std::exp (-dt / .13), hold = (float) std::exp (-dt / .02); for (int j = 0; j < n; ++j) { duckEnv += duckAt > duckEnv ? (duckAt - duckEnv) * at : 0; duckEnv *= duckAt > .02f ? 1 : rl; duckAt *= hold; duck[j] = 1 - duckP * .92f * std::min (1.f, duckEnv); } }
        const int dp = glob.get().dpad; const bool shared = glob.get().shared;
        for (int i = 0; i < kPads; ++i) { auto& a = amb[i]; if (! voice[i].on) { a.rm = clamp01 (param[RM0 + i].load (std::memory_order_relaxed)); a.sp = clamp01 (param[SP0 + i].load (std::memory_order_relaxed)); } if (a.any) { std::memset (a.in, 0, sizeof a.in); a.any = false; } }
        if (phase == 0) { const float k = (float) (1 - std::exp (-kBlk * dt / .012)), kr = (float) (1 - std::exp (-kBlk * dt / .06)); for (int i = 0; i < kPads; ++i) { pressS[i] += (pressT[i] - pressS[i]) * (pressT[i] > pressS[i] ? k : kr); pressNow[i].store (pressS[i], std::memory_order_relaxed); } bendS += (bendT * glob.get().bendRange - bendS) * (float) (1 - std::exp (-kBlk * dt / .004)); }
        for (int i = 0; i < kPads; ++i) if (! voice[i].on) echoAmt[i] = param[FX0 + i * kFx + F_ECHO].load (std::memory_order_relaxed);
        std::memset (echoIn, 0, sizeof echoIn);
        for (int vi = 0; vi < kVoices; ++vi) { Voice& v = voice[vi]; if (! v.on) { if (vi < kPads) meter[vi].store (meter[vi].load (std::memory_order_relaxed) * .97f, std::memory_order_relaxed); continue; }
            if (phase == 0 && v.t > 0) { resolve (v); update (v, false); } float L[kBlk], R[kBlk]; voiceBlock (v, L, R, n); if (broken (L, n) || broken (R, n)) { v = Voice(); continue; }
            const int o = v.out < numOuts && out[v.out * 2] != nullptr ? v.out : 0; const bool dk = v.pi != dp && duckP > .001f; float pk = 0; if (! dry && v.pi < kPads) { echoOut[v.pi] = o; echoDk[v.pi] = dk; if (echoAmt[v.pi] > .002f) { float* e = echoIn[v.pi]; for (int j = 0; j < n; ++j) e[j] += L[j] + R[j]; if (! echo[v.pi].on) { echo[v.pi].on = true; echo[v.pi].T = 0; } echo[v.pi].env = 1; } } if (! dry && v.pi < kPads) { auto& a = amb[v.pi]; if (vi < kPads) { a.rm = v.rm; a.sp = v.spr; a.dk = dk; } a.out = o; if (a.rm > .002f || a.sp > .002f || a.dry < .999f) { a.any = true; const float to = std::min (1.f, 2 - 2 * a.rm) * std::min (1.f, 2 - 2 * a.sp), st = (to - a.dry) / kBlk; float g = a.dry; for (int j = 0; j < n; ++j) { a.in[0][j] += L[j]; a.in[1][j] += R[j]; g += st; L[j] *= g; R[j] *= g; } if (vi < kPads) a.dry = g; } } if (dk) for (int j = 0; j < n; ++j) { L[j] *= duck[j]; R[j] *= duck[j]; } for (int j = 0; j < n; ++j) pk = std::max (pk, std::abs (L[j]) + std::abs (R[j]));
            { const float g = shared ? send (v.pi) : o == 0 ? .5f : 0; if (g > 0) for (int j = 0; j < n; ++j) roomIn[j] += (L[j] + R[j]) * g; }
            if (o == 0) for (int j = 0; j < n; ++j) { bus[0][j] += L[j]; bus[1][j] += R[j]; } else for (int j = 0; j < n; ++j) { out[o * 2][pos + j] += L[j]; out[o * 2 + 1][pos + j] += R[j]; }
            v.level = std::max (pk, v.level * .98f); if (v.pi < kPads) { auto& m = meter[v.pi]; m.store (std::max (pk * .5f, m.load (std::memory_order_relaxed) * .985f), std::memory_order_relaxed); } if ((v.t > .05 && v.level < 2e-5f && v.te < 1e-5f && v.np == 0 && ! v.back && ! (v.cl[C_AMOUNT] < -.45f && v.stc.more > 0 && v.t < 1) && ! v.fx.skip.busy()) || v.og < 1e-4f) { v.on = false; v.og = v.ogk = 1; if (! v.back) v.coef = false; v.back = 0; } }
        if (! dry) for (int i = 0; i < kPads; ++i) if (echo[i].on) { const int o = echoOut[i] < numOuts && out[echoOut[i] * 2] != nullptr ? echoOut[i] : 0; runEcho (i, o ? out[o * 2] + pos : bus[0], o ? out[o * 2 + 1] + pos : bus[1], echoDk[i] ? duck : nullptr, n, shared ? send (i) : 0); }
        if (! dry) for (int i = 0; i < kPads; ++i) ambience (i, out, numOuts, pos, bus, duck, n);
        if (! dry && (broken (bus[0], n) || broken (bus[1], n) || broken (roomIn, n))) { std::memset (bus, 0, sizeof bus); std::memset (roomIn, 0, sizeof roomIn); for (auto& e : echo) { e.on = true; e.clear(); } for (auto& a : amb) a.room.on = a.spring.on = true; clearMaster(); }
        if (! dry) master (bus, n); float pl = 0, pr = 0; for (int j = 0; j < n; ++j) { out[0][pos + j] += bus[0][j]; out[1][pos + j] += bus[1][j]; pl = std::max (pl, std::abs (bus[0][j])); pr = std::max (pr, std::abs (bus[1][j])); } peakL.store (std::max (pl, peakL.load() * .985f)); peakR.store (std::max (pr, peakR.load() * .985f));
    }

    // the drum's own spring, and then its own room. Both play where the drum plays. Past the middle of the bar the drum itself steps back
    void ambience (int i, float* const* out, int numOuts, int pos, float bus[2][kBlk], const float* duck, int n) {
        auto& a = amb[i]; const bool s = a.any && a.sp > .002f, r = a.any && a.rm > .002f; if (! s && ! r && ! a.spring.on && ! a.room.on) return; if (a.spring.ap.empty()) return; const float* d = dpOf (i); const int o = a.out < numOuts && out[a.out * 2] != nullptr ? a.out : 0; float* oL = o ? out[o * 2] + pos : bus[0], *oR = o ? out[o * 2 + 1] + pos : bus[1]; float l[kBlk], q[kBlk]; if (! a.any) std::memset (a.in, 0, sizeof a.in); a.any = true;
        const auto amount = [] (float x) { return x < .5f ? .8f * std::pow (2 * x, 1.5f) : .8f + .6f * (x - .5f); };
        if (s || a.spring.on) { SpringCtl c; std::memcpy (&c, d + D_SG_DECAY, sizeof c); a.spring.set (c, n); a.spring.on = true; const float g = amount (a.sp) * .5f; for (int j = 0; j < n; ++j) { a.spring.run ((a.in[0][j] + a.in[1][j]) * g, l[j], q[j]); l[j] *= kSpring; q[j] *= kSpring; } for (int j = 0; j < n; ++j) { a.in[0][j] += l[j]; a.in[1][j] += q[j]; const float k = a.dk ? duck[j] : 1; oL[j] += l[j] * k; oR[j] += q[j] * k; } if (a.spring.e < 1e-5f && ! s) a.spring.on = false; }
        if (r || a.room.on) { a.room.run (a.in[0], a.in[1], amount (a.rm), d + D_RM_SIZE, l, q, n); for (int j = 0; j < n; ++j) { const float k = a.dk ? duck[j] * kRoom : kRoom; oL[j] += l[j] * k; oR[j] += q[j] * k; } if (a.room.e < 1e-5f && ! r) a.room.on = false; }
        springNow[i].store (a.spring.on ? a.spring.e * kSpring : 0, std::memory_order_relaxed); roomNow[i].store (a.room.on ? a.room.e * kRoom : 0, std::memory_order_relaxed);
    }

    void runEcho (int i, float* L, float* R, const float* duck, int n, float snd) {
        Echo& e = echo[i]; if (e.d.empty()) { e.on = false; return; } const int cap = (int) e.d.size(); double tt = kEchoBeats[pad[i].get().echoT] * 60 / bpm * sr; while (tt * 2 > cap - 8) tt *= .5; const float* D = dpOf (i); const auto off = [&] (int k, float mid) { return std::abs (D[k] - mid) > .002f; }; if (off (D_EC_SHIFT, .5f)) tt = std::min ((cap - 8) * .5, tt * (1 + (D[D_EC_SHIFT] - .5) * .7)); if (D[D_EC_WANDER] > .002f) { e.ph += n * dt; tt *= 1 + D[D_EC_WANDER] * D[D_EC_WANDER] * .05 * (std::sin (e.ph * 4.1) + .5 * std::sin (e.ph * 9.7 + 1)); tt = std::min ((cap - 8) * .5, tt); }
        tt = std::max (64., tt); if (e.T == 0) e.T = tt; const float amt = echoAmt[i], g0 = .16f + .66f * amt, g = off (D_EC_REP, .5f) ? std::max (.02f, std::min (.985f, g0 + (D[D_EC_REP] - .5f) * 1.1f)) : g0, g2 = g * g, a = 1 - (float) std::exp (-2 * kPi * std::min (sr * .45, 5200 * (off (D_EC_TONE, .5f) ? std::exp2 ((D[D_EC_TONE] - .5) * 6) : 1)) * dt), h = 1 - (float) std::exp (-2 * kPi * 130 * (off (D_EC_CUT, .5f) ? std::exp2 ((D[D_EC_CUT] - .5) * 8) : 1) * dt), wd = D[D_EC_WIDTH]; const double kt = 1 - std::exp (-dt / .06); float pk = 0;
        for (int j = 0; j < n; ++j) { e.T += (tt - e.T) * kt; const float y1 = e.read (e.T), y2 = e.read (e.T * 2); float x = echoIn[i][j] * .5f * amt + g2 * y2; e.lp += (x - e.lp) * a; e.hp += (e.lp - e.hp) * h; x = e.lp - e.hp; e.d[(size_t) e.w] = x / std::sqrt (1 + .15f * x * x); if (++e.w >= cap) e.w = 0; const float d = duck ? duck[j] : 1, q = g * y2; float el = y1 * .95f + q * .22f, er = q * .95f + y1 * .22f; if (wd < .998f) { const float m = (el + er) * .5f, s = (el - er) * .5f * wd; el = m + s; er = m - s; } auto& A = amb[i]; if (A.rm > .002f || A.sp > .002f) { A.any = true; A.in[0][j] += el; A.in[1][j] += er; el *= A.dry; er *= A.dry; } el *= d; er *= d; L[j] += el; R[j] += er; roomIn[j] += (el + er) * snd; pk = std::max (pk, std::abs (y1) + std::abs (x)); }
        e.env = std::max (pk, e.env * (float) std::exp (-n * dt / .7)); if (e.env < 1e-5f) e.on = false;
    }
    // four poles, left of centre closes a low-pass, right opens a high-pass
    void filter (Voice& v, float* L, float* R, int n, double open = 0, bool gentle = false) { // open: octaves up, for a moment after the hit. gentle: half as steep
        const float f = v.flt, af = std::abs (f); const int m = af < .012f ? 0 : f < 0 ? 1 : 2; if (! m && ! v.fm) return; const double hz = m == 2 || (! m && v.fm == 2) ? 18 * std::exp2 (af * 8.7) : 20500 * std::exp2 (-af * 8.1); const float gt = (float) std::tan (kPi * std::min (std::max (16., open != 0 ? hz * std::exp2 (open) : hz), sr * .46) * dt), k1 = 1.8478f, k2 = mixf (.7654f, .11f, std::pow (v.res, .7f)), mk = 1 / (1 + v.res * .5f);
        if (m && v.fm && m != v.fm) std::memset (v.fs, 0, sizeof v.fs); if (! v.fm) { std::memset (v.fs, 0, sizeof v.fs); v.fg = gt; } const int md = m ? m : v.fm; const float gd = (gt - v.fg) / n; float g = v.fg; float* io[2] = { L, R };
        for (int j = 0; j < n; ++j) { g += gd; const float a1 = 1 / (1 + g * (g + k1)), b1 = 1 / (1 + g * (g + k2)); for (int c = 0; c < 2; ++c) { float* z = v.fs[c]; float x = io[c][j]; const auto pole = [&] (float a, float k, float& s1, float& s2) { const float v3 = x - s2, v1 = a * s1 + g * a * v3, v2 = s2 + g * v1; s1 = 2 * v1 - s1; s2 = 2 * v2 - s2; x = md == 1 ? v2 : x - k * v1 - v2; }; if (! gentle) pole (a1, k1, z[0], z[1]); pole (b1, k2, z[2], z[3]); io[c][j] = x * mk; } }
        v.fg = gt; v.fm = m;
    }

    void voiceBlock (Voice& v, float* L, float* R, int n) {
        alignas (32) float mid[kBlk] {}, side[kBlk] {}, bod[kBlk] {}; const PadState& p = pad[v.pi].get(); const auto& s = v.cur.k; const float o = p.ch[0], e = p.ch[1];
        for (int k = 0; k < v.np;) { auto& q = v.pend[k]; q.in -= n; if (q.in < 0) { if (q.kind == 1) { for (auto& x : v.ePre) x = std::max (x, q.amp * v.str); v.eCl = std::max (v.eCl, .6f * q.amp * v.str); if (pad[v.pi].get().gen > 3) stick (v, .6f * q.amp * v.str); } else if (q.kind == 2) for (auto& x : v.eMain) x = std::max (x, q.amp * v.str); else { const float amp = q.amp; q = v.pend[--v.np]; strike (v, v.str * amp, .8f, false); continue; } q = v.pend[--v.np]; } else ++k; }
        const float inv = 1.f / kBlk; const auto ramp = [&] (float& a, float b) { const float d = (b - a) * inv * n; const float at = a; a = std::abs (b - a) < 1e-4f ? b : a + d; return at; };
        // resonators, eight at a time
        if ((v.bodyG > 1e-5f || v.bodyGT > 1e-5f) && v.wm + v.wmT > 1e-4f) { auto bank = [&] (int a, int b, float sd) { for (int g = a; g < b; g += 8) { float en = 0; for (int k = g; k < g + 8; ++k) en += v.re[k] * v.re[k] + v.im[k] * v.im[k]; if (en < 1e-13f) { for (int k = g; k < g + 8; ++k) v.re[k] = v.im[k] = 0; continue; } F4 r0 = F4::load (v.re + g), r1 = F4::load (v.re + g + 4), i0 = F4::load (v.im + g), i1 = F4::load (v.im + g + 4); const F4 c0 = F4::load (v.c + g), c1 = F4::load (v.c + g + 4), s0 = F4::load (v.s + g), s1 = F4::load (v.s + g + 4);
                for (int j = 0; j < n; ++j) { const F4 a0 = r0 * c0 - i0 * s0, a1 = r1 * c1 - i1 * s1; i0 = r0 * s0 + i0 * c0; i1 = r1 * s1 + i1 * c1; r0 = a0; r1 = a1; float x, y; (i0 + i1).pair (x, y); bod[j] += x + y; side[j] += (x - y) * sd; }
                r0.store (v.re + g); r1.store (v.re + g + 4); i0.store (v.im + g); i1.store (v.im + g + 4); } };
            bank (0, (v.nr + 7) & ~7, .16f * o); if (v.nd) bank (kD0, kD0 + kDense, .5f); }
        moreBodies (v, bod, side, n, ramp);
        float bgv = v.bodyG; const float bd = (v.bodyGT - v.bodyG) * inv; for (int j = 0; j < n; ++j) { bgv += bd; bod[j] *= bgv; mid[j] = bod[j]; side[j] *= bgv; } v.bodyG = bgv; if (v.hb > .01f) { const float k = v.hb * 3.2f, up = 1 + v.hb * .35f; for (int j = 0; j < n; ++j) { const float x = mid[j] * k; mid[j] *= up / std::sqrt (1 + x * x + .35f * x * std::abs (x) * v.hb); } } // hit hard, the body saturates
        // boom
        if (v.boomG > 1e-4f || v.boomGT > 1e-4f) { const double base = FB (s[BP]) * std::exp2 ((v.semis + bendOf (v)) / 12.), dp = s[BD] * (2.5 + 6 * e), kd = dt / (.011 + .02 * (1 - s[BD])), dec = std::exp ((v.back ? dt : -dt) / (TB (s[BL]))), h2 = .05 * o + .03; float g = v.boomG; const float gd = (v.boomGT - v.boomG) * inv; const double fr = std::exp (-dt / .004);
            for (int b = 0; b < 2; ++b) { if (v.bfade[b] < 1e-4f || v.benv[b] < 1e-6) continue; double ph = v.bph[b], en = v.benv[b], sw = std::exp (-v.bt[b] * kd / dt); const double swk = std::exp (v.back ? kd : -kd), hb = v.hb * .55; float g1 = g, fade = v.bfade[b]; for (int j = 0; j < n; ++j) { ph += base * (1 + dp * sw + hb * en * en) * dt; sw *= swk; g1 += gd; if (fade < 1) fade *= (float) fr; mid[j] += (sinTurn (ph) + (float) (h2 + hb * .3 * en) * sinTurn (2 * ph)) * (float) en * g1 * fade; en *= dec; } ph -= std::floor (ph); v.bph[b] = ph; v.benv[b] = en; v.bt[b] += v.back ? -n * dt : n * dt; v.bfade[b] = fade; } v.boomG = g + gd * n; }
        // air: eight bands of noise, or a cluster of squares for machine hats
        const float apart = v.clo ? std::max (0.f, -v.cl[C_AMOUNT]) : 0, loose = v.clo ? std::max (0.f, v.cl[C_TONE]) : 0; float own[kBlk], ownS[kBlk]; if (apart + loose > 0) { std::memcpy (own, mid, sizeof own); std::memcpy (ownS, side, sizeof ownS); }
        textures (v, bod, mid, side, n, ramp);
        { const float h0 = ramp (v.hissG, v.hissT), h1 = v.hissG; float any = 0; for (int k = 0; k < kBands; ++k) any += std::abs (v.gb[k]) + std::abs (v.gbT[k]); if (h0 + h1 < 1e-4f) std::memcpy (v.gb, v.gbT, sizeof v.gb); else if (any > 1e-6f) { const float hd = (h1 - h0) / n; float hg = h0; float gd[kBands]; for (int k = 0; k < kBands; ++k) gd[k] = (v.gbT[k] - v.gb[k]) * inv; const float met = clamp01 (e * 1.1f - .1f) * s[MAT], am = v.amod; static const float sf[6] = { 1, 1.342f, 1.236f, 1.652f, 1.968f, 2.53f }; const float fb = (180 + 520 * s[AT]) * (float) dt; F4 z1[2], z2[2], z3[2], z4[2], g4[2], d4[2]; for (int h = 0; h < 2; ++h) { z1[h] = F4::load (v.n1 + h * 4); z2[h] = F4::load (v.n2 + h * 4); z3[h] = F4::load (v.n3 + h * 4); z4[h] = F4::load (v.n4 + h * 4); g4[h] = F4::load (v.gb + h * 4); d4[h] = F4::load (gd + h * 4); }
            for (int j = 0; j < n; ++j) { F4 X[2]; v.nb.next (X[0], X[1]); if (met > .02f) { float q = 0; for (int k = 0; k < 6; ++k) { const float d = sf[k] * fb; float ph = v.sq[k] + d; if (ph >= 1) ph -= 1; v.sq[k] = ph; float y = ph < .5f ? 1.f : -1.f; auto blep = [d] (float t) { if (t < d) { t /= d; return t + t - t * t - 1; } if (t > 1 - d) { t = (t - 1) / d; return t * t + t + t + 1; } return 0.f; }; y += blep (ph); float p2 = ph + .5f; if (p2 >= 1) p2 -= 1; y -= blep (p2); q += y; } const F4 Q (q * .28f * met), G (1 - met); X[0] = X[0] * G + Q; X[1] = X[1] * G + Q; }
                float a = 0; { F4 sum; for (int h = 0; h < 2; ++h) { const F4 a1 = F4::load (bg1 + h * 4), a2 = F4::load (bg2 + h * 4), a3 = F4::load (bg3 + h * 4); g4[h] = g4[h] + d4[h];
                    const F4 v3 = X[h] - z2[h], v1 = a1 * z1[h] + a2 * v3, v2 = z2[h] + a2 * z1[h] + a3 * v3; z1[h] = v1 + v1 - z1[h]; z2[h] = v2 + v2 - z2[h]; const F4 u3 = v1 - z4[h], u1 = a1 * z3[h] + a2 * u3, u2 = z4[h] + a2 * z3[h] + a3 * u3; z3[h] = u1 + u1 - z3[h]; z4[h] = u2 + u2 - z4[h]; sum = sum + u1 * g4[h]; } float e0, o0; sum.pair (e0, o0); a = e0 + o0; } // every band has its own noise, so overlapping bands never cancel
                if (am > .01f) a *= 1 - am + am * std::min (2.4f, std::abs (bod[j]) * 7.f + .25f); hg += hd; a *= hg; mid[j] += a; const float dl = v.ap[v.app], w = a + .62f * dl; v.ap[v.app] = w; v.app = v.app == 112 ? 0 : v.app + 1; side[j] += (dl - .62f * w) * .36f; }
                for (int h = 0; h < 2; ++h) { z1[h].store (v.n1 + h * 4); z2[h].store (v.n2 + h * 4); z3[h].store (v.n3 + h * 4); z4[h].store (v.n4 + h * 4); g4[h].store (v.gb + h * 4); } } }
        if (apart > 0) { for (int j = 0; j < n; ++j) { mid[j] -= own[j]; side[j] -= ownS[j]; } v.stc.run (mid, side, apart, std::max (900.f, FA (s[AT]) * .8f), v.str * std::max (v.bodyGT, std::max (v.boomGT, .1f)), n, (float) sr); for (int j = 0; j < n; ++j) { mid[j] += own[j]; side[j] += ownS[j]; } }
        if (loose > 0 && v.rat.on) { for (int j = 0; j < n; ++j) own[j] *= 1.6f; v.rat.run (own, loose, mid, side, n, (float) sr); }
        // smack and click
        if (v.eSm > 1e-5f || v.eCl > 1e-5f) { const float sg = std::pow (s[SMACK], 1.2f) * .85f, cg = std::pow (s[CLICK], 1.2f) * (p.gen > 3 && ! v.back ? .3f : 1.1f), dir = v.back ? 1 : -1, ds = (float) std::exp (dir * dt / v.smT), dc = (float) std::exp (dir * dt / (.0014 + .003 * (1 - s[CT]))), k = (float) std::exp (-2 * kPi * (1500 + 5000 * s[CT]) * dt), fs = 2 * (float) std::sin (kPi * std::min (1500. * std::exp2 (s[CT] - .5) * (1 + .7 * std::exp (-(v.back ? v.u : v.t) / .007)), sr * .2) * dt); const double cf = 2 * kPi * 1500 * std::exp2 (s[CT] * 1.7) * dt; const float cfd = (float) std::exp (-dt / .0035);
            const bool live = v.cur.x[SL] > 0; for (int j = 0; j < n; ++j) { float x = v.nz(); if (live) { if (--v.jn <= 0) { v.jn = 14 + (int) (v.rng.uni() * 50); v.jv = .35f + 1.1f * v.rng.uni(); } x *= v.jv; } v.sm1 += fs * v.sm2; const float h = x - v.sm1 - .8f * v.sm2; v.sm2 += fs * h; v.chp = k * (v.chp + x - v.cx); v.cx = x; v.chF *= cfd; v.chPh += cf * (.55 + .9 * v.chF); mid[j] += v.sm2 * sg * v.eSm + (v.chp * .85f + (float) std::sin (v.chPh) * .3f) * cg * v.eCl; v.eSm *= ds; v.eCl *= dc; } }
        // drive and fold at twice the rate, antialiased, then level
        const float nd = (v.normT - v.norm) * (1.f / 64); const bool fd = v.foldA > .02f; const double dr = v.drv, fa = v.foldA; float nm = v.norm; if (v.damp > 0) { const float k = std::pow (1 - v.damp, (float) n / kBlk); for (auto& x : v.re) x *= k; for (auto& x : v.im) x *= k; for (auto& x : v.benv) x *= k; for (auto& x : v.eMain) x *= k; v.eSm *= k; v.xb *= k; v.te *= k; v.dg *= k; v.np = 0; }
        for (int j = 0; j < n; ++j) { double a, b; v.up.up (mid[j], a, b); a = v.clip (a * dr); b = v.clip (b * dr); if (fd) { a += (v.fold (a) - a) * fa; b += (v.fold (b) - b) * fa; } const float m = (float) v.dn.down (a, b); if (std::abs (v.normT - nm) > std::abs (nd)) nm += nd; const float y = m * nm, sd = side[j] * nm * v.ws; L[j] = y + sd; R[j] = y - sd; } v.norm = nm; const double at0 = v.back ? v.u : v.t; v.t += n * dt; if (v.back) v.u -= n * dt;
        if (v.dimT < .985f || v.dim < .985f) { const float k = 1 - (float) std::exp (-2 * kPi * 3600 * dt), a = 1 - (float) std::exp (-dt / .0008); float g = v.dim, l = v.dl_[0], r = v.dl_[1]; for (int j = 0; j < n; ++j) { g += (v.dimT - g) * a; l += (L[j] - l) * k; r += (R[j] - r) * k; L[j] = l + (L[j] - l) * g; R[j] = r + (R[j] - r) * g; } v.dim = g; v.dl_[0] = l; v.dl_[1] = r; } // a soft hit on a hat or a cymbal keeps its shimmer to itself, whatever it is made of
        if (v.ckOn) click (v, L, R, n); if (v.cl[C_HIT] > 0) v.chk.run (.42f * v.cl[C_HIT], L, R, n); effects (v, p, L, R, n, at0); for (int j = 0; j < n; ++j) { L[j] *= v.gL; R[j] *= v.gR; } if (v.ogk < 1 || v.og < 1) for (int j = 0; j < n; ++j) { L[j] *= v.og; R[j] *= v.og; v.og *= v.ogk; }
        if (std::abs (v.dcL) + std::abs (v.dcR) > 1e-5f) { const float k = (float) std::exp (-dt / .0015); for (int j = 0; j < n; ++j) { L[j] += v.dcL; R[j] += v.dcR; v.dcL *= k; v.dcR *= k; } } v.ll = L[n - 1]; v.lr2 = R[n - 1];
    }

    // FM, the loop and the plate, on top of the resonators
    template <class Ramp> void moreBodies (Voice& v, float* bod, float* side, int n, Ramp& ramp) {
        const float m0 = ramp (v.wm, v.wmT), m1 = v.wm; if (m0 != 1 || m1 != 1) for (int j = 0; j < n; ++j) { const float g = m0 + (m1 - m0) * j / n; bod[j] *= g; side[j] *= g; }
        const float f0 = ramp (v.wf, v.wfT), l0 = ramp (v.wl, v.wlT), p0 = ramp (v.wp, v.wpT), g0 = ramp (v.wg, v.wgT), k0 = ramp (v.wk, v.wkT); if (f0 + v.wf + l0 + v.wl + p0 + v.wp + g0 + v.wg + k0 + v.wk < 1e-4f) return;
        const PadState& p = pad[v.pi].get(); const Sound& s = v.cur; const float bnd = bendOf (v), tail = TT (s.k[TAIL]) * (v.semis > 0 ? std::exp2 (-v.semis / 40) : 1), srf = (float) sr, st = v.semis + bnd; alignas (16) float env[kBlk], a[kBlk], b[kBlk] {}; const float dc = std::exp ((v.back ? 1.f : -1.f) / (tail * srf)); float x = v.xb; for (int j = 0; j < n; ++j) { env[j] = x; x *= dc; } v.xb = std::min (x, 4.f);
        const auto put = [&] (float g0, float g1, float k, bool wide) { for (int j = 0; j < n; ++j) { const float g = (g0 + (g1 - g0) * j / n) * k; bod[j] += a[j] * g; if (wide) side[j] += b[j] * g; } }; const auto cal = [&] (const float* q) { float t = 0; for (int i = 0; i < kAnch; ++i) t += v.w[i] * std::log2 (q[i]); return std::exp2 (-t); };
        if (f0 + v.wf > 1e-4f) { FmBody::Ctl c; const float t = (float) (v.back ? v.u : v.t); c.f0 = F0 (s.k[P]) * std::exp2 (st / 12) * (1 + v.hb * .14f * std::min (2.f, x * x)); c.mat = s.k[MAT]; c.grit = s.x[BC]; c.self = s.k[W]; c.hard = std::min (1.2f, std::pow (std::max (.01f, v.xTop), 1 / 1.3f)); c.drop = s.k[BD] * 2.6f * std::exp (-t / (.012f + .03f * (1 - s.k[BD]))); c.t = t; v.fmb.run (c, env, v.xTop, a, n, srf); put (f0, v.wf, kFmAmp, false); }
        if (g0 + v.wg > 1e-4f) { SignalBody::Ctl c; c.f0 = F0 (s.k[P]) * std::exp2 (st / 12); c.mat = s.k[MAT]; c.grit = s.x[BC]; c.w = s.k[W]; { const float t = (float) (v.back ? v.u : v.t); c.drop = s.k[BD] * 2.6f * std::exp (-t / (.012f + .03f * (1 - s.k[BD]))); } v.sig.run (c, env, v.xTop, a, n, srf); put (g0, v.wg, kSigAmp, false); }
        if (k0 + v.wk > 1e-4f) { GateBody::Ctl c; const float t = (float) (v.back ? v.u : v.t); c.f0 = F0 (s.k[P]) * std::exp2 (st / 12) * (1 + v.hb * .14f * std::min (2.f, x * x)); c.mat = s.k[MAT]; c.open = s.x[BC]; c.hard = std::min (1.f, std::pow (std::max (.01f, v.xTop), 1 / 1.3f)); c.drop = s.k[BD] * 2.2f * std::exp (-t / (.012f + .03f * (1 - s.k[BD]))); v.gate.run (c, env, v.xTop, a, n, srf); put (k0, v.wk, kGateAmp, false); }
        if (l0 + v.wl > 1e-4f) { openLoop (v); const auto c = PadState::loopCtl (s, p.seed, v.tc.hard, st); v.loop.run (c, loopBuf.data() + (size_t) (&v - voice) * Loop::K * Loop::kLen, v.back ? env : nullptr, a, b, n, srf); put (l0 * v.dg, v.wl * v.dg, kLoopAmp * cal (p.calL), true); }
        if (p0 + v.wp > 1e-4f) { openPlate (v); const auto c = PadState::plateCtl (s, p.seed, v.tc.hard, st); v.plate.run (c, v.back ? env : nullptr, a, b, n, srf, v.nz); put (p0 * v.dg, v.wp * v.dg, kPlateAmp * cal (p.calP), true); }
    }
    // everything that is noise but not the plain hiss. The drum's own movement shakes it
    template <class Ramp> void textures (Voice& v, const float* bod, float* mid, float* side, int n, Ramp& ramp) {
        const float t0 = v.te, d = (v.teT - v.te) / kBlk; v.te += d * n; v.texW = 0; alignas (16) float env[kBlk], a[kBlk], b[kBlk]; bool have = false; const float top = std::max (v.teTop, 1e-6f);
        for (auto& q : v.tex) { const float g0 = ramp (q.g, q.gT), g1 = q.g; if (q.kind < 0 || g0 + g1 < 1e-4f) continue; if (t0 + v.te < 1e-6f && v.texW < 1e-6f && q.kind != TX_BUBBLES && q.kind != TX_GLASS) continue; if (! have) { have = true; for (int j = 0; j < n; ++j) env[j] = t0 + d * j; }
            q.run (v.tc, env, top, a, b, n); const float l = v.link; for (int j = 0; j < n; ++j) { const float g = (g0 + (g1 - g0) * j / n) * (1 - l + l * std::min (2.4f, std::abs (bod[j]) * 7.f + .35f)); mid[j] += a[j] * g; side[j] += b[j] * g * .62f; } }
    }
    void effects (Voice& v, const PadState& p, float* L, float* R, int n, double t) {
        auto& x = v.fx; const float* a = v.fa, *d = v.dm ? v.dpm : p.dp; const float srf = (float) sr; x.shape.run (L, R, n, t, dt, a[Y_ATTACK], a[Y_SUSTAIN], v.hitLen, v.back != 0); if (x.skip.on) x.skip.run (L, R, n, v.skip, p.skip, d + D_SK_SIZE, srf);
        const auto lean = [&] (Around& r, float* z, float q, bool undo) { (void) r; if (std::abs (q - .5f) > .004f) Around::tilt (L, R, n, z, q, dt, undo); };
        { const float drop = d[D_RING_DROP] - .5f, f = F0 (v.cur.k[P]) * std::exp2 ((v.semis + bendOf (v)) / 12 + p.ringP + (std::abs (drop) > .002f ? drop * 8 * (float) std::exp (-t / .07) : 0)); auto& r = x.ar[0]; const bool k = a[Y_RING] > .003f && r.before (L, R, n, d[D_RING_LOW], 1); x.ring.run (L, R, n, std::min (12000.f, f), a[Y_RING], srf, d[D_RING_EDGE]); if (k) r.after (L, R, n, d[D_RING_LOW], 1, dt); }
        { auto& r = x.ar[1]; const bool on = a[Y_DRIVE] > .003f, k = on && r.before (L, R, n, d[D_DRV_LOW], d[D_DRV_MIX]); if (on) lean (r, r.p, d[D_DRV_PUSH], false); x.drive.run (L, R, n, a[Y_DRIVE], p.drive, sr); if (on) { lean (r, r.q, d[D_DRV_PUSH], true); lean (r, r.t, d[D_DRV_TONE], false); } if (k) r.after (L, R, n, d[D_DRV_LOW], d[D_DRV_MIX], dt); }
        { auto& r = x.ar[2]; const bool on = a[Y_CRUSH] > .003f; const float mix = p.crush ? 1 : d[D_CR_MIX]; const bool k = on && r.before (L, R, n, d[D_CR_LOW], mix); if (p.crush) x.codec.run (L, R, n, a[Y_CRUSH], v.back ? 1 : t, dt, d + D_CR_A, d[D_CR_MIX]); else x.bits.run (L, R, n, a[Y_CRUSH], srf, d + D_CR_A); if (k) r.after (L, R, n, d[D_CR_LOW], mix, dt); }
        { auto& r = x.ar[3]; const bool k = a[Y_SQUASH] > .003f && r.before (L, R, n, d[D_SQ_LOW], d[D_SQ_MIX]); x.squash.run (L, R, n, a[Y_SQUASH], sr, d[D_SQ_ATT], d[D_SQ_REL]); if (k) r.after (L, R, n, d[D_SQ_LOW], d[D_SQ_MIX], dt); }
        if (p.flt) { const float c = std::min (1.f, std::abs (v.flt)); if (c > .012f || v.res > .01f || a[Y_OPEN] > .01f) x.donut.run (L, R, n, c, v.res, a[Y_OPEN], sr, d[D_FL_TIME]); else x.donut.off(); } else filter (v, L, R, n, std::abs (d[D_FL_FOLLOW] - .5f) > .004f ? (d[D_FL_FOLLOW] - .5) * 12 * std::exp (-t / (.03 * std::exp2 (d[D_FL_TIME] * 5.0))) : 0, d[D_FL_SLOPE] < .5f);
    }

    void master (float bus[2][kBlk], int n) {
        const float room = clamp01 (param[G_ROOM].load (std::memory_order_relaxed) + kitAdd[0]), fin = clamp01 (param[G_FIN].load (std::memory_order_relaxed) + kitAdd[1]), dust = clamp01 (param[G_DUST].load (std::memory_order_relaxed) + kitAdd[2]);
        if (symDirty) { symDirty = false; for (int i = 0; i < 16; ++i) { const auto& a = pad[i].get().a[0]; for (int k = 0; k < 2; ++k) { const double f = F0 (a.k[P]) * std::exp2 (a.m[k * 3]), t = std::min (.42, TT (a.k[TAIL]) + .06), r = std::exp (-dt / t), w = 2 * kPi * std::min (f, sr * .45) * dt; sC[i * 2 + k] = (float) (r * std::cos (w)); sS[i * 2 + k] = (float) (r * std::sin (w)); sA[i * 2 + k] = a.k[BODY] > .4f ? (float) ((1 - r) * (k ? .5 : 1) * 1.6) : 0; } } }
        const float spring = param[G_SPRING].load (std::memory_order_relaxed), rs = 1.f / kBlk, sprd = (spring - springG) * rs, rd = (room - roomG) * rs; const bool old = glob.get().shared, tk0 = old && ! tank.ap.empty() && (spring > .003f || springG > .003f) && room > .002f; if (tk0) tank.on = true; else if (tank.on && tank.peak() < 1e-5f) tank.clear(); const float fdlt = (fin - finG) * rs, ddl = (dust - dustG) * rs;
        for (int j = 0; j < n; ++j) {
            roomG += rd; finG += fdlt; dustG += ddl; springG = clamp01 (springG + sprd); float l = bus[0][j], r = bus[1][j]; const float in = roomIn[j]; if (tank.on) { float a, b; tank.run (tk0 ? in * std::min (1.f, springG * 4) : 0, a, b); const float g = (roomG * roomG * .5f + roomG * .3f) * std::sqrt (springG) * kTank; l += a * g; r += b * g; }
            if (roomG > .002f && (springG < .999f || ! old)) { float x = 0, y = 0; for (int k = 0; k < 32; ++k) { const float a = sRe[k] * sC[k] - sIm[k] * sS[k] + in * sA[k], b = sRe[k] * sS[k] + sIm[k] * sC[k]; sRe[k] = a; sIm[k] = b; } for (int k = 0; k < 32; k += 2) { x += sRe[k]; y += sRe[k + 1]; } if (! old) { const float g = roomG * .45f + roomG * roomG * 1.4f; l += g * (x * .7f + y * .4f); r += g * (x * .7f - y * .4f); } else { const float g = (roomG * roomG * .5f + roomG * .3f) * std::sqrt (1 - springG); float d[8], sum = 0; for (int k = 0; k < 8; ++k) { d[k] = fdn[k][fdnPos[k]]; sum += d[k]; } sum *= .25f;
                for (int k = 0; k < 8; ++k) { float q = (d[k] - sum); fdnLp[k] += (q - fdnLp[k]) * .42f; q = fdnLp[k] * fdnG[k] + in * (k & 1 ? -.35f : .35f) + 1e-18f; fdn[k][fdnPos[k]] = q; if (++fdnPos[k] >= fdnLen[k]) fdnPos[k] = 0; } l += g * (x * .7f + y * .4f + (d[0] + d[2] - d[4] + d[6]) * .36f); r += g * (x * .7f - y * .4f + (d[1] - d[3] + d[5] + d[7]) * .36f); } }
            if (dustG > .002f) { const float env = std::abs (l) + std::abs (r); hiss += (env - hiss) * (env > hiss ? .02f : .0002f); const float rate = (float) (std::exp2 (mixf (15.6f, 13.35f, std::pow (dustG, .6f))) * dt), lp = 1 - (float) std::exp (-2 * kPi * mixf (19000, 6200, dustG) * dt), q = std::exp2 (mixf (15, 7.2f, dustG)); float io[2] = { l, r }; dPhase += rate; const bool tk = dPhase >= 1; if (tk) dPhase -= std::floor (dPhase); for (int c = 0; c < 2; ++c) { dLp[c] += (io[c] * (1 + dustG * .5f) + mnz() * hiss * dustG * .022f - dLp[c]) * lp; if (tk || rate >= 1) dHold[c] = std::round (dLp[c] / std::sqrt (1 + dLp[c] * dLp[c] * dustG * .5f) * q) / q; io[c] = mixf (io[c], dHold[c], std::min (1.f, dustG * 4)); } l = io[0]; r = io[1]; }
            // glue: stereo-linked, release slows down as it works harder
            const float pre = .62f + finG * .7f; l *= pre; r *= pre; const float lv = std::max (std::abs (l), std::abs (r)); const float ka = (float) (1 - std::exp (-dt / .005)), kr = (float) (1 - std::exp (-dt / (.07 + .16 * compEnv))); compEnv += (lv - compEnv) * (lv > compEnv ? ka : kr); const float th = mixf (.7f, .2f, finG), ratio = mixf (1.4f, 4.2f, finG); float g = 1; if (compEnv > th) g = std::pow (compEnv / th, 1 / ratio - 1); g *= mixf (1.f, 1.7f, finG); l *= g; r *= g;
            double io[2] = { l, r }; const double dv = .75 + finG * .9; for (int c = 0; c < 2; ++c) { double a, b, y[4]; mUp[c].up (io[c] * dv, a, b); mUp2[c].up (a, y[0], y[1]); mUp2[c].up (b, y[2], y[3]); for (auto& q : y) q = mClip[c] (q); a = mDn2[c].down (y[0], y[1]); b = mDn2[c].down (y[2], y[3]); io[c] = mDn[c].down (a, b) / std::pow (dv, .72) * .87; }
            bus[0][j] = (float) std::max (-1., std::min (1., io[0])); bus[1][j] = (float) std::max (-1., std::min (1., io[1]));
        }
    }
};
} // namespace cip
