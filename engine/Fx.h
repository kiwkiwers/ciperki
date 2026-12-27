// What happens to a drum after it is made. Everything here works on one drum at a time and adds no delay,
// except Codec, whose delay is hidden: the attack goes past it untouched and it takes over from there.
//
//   Shaper    Attack and Sustain. ciperki makes the hits, so it knows when each one lands and detects nothing
//   Ring      ring modulator whose carrier follows the drum's pitch, softened toward a geometric mean (after Airwindows)
//   Drive     Tube, Huge, Creature, Fracture (after Airwindows) and Tape (after Airwindows ToTape9), as in swiezo
//   Crush     Bits: a retro sampler's converters, as in swiezo. Codec: only the loudest bins of each frame survive
//   Squash    after Airwindows Pop2, with left and right sharing one gain
//   Donut     after Airwindows Donut: a low-pass moved by the drum's own loudness
//   Spring    swiezo's spring reverb with all its controls. Tank is the plain one that projects from before version 5 share
//   Room      the Space effect
//
// Airwindows is by Chris Johnson, MIT license. swiezo is by the owner of this repository.
#pragma once
#include "Core.h"

namespace cip {
enum DriveKind { DR_TUBE, DR_HUGE, DR_CREATURE, DR_FRACTURE, DR_TAPE, kDrive };

struct Shaper {
    float g = 1; bool on = false;
    // t: seconds since the hit (or until it, backwards). len: how long this drum's attack lasts. at, su: -1..1
    void run (float* L, float* R, int n, double t, double dt, float at, float su, float len, bool back) {
        const bool need = std::abs (at) > .005f || std::abs (su) > .005f; if (! need && ! on) return; if (! on) { on = true; g = need && at < 0 ? gain (t, at, su, len) : 1; }
        const float g1 = gain (std::max (0., back ? t - n * dt : t + n * dt), at, su, len), k = 1 - (float) std::exp (-dt / .00025); const float g0 = gain (std::max (0., t), at, su, len), st = (g1 - g0) / n; float want = g0;
        for (int j = 0; j < n; ++j) { want += st; g += (want - g) * k; L[j] *= g; R[j] *= g; } if (! need && std::abs (g - 1) < 1e-3f) on = false;
    }
    static float gain (double t, float at, float su, float len) { const float x = (float) t / len, a = std::exp (-x * x * .7f), s = 1 - std::exp (-(float) t / (.03f + len * 2)); return std::exp2 ((at * (at > 0 ? 11.f : 20.f) * a + su * (su > 0 ? 14.f : 26.f) * s - 3 * std::max (0.f, at) - 5 * std::max (0.f, su)) / 6.0206f); }
};

struct Ring {
    double ph = 0; float e[2] {}, dc[2] {}, mix = 0;
    void run (float* L, float* R, int n, float hz, float amt, float sr, float edge = .5f) {
        if (amt < .003f && mix < 1e-3f) { mix = 0; return; } const float st = (amt - mix) / n, inc = std::min (.45f, hz / sr), up = 1 - std::exp (-1 / (.002f * sr)), dn = 1 - std::exp (-1 / (.08f * sr)), ad = 1 - std::exp (-6.2831853f * 12 / sr); float* io[2] = { L, R }; const bool pl = std::abs (edge - .5f) < .002f; const float D = pl ? 2.2f : 2.2f * std::exp2 ((edge - .5f) * 9), cg = pl ? 1.9f : 1.0621f * std::sqrt (1 + D);
        for (int j = 0; j < n; ++j) { mix += st; ph += inc; if (ph >= 1) ph -= 1; const float s0 = sinTurn (ph), c = s0 * cg / std::sqrt (1 + D * s0 * s0); for (int k = 0; k < 2; ++k) { const float x = io[k][j], ax = std::abs (x); e[k] += (ax - e[k]) * (ax > e[k] ? up : dn); const float ac = std::abs (c) + .0004f, geo = std::sqrt (ax * ac) * std::sqrt (e[k] + 1e-6f) * (x * c >= 0 ? 1.f : -1.f), y = (x * c + (geo - x * c) * .3f) * 1.25f; dc[k] += (y - dc[k]) * ad; io[k][j] = x + (y - dc[k] - x) * mix; } }
    }
};

struct Tape { // ToTape9 at its middle settings: encode, a touch of hysteresis, tape curve, head bump, decode, clip
    struct Ch { double iE = 0, cE = 1, aE = 0, iD = 0, cD = 1, aD = 0, hy = 0, last = 0, bump = 0, h[4] {}, a[4][8] {}, b[4][8] {}, ls = 0; bool p = false, n = false; } c[2]; int pos = 0;
    void run (float* L, float* R, int n, float amt, double sr) {
        const double os = sr / 44100, in = (.5 + .5 * amt) * 2, gin = in * in, out = 1 / std::pow (in, 1.1), f = std::min (.9, .5 / os), bd = .05 * (.5 + amt) / os, bm = .25 * (.4 + amt * 1.1); const int stages = std::min (3, std::max (1, (int) std::floor (std::log2 (os * 2 + 1e-6))));
        double A0[2], A2[2], B1[2], B2[2]; for (int k = 0; k < 2; ++k) { const double K = std::tan (kPi * 68.75 / sr * (k ? .9375 : 1)), q = .618033988749894848, nn = 1 / (1 + K / q + K * K); A0[k] = K / q * nn; A2[k] = -A0[k]; B1[k] = 2 * (K * K - 1) * nn; B2[k] = (1 - K / q + K * K) * nn; }
        float* io[2] = { L, R }; const double sq = .0618 / std::sqrt (os);
        for (int j = 0; j < n; ++j) { for (int k = 0; k < 2; ++k) { Ch& C = c[k]; double s = io[k][j] * gin;
                const auto dolby = [&] (double& iir, double& comp, double& avg, double g1, double g2, double amtD) { iir = iir * (1 - f) + s * f; double hp = (s - iir) * g1 + avg; avg = (s - iir) * g2; hp = std::max (-1., std::min (1., hp)); double d = std::abs (hp); if (d > 1e-12) { d /= std::max (1e-9, std::log (1 + 255 * d) / 2.40823996531); comp = comp * (1 - f) + d * f; s += hp * comp * amtD; } }; dolby (C.iE, C.cE, C.aE, 2.848, 1.152, 1);
                const double ap = (1 - std::abs (s)) * (1 - std::abs (s)) * .012; C.hy = std::max (-.011449, std::min (.011449, C.hy + s * std::abs (s))) * .999; s += C.hy * ap;
                double dark = s; const auto soft = [&] (double (*a)[8]) { for (int q = stages; q >= 1; --q) { const int len = 1 << q; a[q][pos & (len - 1)] = dark; double t = 0; for (int x = 0; x < len; ++x) t += a[q][x]; dark = t / len; } }; soft (C.a); double as = std::min (std::abs (C.ls - s) * .12 * os, 1.); as = std::min (1., 2 * as); s = s * (1 - as) + dark * as; C.ls = dark;
                double x = std::max (-2.305929007734908, std::min (2.305929007734908, s)); const double x2 = x * x; double e = x * x2; x -= e / 6; e *= x2; x += e / 69; e *= x2; x -= e / 2530.08; e *= x2; x += e / 224985.6; e *= x2; x -= e / 9979200; s = x; dark = s; soft (C.b); s = s * (1 - as) + dark * as;
                C.bump += s * bd; C.bump -= C.bump * C.bump * C.bump * sq; const double q1 = C.bump * A0[0] + C.h[0]; C.h[0] = -q1 * B1[0] + C.h[1]; C.h[1] = C.bump * A2[0] - q1 * B2[0]; const double q2 = q1 * A0[1] + C.h[2]; C.h[2] = -q2 * B1[1] + C.h[3]; C.h[3] = q1 * A2[1] - q2 * B2[1]; s += q2 * bm;
                dolby (C.iD, C.cD, C.aD, 2.628, 1.372, -1); s *= out; io[k][j] = (float) (s / std::sqrt (1 + .12 * s * s)); } ++pos; }
    }
};

struct Drive {
    Halfband up[2], dn[2]; double hp[2][6] {}, hl[2][6] {}, ho[2] {}, sl[2][40] {}, dc[2] {}, wet = 0; Tape tape; int kind = 0; bool on = false;
    static double fracture (double x, double density, double th) { x *= density; if (x > 1.5707963) return std::sin (x) * th + (1 - th); if (x < -1.5707963) return std::sin (x) * th - (1 - th); return std::sin (x); }
    double huge (int c, double x, double th, double at) {
        const double a = std::max (-1., std::min (1., x)), a2 = a * a, p3 = a * a2, p5 = p3 * a2, p7 = p5 * a2, p9 = p7 * a2, p11 = p9 * a2, p13 = p11 * a2;
        const double o[6] = { (4 * p3 - 3 * a) * -.36, (16 * p5 - 20 * p3 + 5 * a) * .2025, (64 * p7 - 112 * p5 + 56 * p3 - 7 * a) * -.1444, (256 * p9 - 576 * p7 + 432 * p5 - 120 * p3 + 9 * a) * .1225, (1024 * p11 - 2816 * p9 + 2816 * p7 - 1232 * p5 + 220 * p3 - 11 * a) * -.1024, (4096 * p13 - 13312 * p11 + 16640 * p9 - 9984 * p7 + 2912 * p5 - 364 * p3 + 13 * a) * .09 };
        double* pv = hp[c], *lm = hl[c]; for (int k = 0; k < 6; ++k) { const double s = std::abs (o[k] - pv[k]); pv[k] = o[k]; lm[k] += s < th ? at : -at; } for (int k = 0; k < 6; ++k) if (lm[k] > 1) for (int j = 0; j <= k; ++j) lm[j] = 1; for (int k = 0; k < 6; ++k) if (lm[k] < 0) for (int j = k; j < 6; ++j) lm[j] = 0; double ch = 0; for (int k = 0; k < 6; ++k) ch += o[k] * lm[k]; const double y = x + (ch + ho[c]) * .5; ho[c] = ch; return y; }
    double creature (int c, double x, double src, int stages) { for (int s = 0; s < stages; ++s) { x = (sl[c][s] + std::sin (sl[c][s] - x) * .5) * src; sl[c][s] = x * .5; } return stages & 1 ? -x : x; }
    // keeps the loudness about where it was, from measurements over all the drums (dB, in steps of an eighth)
    static float makeup (int k, float a) { static const float T[kDrive][9] = { /*T0*/ { 0.3f, -1.7f, -4, -5.3f, -5.8f, -6, -6.1f, -6.1f, -6 }, { 0.5f, -12.9f, -12.5f, -10.2f, -8, -6.1f, -4.4f, -3.1f, -1.8f }, { 0.2f, 9.4f, 3, 0, -1.4f, -3.6f, -3.6f, -4.6f, -5.1f }, { 0.8f, -2.1f, -4.7f, -4.9f, -4.7f, -4.4f, -4.2f, -4, -3.9f }, { 1.3f, 0.9f, 0.6f, 0.6f, 0.7f, 0.9f, 1.3f, 1.7f, 2.2f } /*T1*/ }; const float x = a * 8; const int i = std::min (7, (int) x); return std::pow (10.f, mixf (T[k][i], T[k][i + 1], x - i) / 20); }
    void run (float* L, float* R, int n, float amt, int want, double sr) {
        if (amt < .003f) { if (on) { *this = Drive(); } return; } if (kind != want) { *this = Drive(); kind = want; } on = true; const float mk = makeup (kind, amt);
        if (kind == DR_TAPE) { tape.run (L, R, n, amt, sr); for (int j = 0; j < n; ++j) { L[j] *= mk; R[j] *= mk; } return; }
        const double a = amt, os = 2 * sr / 44100, g = std::pow (10., a * 34 / 20), dens = .25 + a * 9.75, trim = .05 + a * .95, hc = .8 * .2 / std::max (.2, trim), th = .2 * .05 + .05, at = th * 8 / os, src = 1 - std::pow (1 - a, 5), w1 = std::min (1., a / .1); const int st = std::min (39, std::max (1, (int) ((.12 + a * a * 2) * std::sqrt (os)) + 1)); float* io[2] = { L, R };
        for (int c = 0; c < 2; ++c) { double w = wet; const double dw = (w1 - wet) / n; for (int j = 0; j < n; ++j) { w += dw; double x[2]; up[c].up (io[c][j], x[0], x[1]); for (auto& q : x) { double y; switch (kind) { case DR_TUBE: { const double z = q * g + .3; y = std::tanh (z) - .2913; dc[c] += (y - dc[c]) * .0005; y -= dc[c]; break; } case DR_HUGE: y = huge (c, q * trim, th, at) * hc * 5; break; case DR_CREATURE: y = creature (c, q, src, st); break; default: y = fracture (q, dens, .5); } q += (std::max (-4., std::min (4., y)) - q) * w; } io[c][j] = (float) dn[c].down (x[0], x[1]) * mk; } } wet = w1;
    }
};

struct Bits { // sample rate and word length fall together
    struct Ch { float cyc = 1, p0 = 0, p1 = 0, a[4] {}; } c[2]; float mix = 0;
    void run (float* L, float* R, int n, float amt, float sr, const float* d) { // d: rate, bits, smoothing
        if (amt < .003f && mix < 1e-3f) { mix = 0; return; } const float rate = std::min (sr, 26000 * std::exp2 (-std::pow (amt, .8f) * 4.1f + (d[0] - .5f) * 5)), step = rate / sr, bits = std::max (1.3f, std::min (15.f, 12 - 9 * amt + (d[1] - .5f) * 10)), lv = std::exp2 (bits - 1), lsb = 1 / lv, mu = 6.f, ln = std::log1p (mu), cut0 = 1 - std::exp (-6.2831853f * std::min (.45f * sr, rate * .55f) / sr), cut = d[2] < .5f ? mixf (1.f, cut0, d[2] * 2) : cut0, w1 = std::min (1.f, amt * 12), dm = (w1 - mix) / n, sm = d[2] > .5f ? std::exp2 ((.5f - d[2]) * 9) : 1; float* io[2] = { L, R };
        for (int j = 0; j < n; ++j) { mix += dm; for (int k = 0; k < 2; ++k) { Ch& C = c[k]; const float dry = io[k][j]; C.a[0] += (dry - C.a[0]) * cut; C.a[1] += (C.a[0] - C.a[1]) * cut; C.cyc += step; if (C.cyc >= 1) { C.cyc -= std::floor (C.cyc); C.p1 = C.p0; const float v = std::max (-1.f, std::min (1.f, C.a[1] * .8f)), u = std::copysign (std::log1p (mu * std::abs (v)) / ln, v), q = std::round (u * lv) * lsb; C.p0 = std::copysign ((std::exp (std::abs (q) * ln) - 1) / mu, q) * (1.25f + .6f * amt); }
                const float y = C.p1 + (C.p0 - C.p1) * std::min (1.f, C.cyc * 3); C.a[2] += (y - C.a[2]) * (.5f + .5f * cut) * sm; io[k][j] = dry + (C.a[2] - dry) * mix; } }
    }
};

struct FrameFft { // radix 2, tables made once
    static constexpr int N = 1024; float cs[N / 2], sn[N / 2], win[N]; FrameFft() { for (int i = 0; i < N / 2; ++i) { cs[i] = (float) std::cos (2 * kPi * i / N); sn[i] = (float) std::sin (2 * kPi * i / N); } for (int i = 0; i < N; ++i) win[i] = (float) std::sin (kPi * (i + .5) / N); }
    static const FrameFft& get() { static const FrameFft f; return f; }
    void run (float* re, float* im, int n, bool inv) const { for (int i = 1, j = 0; i < n; ++i) { int b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); } } for (int l = 2; l <= n; l <<= 1) { const int h = l >> 1, st = N / l; for (int k = 0; k < h; ++k) { const float x = cs[k * st], y = inv ? sn[k * st] : -sn[k * st]; for (int i = k; i < n; i += l) { const int q = i + h; const float u = re[q] * x - im[q] * y, v = re[q] * y + im[q] * x; re[q] = re[i] - u; im[q] = im[i] - v; re[i] += u; im[i] += v; } } } }
};
struct Codec {
    static constexpr int N = 512, H = 256; float in[2][N] {}, ola[2][N] {}, out[2][H] {}, hr[N] {}, hi[N] {}; int at = 0; bool on = false, held = false; double since = 0; float mix = 0; Rng rng;
    // left and right go through one transform together, as its real and imaginary part
    void frame (float amt, const float* d) { // d: detail, stutter, range
        const auto& F = FrameFft::get(); float re[N], im[N]; for (int i = 0; i < N; ++i) { const float w = F.win[i * 2]; re[i] = in[0][i] * w; im[i] = in[1][i] * w; }
        if (held && rng.uni() < std::max (0.f, std::min (.97f, amt * .55f + (d[1] - .5f) * 1.2f))) { for (int i = 0; i < N; ++i) { re[i] = hr[i] *= .82f; im[i] = hi[i] *= .82f; } }
        else { F.run (re, im, N, false); float m[H + 1], o[H + 1]; for (int k = 0; k <= H; ++k) { const int q = (N - k) & (N - 1); const float a = (re[k] * re[k] + im[k] * im[k] + re[q] * re[q] + im[q] * im[q]); m[k] = o[k] = a * std::sqrt (k + 1.f); } const int keep = std::max (2, (int) std::min (200.f, 46 * std::exp2 (-amt * 4.4f + (d[0] - .5f) * 6))); std::nth_element (o, o + keep, o + H + 1, [] (float a, float b) { return a > b; }); const float th = o[keep]; const int top = d[2] < .5f ? std::max (3, (int) (H * std::exp2 ((d[2] - .5f) * 11))) : H, bot = d[2] > .5f ? (int) ((d[2] - .5f) * 90) : 0;
            for (int k = 0; k <= H; ++k) { const int q = (N - k) & (N - 1); float g = 0; if (m[k] > th && k <= top && k >= bot) { const float a = std::sqrt (re[k] * re[k] + im[k] * im[k] + re[q] * re[q] + im[q] * im[q]) + 1e-12f; g = std::exp2 (std::round (std::log2 (a))) / a; } re[k] *= g; im[k] *= g; if (q != k) { re[q] *= g; im[q] *= g; } } std::memcpy (hr, re, sizeof hr); std::memcpy (hi, im, sizeof hi); held = true; }
        F.run (re, im, N, true); for (int i = 0; i < N; ++i) { const float w = F.win[i * 2] / N; ola[0][i] += re[i] * w; ola[1][i] += im[i] * w; } for (int c = 0; c < 2; ++c) { std::memcpy (out[c], ola[c], sizeof out[c]); std::memmove (ola[c], ola[c] + H, sizeof (float) * H); std::memset (ola[c] + H, 0, sizeof (float) * H); std::memmove (in[c], in[c] + H, sizeof (float) * H); }
    }
    void run (float* L, float* R, int n, float amt, double t, double dt, const float* d, float dryWet) {
        if (amt < .003f) { if (on) *this = Codec(); return; } if (! on) { on = true; rng.seed (77); } const float hide = (float) (H * 2 * dt);
        for (int j = 0; j < n; ++j) { const float tt = (float) (t + j * dt), fade = clamp01 ((tt - hide) / .006f) * dryWet, feed = clamp01 ((tt - .0025f) / .004f); in[0][H + at] = L[j] * feed; in[1][H + at] = R[j] * feed; const float a = out[0][at], b = out[1][at]; L[j] = L[j] * (1 - fade) + a * fade * (1.1f + .3f * amt); R[j] = R[j] * (1 - fade) + b * fade * (1.1f + .3f * amt); if (++at >= H) { at = 0; frame (amt, d); } }
    }
};

