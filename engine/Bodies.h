// Bodies: the ringing part of a drum, when it is not the modal one in Engine.h.
//
//   FmBody    one tone shaking another, plus partials that shake their own pitch (loopback FM, after Smyth and Hsu)
//   Loop      eight moving delays that feed each other through distortion
//   Signal    not a drum at all: a sine pip, mains hum or modem chirps, switched on and off instead of struck
//   Plate     metal whose overtones push each other through stiff points, so it brightens after the hit. Solved with a
//             scalar auxiliary variable (after Bilbao, Ducceschi and Zama), which cannot blow up however hard it is hit
#pragma once
#include "Core.h"

namespace cip {

struct FmBody {
    struct Ctl { float f0 = 100, mat = 0, grit = 0, self = 0, hard = 1, drop = 0, t = 0; }; // drop: pitch fall right now, 0..; t: seconds since the hit
    double c[3] {}, m = 0; float o = 0, f = 0, I = 0, b = 0, r = 1; bool on = false;
    void reset() { c[0] = c[1] = c[2] = m = 0; o = 0; on = false; }
    static float ratio (float mat) { static const float R[8] = { .5f, 1, 1.4142f, 2, 2.76f, 3.5f, 5.4f, 7.1f }; const float x = clamp01 (mat) * 7; const int i = std::min (6, (int) x); return R[i] * std::pow (R[i + 1] / R[i], x - i); }
    static float selfB (const Ctl& k) { return k.self * .93f * std::exp (-k.t / (.1f + .5f * k.self)); }
    // env follows the amplitude; the overtones fade faster than the tone, like anything that is struck
    void run (const Ctl& k, const float* env, float top, float* out, int n, float sr) {
        const float B = selfB (k), q = std::sqrt (1 - B * B), f1 = std::min (sr * .4f, k.f0 * (1 + k.drop)), r1 = ratio (k.mat), room = std::max (.05f, (sr * .44f / f1 - 1) / r1 - 1), inv = top > 1e-6f ? 1 / top : 0;
        const float I1 = std::min (room, .25f * std::exp2 (k.grit * 5.6f) * std::pow (k.hard, .8f)), fb = k.grit * k.grit * 1.35f; if (! on) { on = true; f = f1; I = I1; b = B; r = r1; }
        const float s = 1.f / n, df = (f1 - f) * s, dI = (I1 - I) * s, db = (B - b) * s, dr = (r1 - r) * s, R2 = mixf (1.59f, 2.76f, k.mat), R3 = mixf (2.14f, 5.4f, k.mat), a2 = k.self * .62f, a3 = k.self * .45f, unit = 1.f / std::sqrt (1 + a2 * a2 + a3 * a3), qq = q / sr, k1 = 1 / 6.2831853f;
        for (int j = 0; j < n; ++j) {
            f += df; I += dI; b += db; r += dr; const float E = std::min (1.3f, env[j] * inv), b2 = b * b, g = 1 / std::sqrt (1 - b2), w = f * qq; m += f * r / sr; if (m >= 1) m -= std::floor (m); c[0] += w; c[1] += std::min (.45f, w * R2); c[2] += std::min (.45f, w * R3); for (auto& x : c) if (x >= 1) x -= 1;
            o = sinTurn (m + 4 + fb * o * k1); const float ie = I * E * E; const auto lb = [&] (double turns) { const float cs = sinTurn (turns + .25); return ((2 * b + cs * (1 + b2)) / (1 + b2 + 2 * b * cs) - b) * g; };
            float y = lb (c[0] + 6 + ie * o * k1); if (a2 > .01f) y += a2 * lb (c[1] + 1) + a3 * lb (c[2] + 1); out[j] = y * env[j] * unit;
        }
    }
    static float level (const Ctl&) { return .7071f; }     // rms of a steady tone at envelope 1
};

struct Loop {
    static constexpr int K = 8, kLen = 4096;
    struct Ctl { float f0 = 100, mat = .5f, grit = .5f, move = 0, hard = 1, ct = .5f, tail = .2f, seed = 0; bool back = false; };
    alignas (16) float g[K] {}, lp[K] {}, dc[K] {}, pan[K] {}; float d[K] {}, D[K] {}, ph[K] {}, rate[K] {}; int w = 0; float a = 0, e = 0, sp = 0; bool on = false; Rng rng; float kick = 0;
    void reset (float* buf, Rng& r, const Ctl& c, float sr) { std::memset (buf, 0, sizeof (float) * K * kLen); for (int k = 0; k < K; ++k) { lp[k] = dc[k] = 0; ph[k] = r.uni(); rate[k] = (.5f + 29 * r.uni() * r.uni()) / sr; pan[k] = (k & 1 ? 1.f : -1.f) * (.4f + .6f * r.uni()); } w = 0; a = e = sp = 0; on = true; rng.seed (r.next()); aim (c, sr); for (int k = 0; k < K; ++k) d[k] = D[k]; }
    void strike (float str) { a = std::max (a, str); e = 1; sp = 0; kick = str; }
    void aim (const Ctl& c, float sr) { // skin keeps the lines in tune with each other, metal scatters them
        static const float tuned[K] = { 1, 1, .5f, 1, 1, .5f, 1, .5f }; const float base = std::min ((float) kLen * .4f, sr / c.f0); for (int k = 0; k < K; ++k) { const float u = hash01 (k * 5.31f + c.seed * 23); D[k] = std::max (2.5f, base * tuned[k] * std::exp2 ((u - .75f) * 3.4f * c.mat * c.mat + (u - .5f) * .02f)); g[k] = std::exp (-D[k] / (c.tail * sr)) * (c.grit > .7f && k < 2 ? 1 + (c.grit - .7f) * .1f : 1.f); } }
    // hold: a level to keep the loop at (backwards hits); otherwise only the strike feeds it
    void run (const Ctl& c, float* buf, const float* hold, float* out, float* side, int n, float sr) {
        aim (c, sr); const float drive = 1 + 6 * c.grit * c.grit, inv = 1 / drive, lpc = .55f + .4f * c.ct, th = .25f + 1.1f * hash01 (c.seed * 3.9f), co = std::cos (th), si = std::sin (th), da = std::exp (-1 / ((.002f + .012f * (1 - c.ct)) * sr)), de = std::exp (-1 / ((.03f + .15f * c.tail) * sr)), sweep = (hash01 (c.seed * 8.1f) < .5f ? 1.f : -1.f) * (.04f + .75f * c.move), md = .002f + .12f * c.move, body = 1 - c.mat * .75f, ns = .25f + .75f * c.mat; const F4 GI (inv), DR (drive), LP (lpc);
        const float feed = std::sqrt (std::max (.01f, 1 - g[0] * g[0])) * .8f; // with a lot of grit the first two lines feed back more than they lose
        for (int j = 0; j < n; ++j) {
            sp += c.f0 * (1 + 5 * a) / sr; if (sp >= 1) sp -= std::floor (sp); float x = (sinTurn (sp) * std::sqrt (a) * body + rng.bi() * a * ns) * (.4f + .6f * c.hard) + kick * c.ct; kick = 0; a *= da; e *= de; if (hold) x = (sinTurn (sp) * body * .7f + rng.bi() * ns) * hold[j] * feed;
            alignas (16) float v[K]; for (int k = 0; k < K; ++k) { ph[k] += rate[k]; if (ph[k] >= 1) ph[k] -= 1; d[k] += (D[k] * (1 + sweep * e + md * sinTurn (ph[k])) - d[k]) * .01f; const float dd = std::max (2.f, std::min ((float) kLen - 3, d[k])); float p = w - dd; if (p < 0) p += kLen; const int i = (int) p; const float f = p - i; const float* b = buf + k * kLen; v[k] = b[i] + (b[(i + 1) & (kLen - 1)] - b[i]) * f; }
            F4 L0 = F4::load (lp), L1 = F4::load (lp + 4); L0 = L0 + (F4::load (v) - L0) * LP; L1 = L1 + (F4::load (v + 4) - L1) * LP; L0.store (lp); L1.store (lp + 4);
            const F4 A = L0 - F4 (vsum (L0) * .5f), B = L1 - F4 (vsum (L1) * .5f), H0 = A * F4 (co) + B * F4 (si), H1 = B * F4 (co) - A * F4 (si); F4 d0 = F4::load (dc), d1 = F4::load (dc + 4); d0 = d0 + (H0 - d0) * F4 (.004f); d1 = d1 + (H1 - d1) * F4 (.004f); d0.store (dc); d1.store (dc + 4);
            alignas (16) float z[K]; const F4 in (x * .5f); (in + vclip ((H0 - d0) * F4::load (g) * DR) * GI).store (z); (in + vclip ((H1 - d1) * F4::load (g + 4) * DR) * GI).store (z + 4); for (int k = 0; k < K; ++k) buf[k * kLen + w] = z[k]; w = (w + 1) & (kLen - 1);
            const float o = lp[0] - lp[1] + lp[2] - lp[3] + lp[4] - lp[5] + lp[6] - lp[7]; float s = 0; for (int k = 0; k < K; ++k) s += (k & 1 ? -1.f : 1.f) * lp[k] * pan[k]; out[j] = (o + x * .35f) * .45f; side[j] = s * .45f;
        }
    }
};

// A tone that is switched on, stays as it is and is switched off. mat: from a sine pip through mains hum to a modem. grit: how far it reaches up,
// which for the modem also means how fast it talks
struct SignalBody {
    struct Ctl { float f0 = 100, mat = 0, grit = 0, w = 0, drop = 0; }; double ph = 0, hp = 0, mp = 0; float left = 0, step = 1, z = 0, g = 0, to = 1; bool on = false; int bits = 0; Rng rng;
    void strike (Rng& r) { rng.seed (r.next()); bits = 0; left = 0; step = to = 1; ph = mp = hp = 0; }
    static float freq (float f0, float grit) { return f0 * std::exp2 (grit * 3); }
    // the exponential envelope of the other bodies, read as a clock: on until it has fallen to about a third
    void run (const Ctl& c, const float* env, float top, float* out, int n, float sr) {
        const float inv = top > 1e-6f ? 1 / top : 0, f = std::min (sr * .42f, freq (c.f0, c.grit) * (1 + c.drop)), pip = 1 - sstep (.16f, .42f, c.mat), mod = sstep (.58f, .82f, c.mat), hum = std::sqrt (std::max (0.f, 1 - pip * pip - mod * mod)), k = 1 - std::exp (-1 / (.0006f * sr)); on = true;
        const float fh = c.f0 / std::exp2 (std::round (std::log2 (c.f0 / 52.f))), nh = std::max (2.f, std::round (f / fh)), lim = sr * .42f, a2 = .95f, buzz = .25f + 1.1f * c.grit, baud = 55 * std::exp2 (c.grit * 4.2f); static const float tones[8] = { 1, 1.8333f, 1.3846f, 1, .7692f, 1.8333f, 1.3333f, 1.6667f };
        for (int j = 0; j < n; ++j) { const float E = std::min (1.3f, env[j] * inv), gate = sstep (.34f, .37f, E); g += (gate - g) * k; float y = 0;
            if (pip > .001f) { ph += f / sr; if (ph >= 1) ph -= 1; y += sinTurn (ph) * pip; }
            if (hum > .001f) { hp += fh / sr; if (hp >= 1) hp -= std::floor (hp); const double u = hp * nh; const float s2 = sinTurn (2 * hp - std::floor (2 * hp)), q = s2 * s2, spike = q * q * q * q * s2; y += (sinTurn (hp) * .45f + s2 * a2 * .55f + spike * buzz + (nh * fh < lim ? sinTurn (u - std::floor (u)) * .38f * (.6f + .4f * s2) : 0)) * .86f * hum; }
            if (mod > .001f) { if (--left <= 0) { const bool talk = E < .86f; to = talk ? tones[rng.next() & (E < .52f ? 7 : 3)] : 1.8333f; left = sr / (talk ? baud * (E < .52f ? 2.5f : 1) : baud * .5f) * (rng.next() & 1 ? 1.f : 2.f); } step += (to - step) * .08f; mp += std::min (.45f, f * step / sr); if (mp >= 1) mp -= 1; const float s = sinTurn (mp); y += (s + .16f * s * s * s) * .92f * mod; }
            if (c.w > .01f) y *= 1 - c.w * .8f * (sinTurn (ph * .5) > 0 ? 1.f : 0.f); out[j] = y * g * top; }
        if (g < 1e-4f && top * env[n - 1] * inv < .2f) z = 0; }
};

// A tone behind a lamp and a light-sensitive resistor, as in the gates Don Buchla built: loudness and brightness are one thing.
// The resistor answers a flash at once, lets go quickly, and then takes its time over the rest
struct GateBody {
    double p = 0, q = 0; float c = 0, a = 0, b = 0, g = 0; void reset() { p = q = 0; c = a = b = 0; }
    struct Ctl { float f0 = 200, mat = 0, open = .5f, hard = .85f, drop = 0; }; // open: how bright it gets
    static float light (float e) { return .74f * e * e + .26f * std::sqrt (e); }
    static float ceiling (const Ctl& c, float sr) { return std::min (sr * .42f, std::max (c.f0 * 1.6f, 420 * std::exp2 (4.6f * c.open)) * std::exp2 (2.2f * (c.hard - .85f))); }
    void run (const Ctl& k, const float* env, float top, float* out, int n, float sr) {
        const float inv = top > 1e-6f ? 1 / top : 0, ka = 1 - std::exp (-1 / ((.0005f + .0022f * (1 - k.hard)) * sr)), kd = 1 - std::exp (-1 / (.0012f * sr)), w1 = sstep (.03f, .5f, k.mat), w2 = sstep (.45f, 1.f, k.mat), fm = 2.6f * w2, fc = ceiling (k, sr), f0 = k.f0 * std::exp2 (k.drop), shut = (1 - k.open) * (1 - k.open), lift = std::pow (10.f, (1.7f * w1 + shut * (2.6f + 1.2f * w1 + 7.2f * w2)) / 20) / (1 + .35f * w1); static const float ratio = 2.52f;
        for (int j = 0; j < n; ++j) { const float t = light (std::min (1.2f, env[j] * inv)); c += (t - c) * (t > c ? ka : kd); if ((j & 7) == 0) g = 1 - std::exp (-6.2831853f * (22 + fc * c * c) / sr); const double d = f0 * (1 + .035 * c * c) / sr; p += d; if (p >= 1) p -= std::floor (p); q += d * ratio; if (q >= 1) q -= std::floor (q);
            double z = p + (fm > .01f ? fm * c * .159 * sinTurn (q) : 0); z -= std::floor (z); const float x = (sinTurn (z) + w1 * (.4f * sinTurn (3 * z) + .22f * sinTurn (5 * z) + .12f * sinTurn (7 * z))) * lift; a += g * (x * c - a); b += g * (a - b); out[j] = b * top; }
        if (c < 1e-5f && std::abs (b) < 1e-6f) a = b = 0; }
};

struct Plate {
    static constexpr int M = 48, P = 6;
    struct Ctl { float f0 = 200, tail = .4f, amt = .5f, hard = 1, ct = .5f, seed = 0; };
    alignas (16) float q[M] {}, d[M] {}, w2[M] {}, s1[M] {}, B[M] {}, wo[M] {}, pan[M] {}, st[M] {}, h[P][M] {}; float psi = 0, K = 0, lastF = 0, lastT = 0; int hitN = 0, hitL = 1; float hitF = 0; bool on = false;
    void reset (const Ctl& c, float sr) { std::memset (q, 0, sizeof q); std::memset (d, 0, sizeof d); psi = 0; hitN = 0; on = true; lastF = 0; for (int p = 0; p < P; ++p) for (int m = 0; m < M; ++m) h[p][m] = norm (p * 53.7f + m * 1.31f + c.seed * 11) * .5f; for (int m = 0; m < M; ++m) { pan[m] = m < 3 ? 0 : 2 * hash01 (m * 2.9f + c.seed * 5) - 1; st[m] = .4f + hash01 (m * 6.1f + c.seed * 3); } tune (c, sr); }
    static float norm (float k) { return std::sqrt (-2 * std::log (hash01 (k) + 1e-6f)) * std::cos (6.2831853f * hash01 (k + 17.3f)); }
    void tune (const Ctl& c, float sr) { // evenly dense in the middle, stretched toward the top, as a plate is
        const float top = std::min (sr * .43f, 7000 + 7500 * hash01 (c.seed * 2.3f)), f1 = std::min (top * .25f, c.f0), pw = std::log (top / f1) / std::log ((float) M), T0 = c.tail * 1.5f; lastF = c.f0; lastT = c.tail;
        for (int m = 0; m < M; ++m) { const float f = std::min (sr * .45f, f1 * std::pow (m + 1.f, pw) * (1 + .03f * (2 * hash01 (m * 4.7f + c.seed * 7) - 1))), o = 2 * std::sin ((float) kPi * f / sr); w2[m] = o * o; s1[m] = 1 / (T0 * std::pow (f / f1, -.45f) * sr); B[m] = 1 / (1 + s1[m]); wo[m] = (hash01 (m * 8.3f + c.seed) < .5f ? -1 : 1) * (.55f + .9f * hash01 (m * 3.7f + c.seed * 9)) / std::max (1.f, std::sqrt (m + 1.f)) * std::pow (m + 1.f, .35f); }
        const float w = 6.2831853f * f1 / sr; K = 90 * std::exp2 (c.amt * 5.4f) * w * w; force = 1.6f * 2 * w;
        // how loud this plate rings when hit normally: a contact of length L reaches modes up to about 1/L
        const float Ls = contact (c, .85f); float e = 0; for (int m = 0; m < M; ++m) { const float f = f1 * std::pow (m + 1.f, pw), y = f * Ls, a = std::abs (y - 1) < .02f ? .5f : std::abs (y) < .01f ? 1 : std::sin ((float) kPi * y) / ((float) kPi * y * (1 - y * y)), t = std::min (1.f, T0 * std::pow (f / f1, -.45f) / .04f); e += wo[m] * wo[m] * st[m] * st[m] * a * a * t; } unit = .32f / (w * std::sqrt (e + 1e-9f)); }
    static float contact (const Ctl& c, float hard) { return std::min (.0042f, .75f / c.f0) * std::exp2 (-1.2f * c.ct) * std::pow (std::max (.1f, hard), -.5f); }
    float unit = 1, force = 1;
    void strike (const Ctl& c, float str, float sr) { hitL = hitN = std::max (4, (int) (contact (c, c.hard) * sr)); hitF = str * force / hitL; }
    void damp (float k) { for (auto& x : d) x *= k; for (auto& x : q) x *= k; psi *= k; }
    void run (const Ctl& c, const float* hold, float* out, float* side, int n, float sr, FastNoise& nz) {
        if (std::abs (c.f0 - lastF) > lastF * 5e-4f || std::abs (c.tail - lastT) > lastT * 5e-3f) tune (c, sr);
        for (int j = 0; j < n; ++j) {
            float e = 0; if (hitN > 0) { e = hitF * (1 - std::cos (6.2831853f * (hitL - hitN) / hitL)); --hitN; } if (hold) e += nz() * hold[j] * force * .055f;
            float x3[P]; float pot = 1e-30f; for (int p = 0; p < P; ++p) { F4 a; for (int m = 0; m < M; m += 4) a = a + F4::load (h[p] + m) * F4::load (q + m); const float x = vsum (a), k = K * x * x * x; x3[p] = k; pot += k * x * .25f; }
            const F4 iv (1 / std::sqrt (2 * pot)), E (e), PS (psi); alignas (16) float G[M]; F4 aa, bb; alignas (16) float nd[M];
            for (int m = 0; m < M; m += 4) { F4 g; for (int p = 0; p < P; ++p) g = g + F4::load (h[p] + m) * F4 (x3[p]); g = g * iv; g.store (G + m); const F4 D = F4::load (d + m), b = F4::load (B + m), y = b * ((F4 (1.f) - F4::load (s1 + m)) * D - F4::load (w2 + m) * F4::load (q + m) + E * F4::load (st + m) - g * PS); y.store (nd + m); aa = aa + g * (y + D); bb = bb + g * g * b; }
            const float dl = .5f * vsum (aa) / (1 + .25f * vsum (bb)); const F4 DL (dl * .5f); F4 o, sd; for (int m = 0; m < M; m += 4) { const F4 y = F4::load (nd + m) - F4::load (B + m) * F4::load (G + m) * DL; y.store (d + m); (F4::load (q + m) + y).store (q + m); const F4 v = y * F4::load (wo + m); o = o + v; sd = sd + v * F4::load (pan + m); } psi += dl; if (! (std::abs (psi) < 1e6f)) damp (0);
            out[j] = vsum (o) * unit; side[j] = vsum (sd) * unit;
        }
    }
};
} // namespace cip