struct Squash {
    double sp[2] { 1000, 1000 }, co[2] { 1, 1 }; bool flip = false, on = false; SoftClip clip[2]; float mix = 0;
    static float makeup (float a) { static const float T[9] = { /*S0*/ 0.3f, -0.2f, 0.2f, 1.3f, 2.3f, 3.3f, 4.5f, 5.5f, 6.1f /*S1*/ }; const float x = a * 8; const int i = std::min (7, (int) x); return std::pow (10.f, mixf (T[i], T[i + 1], x - i) / 20); }
    void run (float* L, float* R, int n, float amt, double sr, float fast = .5f, float slow = 1) { // slow: how long it holds on, 1 is as good as forever
        if (amt < .003f && mix < 1e-3f) { if (on) *this = Squash(); return; } on = true; const double os = sr / 44100, A = amt * .92, th = 1 - (1 - (1 - A) * (1 - A)) * .9, at = (std::pow (.34, 4) * 100000 + 10) * os, rl = (std::pow (.3, 5) * 2000000 + 20) * os * (fast == .5f ? 1 : std::exp2 ((fast - .5f) * 6)), pre = 1 / th, mk = std::sqrt (1 / th) * makeup (amt); const float w1 = std::min (1.f, amt * 10), dm = (w1 - mix) / n;
        const double leak = slow > .995f ? 0 : 1 / (.006 * std::exp2 (8. * slow) * sr); for (int j = 0; j < n; ++j) { mix += dm; const double l = L[j] * pre, r = R[j] * pre, x = std::max (std::abs (l), std::abs (r)); double& s = sp[flip], &c = co[flip]; if (x > th) { const double v = th / x, a = std::sqrt (std::abs (s)); c = (c * (a - 1) + std::max (v, th)) / a; s = std::min (rl * 4, (s * (s - 1) + rl) / s); } else { c = (c * (s * s - 1) + 1) / (s * s); s = (s * (s - 1) + at) / s; } s = std::max (1.5, s); if (leak > 0) c += (1 - c) * leak; const double g = c * c * mk; flip = ! flip; const float y0 = (float) (clip[0] (l * g * .7) * 1.43), y1 = (float) (clip[1] (r * g * .7) * 1.43); L[j] += (y0 - L[j]) * mix; R[j] += (y1 - R[j]) * mix; }
    }
};

struct Donut {
    double lo[2] {}, ba[2] {}, bz[5] { 0, 0, 0, 0, 1 }, mn = 0, f = 0; bool on = false; // C, B, A, now, clock
    void run (float* L, float* R, int n, float cut, float res, float open, double sr, float slow = .5f) { // cut: 0 open .. 1 closed
        const double os = sr / 44100, bR = std::pow (1 - .62, 6) / os * 3, sR = std::pow (1 - .5, 6) / os * .5 * (slow == .5f ? 1 : std::exp2 ((.5f - slow) * 8)), C = 1 - cut * .97, fq = std::pow (C, os + 1) * 1.225, mvF = open * 1.15, q = std::max (.02, std::pow (1 - res * .93, 2)); if (! on) { on = true; f = fq; lo[0] = lo[1] = ba[0] = ba[1] = mn = 0; bz[0] = bz[1] = bz[2] = bz[3] = 0; bz[4] = 1; }
        const double df = (fq - f) / n, mk = (1 + cut * (1.9 - 1.1 * open)) / std::pow (q, .32); float* io[2] = { L, R };
        for (int j = 0; j < n; ++j) { f += df; mn = std::max (mn - sR, (double) std::max (std::abs (L[j]), std::abs (R[j]))); bz[4] += bR; bz[3] += mn * bR; if (bz[4] > 1) { bz[4] -= 1; bz[0] = bz[1]; bz[1] = bz[2]; bz[2] = bz[3]; bz[3] = 0; } const double u = bz[4], cb = bz[0] * (1 - u) + bz[1] * u, bA = bz[1] * (1 - u) + bz[2] * u, env = (bz[1] + cb * (1 - u) + bA * u) * .5; const double mf = std::min (1.2, std::max (.004 / os, f + env * mvF)), mr = std::max (.02, std::min (1., q));
            for (int c = 0; c < 2; ++c) { lo[c] += mf * ba[c]; ba[c] += mf * (mr * io[c][j] - lo[c] - mr * ba[c]); ba[c] = std::max (-8., std::min (8., ba[c])); lo[c] = std::max (-8., std::min (8., lo[c])); io[c][j] = (float) ((lo[c] - std::sin (ba[c] * .5)) * mk); } }
    }
    void off() { on = false; }
};

struct Tank { // three springs, each a chain of stretched all-passes inside a loop: a low chirp and a high one
    static constexpr int S = 80, MK = 32, HF = 48; std::vector<float> ap, hf, lA, lB; int K = 8, pos = 0, w = 0, cap = 0; float fb[4] {}, fbH[4] {}, len[4] {}, ph = 0, lp[4] {}, lpH[4] {}, a1 = 0, a2 = 0, hpS = 0, in1 = 0; double sr = 48000; bool on = false; float e = 0; FastNoise nz;
    void prepare (double s) { sr = s; K = std::max (2, std::min (MK, (int) std::lround (9.5 * s / 44100))); ap.assign ((size_t) (S * MK * 4), 0); hf.assign (HF * 4, 0); cap = 1; while (cap < s * .13) cap <<= 1; lA.assign ((size_t) cap * 4, 0); lB.assign ((size_t) cap * 4, 0); static const float det[4] = { 1, 1.071f, .932f, 1 }; for (int i = 0; i < 4; ++i) { const double sec = .0555 * det[i]; len[i] = (float) (sec * s); fb[i] = i < 3 ? (float) std::pow (10., -3 * sec / 2.1) : 0; fbH[i] = i < 3 ? (float) std::pow (10., -3 * sec * .5 / 1.26) : 0; } a1 = 1 - (float) std::exp (-2 * kPi * 3000 / s); a2 = 1 - (float) std::exp (-2 * kPi * std::min (6000., s * .45) / s); clear(); }
    void clear() { std::fill (ap.begin(), ap.end(), 0.f); std::fill (hf.begin(), hf.end(), 0.f); std::fill (lA.begin(), lA.end(), 0.f); std::fill (lB.begin(), lB.end(), 0.f); std::memset (lp, 0, sizeof lp); std::memset (lpH, 0, sizeof lpH); pos = w = 0; on = false; e = hpS = in1 = 0; }
    float peak() const { return e; }
    void run (float x, float& l, float& r) {
        // band-limit and warm the input as the original does before the springs
        hpS += (x - hpS) * (float) (2 * kPi * 90 / sr); x -= hpS; in1 += (x - in1) * a2; x = in1 * 2.2f / std::sqrt (1 + in1 * in1 * 3); ph += (float) (.37 / sr); if (ph >= 1) ph -= 1; const float md = sinTurn (ph) * .0004f * (float) sr + nz() * .3f;
        alignas (16) float ta[4], tb[4]; const int m = cap - 1; for (int i = 0; i < 4; ++i) { const float d = len[i] + md; const int q = (int) d; const float f = d - q; const float* b = lA.data(); ta[i] = b[((w - q) & m) * 4 + i] * (1 - f) + b[((w - q - 1) & m) * 4 + i] * f; const float d2 = len[i] * .43f; const int q2 = (int) d2; const float f2 = d2 - q2; const float* c = lB.data(); tb[i] = c[((w - q2) & m) * 4 + i] * (1 - f2) + c[((w - q2 - 1) & m) * 4 + i] * f2; }
        const F4 A (.62f), X (x); F4 u = X + F4::load (fb) * F4::load (ta); float* s = ap.data() + pos * 4; for (int k = 0; k < S; ++k, s += MK * 4) { const F4 o = F4::load (s), nw = u - A * o; u = A * nw + o; nw.store (s); }
        F4 z = F4::load (lp); z = z + (u - z) * F4 (a1); z.store (lp); z.store (lA.data() + ((w + 1) & m) * 4); const F4 AH (-.62f); F4 h = X * F4 (.3f) + F4::load (fbH) * F4::load (tb); float* t = hf.data(); for (int k = 0; k < HF; ++k, t += 4) { const F4 y = AH * h + F4::load (t); (h - AH * y).store (t); h = y; }
        F4 zh = F4::load (lpH); zh = zh + (h - zh) * F4 (a2); zh.store (lpH); zh.store (lB.data() + ((w + 1) & m) * 4); w = (w + 1) & m; pos = pos + 1 >= K ? 0 : pos + 1; float o[4]; (z + zh * F4 (.26f)).store (o); l = (o[0] * .95f + o[1] * .42f + o[2] * .05f) * .62f; r = (o[0] * .05f + o[1] * .55f + o[2] * .95f) * .62f; e = std::max (std::abs (l) + std::abs (r), e * .9999f);
    }
};

// The settings behind each effect, for every drum. In the middle, or wherever kDeepDef says, they change nothing. The order must match DEEP in ui/model.js
enum Deep { D_RING_DROP, D_RING_EDGE, D_RING_LOW, D_DRV_PUSH, D_DRV_TONE, D_DRV_LOW, D_DRV_MIX, D_CR_A, D_CR_B, D_CR_C, D_CR_LOW, D_CR_MIX, D_SQ_ATT, D_SQ_REL, D_SQ_LOW, D_SQ_MIX, D_FL_FOLLOW, D_FL_TIME, D_FL_SLOPE,
    D_EC_REP, D_EC_TONE, D_EC_CUT, D_EC_WIDTH, D_EC_WANDER, D_EC_SHIFT, D_RM_SIZE, D_RM_DECAY, D_RM_PRE, D_RM_TONE, D_RM_CUT, D_RM_WIDTH, D_RM_MOVE, D_SG_DECAY, D_SG_TENSION, D_SG_LENGTH, D_SG_DRIP, D_SG_TONE, D_SG_DRIVE, D_SG_WIDTH, D_SG_COUNT, kDeep0, D_SK_SIZE = kDeep0, D_SK_SLIDE, D_SK_HOLES, D_SK_SPREAD, D_SK_END, kDeep }; // kDeep0: how many there were before version 7
constexpr float kDeepDef[kDeep] = { .5f, .5f, 0, .5f, .5f, 0, 1, .5f, .5f, .5f, 0, 1, .5f, 1, 0, 1, .5f, .5f, 1, .5f, .5f, .5f, 1, 0, .5f, .35f, .35f, 0, .55f, .4f, .8f, .15f, .45f, .35f, .6f, .6f, .5f, .25f, .7f, .5f, .5f, .5f, 0, 0, 0 };

// The Spring effect: swiezo's tank with all its controls, one for each drum that wants it.
// A sound runs through a long chain of stretched all-passes, which let low tones through first and hold back the ones near the top: the chirp.
// Then it bounces back and forth, and each round chirps some more.
struct SpringCtl { float decay = .5f, tension = .4f, length = .55f, drip = .55f, tone = .5f, drive = .2f, width = .7f, count = 1; }; // all 0 to 1. count: one, two or three springs
struct Spring {
    static constexpr int S = 128, MK = 40, HF = 48; std::vector<float> ap, hf, lA, lB; int K = 9, st = 88, pos = 0, w = 0, cap = 0; float a = .6f, len[4] {}, fb[4] {}, fbH[4] {}, lp[4] {}, lpH[4] {}, pl[4] {}, pr[4] {}; float ph = 0, hp1 = 0, hp2 = 0, in1 = 0, in2 = 0, e = 0, g = 0, gT = 1, al = .3f, ah = .5f, ai = .3f, dg = 1, dc = 1, hIn = .3f, hOut = .22f; double sr = 48000; bool on = false; FastNoise nz; struct Peak { float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0; float run (float x) { const float y = b0 * x + x1; x1 = b1 * x - a1 * y + x2; x2 = b2 * x - a2 * y; return y; } } pkL, pkR; int wantK = 9, wantS = 88;
    void prepare (double s) { sr = s; ap.assign ((size_t) (S * MK * 4), 0); hf.assign (HF * 4, 0); cap = 1; while (cap < s * .16) cap <<= 1; lA.assign ((size_t) cap * 4, 0); lB.assign ((size_t) cap * 4, 0); for (auto& l : len) l = 0; clear(); }
    void clear() { std::fill (ap.begin(), ap.end(), 0.f); std::fill (hf.begin(), hf.end(), 0.f); std::fill (lA.begin(), lA.end(), 0.f); std::fill (lB.begin(), lB.end(), 0.f); for (int i = 0; i < 4; ++i) lp[i] = lpH[i] = 0; pkL = pkR = Peak(); pos = w = 0; on = false; e = hp1 = hp2 = in1 = in2 = 0; g = 1; again(); }
    void again() { ph = 0; nz = FastNoise(); } // the same start every time
    static float decaySec (float x) { return .5f * std::exp2 (4.32f * x); } // half a second to ten
    void set (const SpringCtl& c, int n) { // once per block
        const float s = (float) sr; wantK = std::max (2, std::min (MK, (int) std::lround ((15.5f - 10 * c.tension) * s / 44100))); wantS = std::max (24, std::min (S, 4 * (int) std::lround ((46 + 80 * c.drip) / 4))); if (wantK == K && wantS == st) gT = 1; else { gT = 0; if (g < .02f || ! on) { K = wantK; st = wantS; pos = 0; std::fill (ap.begin(), ap.end(), 0.f); gT = 1; } } a = .5f + .22f * c.drip;
        const float hz = 1500 * std::exp2 (2.4f * c.tone), rt = decaySec (c.decay); static const float det[3] = { 1, 1.071f, .932f }, pan[3] = { -1, .15f, 1 }; const int cnt = 1 + (int) std::lround (std::min (1.f, std::max (0.f, c.count)) * 2); const float nrm = 1 / std::sqrt ((float) cnt);
        for (int i = 0; i < 4; ++i) { const bool u = i < cnt; const float sec = (.026f + .075f * c.length) * det[i % 3], to = sec * s; len[i] = len[i] <= 0 || ! on ? to : len[i] + (to - len[i]) * std::min (1.f, n / (.09f * s)); fb[i] = u ? std::pow (10.f, -3 * sec / rt) : 0; fbH[i] = u ? std::pow (10.f, -3 * sec * .5f / (rt * .6f)) : 0; const float p = cnt == 1 ? 0 : pan[i % 3] * c.width; pl[i] = u ? (1 - p) * .5f * nrm : 0; pr[i] = u ? (1 + p) * .5f * nrm : 0; }
        al = 1 - std::exp (-6.2831853f * hz / s); ah = 1 - std::exp (-6.2831853f * std::min (hz * 2, s * .45f) / s); ai = 1 - std::exp (-6.2831853f * std::min (hz * 1.4f, s * .45f) / s); dg = 1 + c.drive * 7; dc = 1 / std::sqrt (dg); hIn = .16f + .3f * c.drip; hOut = .1f + .3f * c.drip;
        const float w0 = 6.2831853f * hz * .45f / s, A = 1.189f, q = std::sin (w0) / 1.6f, cs = std::cos (w0), n0 = 1 / (1 + q / A); for (auto* k : { &pkL, &pkR }) { k->b0 = (1 + q * A) * n0; k->b1 = -2 * cs * n0; k->b2 = (1 - q * A) * n0; k->a1 = -2 * cs * n0; k->a2 = (1 - q / A) * n0; } }
    void run (float x, float& l, float& r) {
        const float nv = nz(); x += nv * 1e-15f; hp1 += (x - hp1) * (float) (6.2831853 * 90 / sr); x -= hp1; hp2 += (x - hp2) * (float) (6.2831853 * 90 / sr); x -= hp2; in1 += (x - in1) * ai; in2 += (in1 - in2) * ai; x = in2 * dg + 1e-15f; x = x / std::sqrt (1 + x * x) * dc; ph += (float) (.37 / sr); if (ph >= 1) ph -= 1; const float md = sinTurn (ph) * .0004f * (float) sr + nv * .3f; g += (gT - g) * (float) (1 / (.004 * sr));
        alignas (16) float ta[4], tb[4]; const int m = cap - 1; for (int i = 0; i < 4; ++i) { const float d = len[i] + md; const int q = (int) d; const float f = d - q; const float* b = lA.data(); ta[i] = b[((w - q) & m) * 4 + i] * (1 - f) + b[((w - q - 1) & m) * 4 + i] * f; const float d2 = len[i] * .43f; const int q2 = (int) d2; const float f2 = d2 - q2; const float* c = lB.data(); tb[i] = c[((w - q2) & m) * 4 + i] * (1 - f2) + c[((w - q2 - 1) & m) * 4 + i] * f2; }
        const F4 A (a), X (x), FB = F4::load (fb); F4 u = X + FB * F4::load (ta); float* s = ap.data() + pos * 4; for (int k = 0; k < st; ++k, s += MK * 4) { const F4 o = F4::load (s), nw = u - A * o; u = A * nw + o; nw.store (s); } u = u * F4 (g);
        F4 z = F4::load (lp); z = z + (u - z) * F4 (al); z.store (lp); z.store (lA.data() + ((w + 1) & m) * 4); const F4 AH (-.62f); F4 h = X * F4 (hIn) + F4::load (fbH) * F4::load (tb); float* t = hf.data(); for (int k = 0; k < HF; ++k, t += 4) { const F4 y = AH * h + F4::load (t); (h - AH * y).store (t); h = y; }
        F4 zh = F4::load (lpH); zh = zh + (h - zh) * F4 (ah); zh.store (lpH); zh.store (lB.data() + ((w + 1) & m) * 4); w = (w + 1) & m; pos = pos + 1 >= K ? 0 : pos + 1; const F4 o = z + zh * F4 (hOut); l = pkL.run (vsum (o * F4::load (pl))) * 1.6f; r = pkR.run (vsum (o * F4::load (pr))) * 1.6f; e = std::max (std::abs (l) + std::abs (r), e * .9999f);
    }
};

// The Space effect: one room for one drum. Early reflections, four diffusers and eight delay lines that feed each other
struct Room {
    std::vector<float> pre, ap[4], ln; int cap = 0, capP = 0, w = 0, wp = 0, wa[4] {}, la[4] {}; float len[8] {}, g[8] {}, lp[8] {}, hpL = 0, hpR = 0, e = 0, lfo = 0, preT = 0; double sr = 48000; bool on = false;
    void prepare (double s) { sr = s; cap = 1; while (cap < s * .142) cap <<= 1; capP = 1; while (capP < s * .26) capP <<= 1; ln.assign ((size_t) cap * 8, 0); pre.assign ((size_t) capP, 0); for (int k = 0; k < 4; ++k) ap[k].assign ((size_t) (s * .019) + 4, 0); for (auto& l : len) l = 0; clear(); }
    void clear() { std::fill (ln.begin(), ln.end(), 0.f); std::fill (pre.begin(), pre.end(), 0.f); for (int k = 0; k < 4; ++k) { std::fill (ap[k].begin(), ap[k].end(), 0.f); wa[k] = 0; } for (auto& x : lp) x = 0; hpL = hpR = e = 0; w = wp = 0; on = false; again(); }
    void again() { lfo = 0; }
    static float decaySec (float x) { return .15f * std::exp2 (6.4f * x); }  // 0.15 to 12.7 s
    static float scaleOf (float x) { return .16f * std::exp2 (3.45f * x); } // a cupboard to a cathedral
    // in: two channels, added to. d: the settings from D_RM_SIZE on
    void run (const float* L, const float* R, float gain, const float* d, float* oL, float* oR, int n) {
        static const float base[8] = { .0297f, .0371f, .0411f, .0437f, .0533f, .0599f, .0671f, .0733f }, dif[4] = { .0047f, .0073f, .0109f, .0031f }, tap[6] = { .0071f, .0113f, .0173f, .0229f, .0311f, .0397f }, tg[6] = { .8f, -.7f, .55f, -.45f, .35f, .3f };
        const float s = (float) sr, sc = scaleOf (d[0]), rt = decaySec (d[1]), pd = d[2] * d[2] * .2f * s, damp = 1 - std::exp (-6.2831853f * std::min (s * .45f, 1100 * std::exp2 (3.8f * d[3])) / s), hc = 1 - std::exp (-6.2831853f * 18 * std::exp2 (5.4f * d[4]) / s), wd = d[5] * 1.2f, mv = d[6] * d[6] * .0011f * s, k0 = std::min (1.f, n / (.06f * s)); const bool jump = ! on || len[0] <= 0;
        for (int k = 0; k < 8; ++k) { const float to = base[k] * sc * s; len[k] = jump ? to : len[k] + (to - len[k]) * k0; g[k] = std::pow (10.f, -3 * base[k] * sc / rt); } for (int k = 0; k < 4; ++k) la[k] = std::max (8, std::min ((int) ap[k].size() - 1, (int) (dif[k] * std::sqrt (sc) * s * 1.3f))); if (jump) preT = pd; const float ts = std::min (1.f, sc) * s;
        const float nrm = 1.35f * std::pow (std::max (.02f, rt / (.05f * sc)), -.34f), early = .42f * std::exp (-rt * .25f); on = true; const int m = cap - 1, mp = capP - 1;
        for (int j = 0; j < n; ++j) {
            const float mid = (L[j] + R[j]) * .5f * gain, sd = (L[j] - R[j]) * .5f * gain; pre[(size_t) wp] = mid; preT += (pd - preT) * .0004f; const int p0 = (int) preT; float x = pre[(size_t) ((wp - p0) & mp)], eL = 0, eR = 0; for (int k = 0; k < 6; ++k) (k & 1 ? eR : eL) += pre[(size_t) ((wp - p0 - 1 - (int) (tap[k] * ts)) & mp)] * tg[k]; wp = (wp + 1) & mp;
            for (int k = 0; k < 4; ++k) { auto& b = ap[k]; const int c = (int) b.size(); int q = wa[k] - la[k]; if (q < 0) q += c; const float o = b[(size_t) q], u = x - .62f * o; b[(size_t) wa[k]] = u; if (++wa[k] >= c) wa[k] = 0; x = o + .62f * u; }
            lfo += .62f / s; if (lfo >= 1) lfo -= 1; const float m1 = sinTurn (lfo) * mv, m2 = sinTurn (lfo * 1 + .31f) * mv; float t[8], sum = 0; for (int k = 0; k < 8; ++k) { const float a = std::max (2.f, len[k] + (k & 1 ? m1 : -m2) + mv); const int q = (int) a; const float f = a - q, *b = ln.data(); t[k] = b[((w - q) & m) * 8 + k] * (1 - f) + b[((w - q - 1) & m) * 8 + k] * f; sum += t[k]; } sum *= .25f;
            float* o = ln.data() + (size_t) w * 8; for (int k = 0; k < 8; ++k) { lp[k] += ((t[k] - sum) * g[k] - lp[k]) * damp; o[(k + 3) & 7] = lp[k] + x * (k & 1 ? -.35f : .35f) + sd * (k & 2 ? .2f : -.2f); } w = (w + 1) & m;
            float a = (t[0] - t[2] + t[4] - t[6]) * .5f * nrm + eL * early, b = (t[1] - t[3] + t[5] - t[7]) * .5f * nrm + eR * early; hpL += (a - hpL) * hc; hpR += (b - hpR) * hc; a -= hpL; b -= hpR; const float mm = (a + b) * .5f, ss = (a - b) * .5f * wd; oL[j] = mm + ss; oR[j] = mm - ss; e = std::max (std::abs (oL[j]) + std::abs (oR[j]), e * .9999f); }
    }
};

// what is kept of the sound around an effect: its lows, a tilt of its tone, and how much of the effect is mixed in
struct Around {
    float dl[2] {}, wl[2] {}, d2[2] {}, w2[2] {}, t[2] {}, p[2] {}, q[2] {}; float keepL[32], keepR[32];
    static void tilt (float* L, float* R, int n, float* z, float x, double dt, bool undo) { const float a = 1 - (float) std::exp (-2 * kPi * 1100 * dt), db = (x - .5f) * (undo ? -22.f : 22.f), hi = std::pow (10.f, db / 40), lo = 1 / hi; float* io[2] = { L, R }; for (int c = 0; c < 2; ++c) for (int j = 0; j < n; ++j) { z[c] += (io[c][j] - z[c]) * a; io[c][j] = z[c] * lo + (io[c][j] - z[c]) * hi; } }
    bool before (float* L, float* R, int n, float low, float mix) { const bool need = low > .01f || mix < .99f; if (need) { std::memcpy (keepL, L, sizeof (float) * (size_t) n); std::memcpy (keepR, R, sizeof (float) * (size_t) n); } return need; }
    void after (float* L, float* R, int n, float low, float mix, double dt) { float* io[2] = { L, R }; const float* k[2] = { keepL, keepR }; const float a = low > .01f ? 1 - (float) std::exp (-2 * kPi * 45 * std::exp2 (low * 3.6f) * dt) : 0; for (int c = 0; c < 2; ++c) for (int j = 0; j < n; ++j) { float y = io[c][j]; const float x = k[c][j]; if (a > 0) { dl[c] += (x - dl[c]) * a; d2[c] += (dl[c] - d2[c]) * a; wl[c] += (y - wl[c]) * a; w2[c] += (wl[c] - w2[c]) * a; y += d2[c] - w2[c]; } io[c][j] = x + (y - x) * mix; } }
};

// The first moments of a hit get stuck, as on a scratched CD. Then it stops dead, or carries on as if nothing had happened.
// It keeps what the drum has played so far and reads slices of that, while the drum goes on unheard
struct Skip {
    static constexpr int kCap = 16384; float* bl = nullptr, *br = nullptr; bool on = false; int rec = 0, len = 0, i = 0, at = 0, k = 0, state = 0; float gl = 1, gr = 1, lv = 1, over = 0; Rng rng;
    void start (float* buf, uint64_t seed) { bl = buf; br = buf + kCap; on = true; rec = i = k = at = state = 0; len = 0; gl = gr = lv = 1; over = 0; rng.seed (seed); }
    static float seconds (int kind, float x) { return kind == 1 ? .0022f * std::exp2 (3.6f * x) : kind == 2 ? .006f * std::exp2 (3 * x) : .018f * std::exp2 (3 * x); }
    static int count (int kind, float amt) { return 1 + (int) std::lround (std::pow (amt, 1.3f) * (kind == 1 ? 47 : kind == 2 ? 23 : 15)); }
    bool busy() const { return on && state < 2; }
    void run (float* L, float* R, int n, float amt, int kind, const float* d, float sr) { // d: size, slide, holes, spread, end
        if (! on) return; const float slide = (d[1] - .5f) * (kind == 1 ? .16f : .6f); if (len == 0) len = size (kind, d[0], sr);
        for (int j = 0; j < n; ++j) {
            if (rec < kCap) { bl[rec] = L[j]; br[rec] = R[j]; ++rec; }
            if (state == 1) { const float e = std::min (1.f, std::min ((i + 1) * .125f, (len - i) * .0416f)) * lv; const int q = at + i; const float a = q < rec ? bl[q] : 0, b = q < rec ? br[q] : 0; L[j] = a * e * gl; R[j] = b * e * gr; }
            else if (state == 2) { over += (d[4] - over) * .004f; L[j] *= over; R[j] *= over; }
            else if (len - i < 24) { const float e = (len - i) * .0416f; L[j] *= e; R[j] *= e; }
            if (state < 2 && ++i >= len) { i = 0; if (++k > count (kind, amt) || amt < .003f) { state = 2; over = 0; continue; } state = 1; len = std::max (24, std::min (kCap - 1, (int) (size (kind, d[0], sr) * std::exp2 (slide * std::min (k, 24)))));
                at = kind == 2 ? (int) (rng.uni() * std::max (0, std::min (rec - len, 6 * len))) : 0; lv = rng.uni() < d[2] ? 0 : std::max (.35f, 1 - .02f * k); const float p = rng.bi() * d[3]; gl = std::min (1.f, 1 - p); gr = std::min (1.f, 1 + p); }
        }
    }
    static int size (int kind, float x, float sr) { return std::max (24, std::min (kCap - 1, (int) (seconds (kind, x) * sr))); }
};

struct DrumFx { Skip skip; Shaper shape; Ring ring; Drive drive; Bits bits; Codec codec; Squash squash; Donut donut; Around ar[4]; };
} // namespace cip
