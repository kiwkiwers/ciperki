// Textures: everything in a drum that is noise. Each one follows an envelope and comes out about as loud as that envelope,
// in stereo as a middle and a side, so widening never changes the mono sum.
//
//   Wires     twenty snare wires with three contact points each, thrown by the head they lie on
//   Dust      thousands of tiny ringing grains that thin out as they fade
//   Glass     fewer, longer, splintery ones
//   Bubbles   air bubbles in water: each rings at the pitch its size gives it and rises as it nears the surface
//   Breath    noise that gusts and darkens
//   Foil      noise rung through a small thin object
//   Digital   a shift-register noise chip whose clock slows down
//   Beads     a shaker: beads hit the inside of one shell at random, so they all share its tone (after Perry Cook's PhISEM)
//   Contact   things that switch: a single click, a relay that bounces and lets go again, the arm of a hard drive looking for its place
//   Interference  electricity that leaks into sound: a dimmer, a phone answering its mast next to a loudspeaker, a charger
#pragma once
#include "Core.h"

namespace cip {
enum TexKind { TX_HISS, TX_WIRES, TX_DUST, TX_GLASS, TX_BUBBLES, TX_BREATH, TX_FOIL, TX_DIGITAL, TX_BEADS, TX_CONTACT, TX_LEAK, kTex };

struct TexCtl { float at = .5f, ch = .5f, mv = 0, hz = 200, hard = .85f, seed = 0; double dt = 1 / 48000.; }; // tone, character, movement, the drum's pitch, how hard it was hit

struct Drift { // slow uneven motion, about -2..2
    float a = 0, b = 0, left = 0; float step (float hz, float sec, Rng& r) { left -= sec; if (left <= 0) { left = (.5f + r.uni()) / hz; a = b; b = r.gauss(); } a += (b - a) * std::min (1.f, 2 * hz * sec); return a; } };
struct Band { // two-pole band-pass, peak 1
    float a = 0, b = 0; float run (float x, float g, float k, float d) { const float v3 = x - b, v1 = d * a + g * d * v3, v2 = b + g * v1; a = v1 + v1 - a; b = v2 + v2 - b; return v1 * k; } };

class Texture {
public:
    int kind = -1; float g = 0, gT = 0;                    // how much of this one is in the blend
    void start (int k, const TexCtl& c, Rng& r) { // the map asked for another kind: begin clean
        kind = k; rng.seed (r.next()); nz.seed (rng); fresh = true; count = 0; w = W(); p = P(); f = F(); br = Breath(); d = Digi(); bd = Beads(); ct = Contact(); lk = Leak(); (void) c;
    }
    void strike (const TexCtl& c, float) { if (kind < 0) return; sr = (float) (1 / c.dt); setup (c); if (kind == TX_WIRES) { for (int q = 0; q < 3; ++q) for (int i = 0; i < Wn; ++i) w.h[q][i] = w.h[q][i] * .3f + rng.uni() * .02f; for (auto& x : w.ph) x = 0; } if (isGrain()) { p.next = 0; p.first = true; } if (kind == TX_DIGITAL) d.t = 0; if (kind == TX_BEADS) bd.on *= .35f; if (kind == TX_CONTACT) plan (c); if (kind == TX_LEAK) { lk.t = 0; lk.ph = 0; lk.group = 2 + (int) (rng.uni() * 3); lk.pause = 2 + (int) (rng.uni() * 5); } }
    // env: the level to follow, sample by sample. top: its peak in this hit
    void run (const TexCtl& c, const float* env, float top, float* mid, float* side, int n) {
        const float inv = top > 1e-6f ? 1 / top : 0; if (fresh) { fresh = false; sr = (float) (1 / c.dt); setup (c); }
        switch (kind) { case TX_WIRES: wires (c, env, inv, mid, side, n); break; case TX_DUST: case TX_GLASS: case TX_BUBBLES: grains (c, env, inv, mid, side, n); break; case TX_BREATH: breath (c, env, inv, mid, side, n); break; case TX_FOIL: foil (c, env, inv, mid, side, n); break; case TX_DIGITAL: digital (c, env, inv, mid, side, n); break; case TX_BEADS: beads (c, env, inv, mid, side, n); break; case TX_CONTACT: contact (c, env, inv, mid, side, n); break; case TX_LEAK: leak (c, env, inv, mid, side, n); break; default: break; }
    }
    // sparse grains cannot be as loud on average as their envelope says; the level prediction asks here
    static float fill (int kind, float ch) { return kind == TX_DUST ? mixf (.5f, 1.f, sstep (0, .4f, ch)) : kind == TX_GLASS ? mixf (.55f, 1.f, sstep (.1f, .7f, ch)) : kind == TX_BUBBLES ? .62f : kind == TX_BEADS ? mixf (.55f, .9f, sstep (0, .6f, ch)) : kind == TX_CONTACT ? mixf (.34f, .5f, sstep (.2f, .9f, ch)) : kind == TX_LEAK ? .62f : 1.f; }

private:
    static constexpr int Wn = 20, Pn = 24, Fn = 32; Rng rng; Noise4 nz; bool fresh = true; float sr = 48000; int count = 0;
    struct alignas (16) W { float h[3][Wn] {}, v[3][Wn] {}, g[Wn] {}, e[Wn] {}, pan[Wn] {}, lv[Wn] {}, a1[Wn] {}, a2[Wn] {}, ga[Wn] {}, da[Wn] {}, b1[Wn] {}, b2[Wn] {}, gb[Wn] {}, db[Wn] {}, hit[Wn] {}; double ph[4] {}; float am[4] {}, m1 = 0, m2 = 0, s1 = 0, s2 = 0; Band x, y; } w;
    struct alignas (16) P { float re[Pn] {}, im[Pn] {}, c[Pn] {}, s[Pn] {}, pan[Pn] {}, f[Pn] {}, rise[Pn] {}, dec[Pn] {}; int j = 0; double next = 0; bool first = false; } p;
    struct alignas (16) F { float a[Fn] {}, b[Fn] {}, c[Fn] {}, d[Fn] {}, s[Fn] {}, g[Fn] {}, pan[Fn] {}; float unit = 1; } f;
    struct Breath { Band u, v, z, u2, v2; Drift m1, m2, m3, m4; float d1 = 0, d2 = 0, d3 = 0, d4 = 0; } br;
    struct Digi { int reg = 0x4ACE; float ph = 1, h = 0, p1 = 0, p2 = 0, t = 0; Band u; } d;
    struct Beads { float l = 0, on = 0; Band a, b, a2, b2; float h1 = 0, h2 = 0; } bd;
    struct Contact { static constexpr int N = 24; int at[N] {}; float amp[N] {}, pan[N] {}; int n = 0, i = 0, t = 0, group = 0; float left = 0, p = 0, off = 0; Band a, b, d; bool let = false; } ct;
    struct Leak { double ph = 0, pw = 0, pm = 0; float t = 0, g = 0, last = 0, low = 0, sign = 1; int group = 3, pause = 3; Band a, b, a2, b2; } lk;
    bool isGrain() const { return kind == TX_DUST || kind == TX_GLASS || kind == TX_BUBBLES; }
    float tn (float hz) const { return std::tan ((float) kPi * std::min (hz, sr * .44f) / sr); }

    void setup (const TexCtl& c) {
        const float hi = FA (c.at); const auto H = [&] (float k) { return hash01 (k * 3.17f + c.seed * 41.f); };
        if (kind == TX_WIRES) {
            const float bright = std::exp2 ((c.at - .62f) * 2.4f), loose = c.ch; for (int i = 0; i < Wn; ++i) {
                w.g[i] = 1.7e6f * std::exp2 (-loose * 2.3f) * std::exp2 ((H (i) - .5f) * 1.5f); w.pan[i] = 2.f * i / (Wn - 1) - 1; w.lv[i] = .7f * std::exp2 (H (i + 40.f));
                const float f1 = bright * 1500 * std::exp2 (H (i + 80.f) * 1.8f), f2 = 1100 * std::sqrt (bright) * std::exp2 (H (i + 120.f) * .93f), q1 = tn (f1), q2 = tn (f2); w.ga[i] = q1; w.da[i] = 1 / (1 + q1 * (q1 + 2)); w.gb[i] = q2; w.db[i] = 1 / (1 + q2 * (q2 + 1.25f)); } }
        else if (kind == TX_FOIL) {
            const float t = .0015f * std::exp2 (c.ch * 3.f); double e = 0; for (int i = 0; i < Fn; ++i) {
                const float g1 = std::sqrt (-2 * std::log (H (i + 1.f) + 1e-6f)) * std::cos (6.2831853f * H (i + 50.f)), g2 = std::sqrt (-2 * std::log (H (i + 90.f) + 1e-6f)) * std::cos (6.2831853f * H (i + 130.f));
                const float hz = std::min (sr * .43f, hi * std::exp2 (g1 * .85f)) * (1 + .004f * rng.bi()), tau = std::min (.03f, t * std::exp2 ((H (i + 170.f) - .5f) * 2.4f) * std::pow (hi / hz, .4f)), r = std::exp (-1 / (tau * sr)), ww = 6.2831853f * hz / sr; f.c[i] = 2 * r * std::cos (ww); f.d[i] = -r * r; f.s[i] = std::sin (ww); f.g[i] = std::exp (std::min (1.8f, g2 * .8f)); f.pan[i] = 2 * H (i + 210.f) - 1; e += f.g[i] * f.g[i] * tau * sr * .25; }
            f.unit = (float) (std::exp2 (-.74f + c.ch * .5f) / std::sqrt (e * .35)); }
    }
    void wires (const TexCtl& c, const float* env, float inv, float* mid, float* side, int n) {
        // the head: four modes at the drum's own pitch, moving as much as the envelope says
        static const float R[4] = { 1, 1.59f, 2.14f, 2.65f }, A[4] = { 1, .6f, .35f, .25f }, X[4] = { .66f, 1.05f, 1.9f, 2.5f }; const float hz = std::max (130.f, std::min (340.f, c.hz)), E = std::max (1e-5f, env[0] * inv), lE = std::log2 (std::min (1.4f, E)); float inc[4], aT[4]; const float throwA = .8f + .24f * c.hard;
        for (int m = 0; m < 4; ++m) { inc[m] = hz * R[m] / sr; aT[m] = A[m] * throwA * fexp2 (lE * X[m]); if (w.am[m] == 0) w.am[m] = aT[m]; aT[m] = (aT[m] - w.am[m]) / n; }
        const float dt2 = 2 / sr, cc = std::exp (-1 / (.0012f * std::exp2 (c.ch * 1.9f) * sr)), bright = std::exp2 ((c.at - .62f) * 2.4f), t1 = 1 - std::exp (-6.2831853f * 5200 * bright / sr), t2 = 1 - std::exp (-6.2831853f * std::min (sr * .4f, 11000 * bright) / sr), g1 = tn (2300 * std::sqrt (bright)), k1 = 2.2f, d1 = 1 / (1 + g1 * (g1 + k1)), g2 = tn (3000 * std::sqrt (bright)), d2 = 1 / (1 + g2 * (g2 + k1));
        const float airL = 2.1f;
        for (int j = 0; j < n; ++j) {
            float x = 0, vx = 0; for (int m = 0; m < 4; ++m) { w.am[m] += aT[m]; w.ph[m] += inc[m]; if (w.ph[m] >= 1) w.ph[m] -= 1; x += sinTurn (w.ph[m]) * w.am[m]; vx += sinTurn (w.ph[m] + .25) * w.am[m] * inc[m] * 6.2831853f * sr; }
            if ((count++ & 1) == 0) for (int i = 0; i < Wn; i += 4) { // contacts, at half rate
                const F4 g = F4::load (w.g + i), DT (dt2), VX (vx), thr = g * F4 (3 / sr), zero; F4 h0 = F4::load (w.h[0] + i), h1 = F4::load (w.h[1] + i), h2 = F4::load (w.h[2] + i), sum = (h0 + h1 + h2) * F4 (.5f), hit; F4* hh[3] = { &h0, &h1, &h2 };
                for (int q = 0; q < 3; ++q) { F4 v = F4::load (w.v[q] + i), &h = *hh[q]; const F4 z (x * (.75f + .25f * q)); v = v - (g + (h * F4 (1.5f) - sum) * F4 (2e6f)) * DT; h = h + v * DT; const F4 in = vless (h, z), dv = v - VX, down = vless (dv, zero); h = vpick (in, z, h); const F4 u = vmax (zero, zero - dv - thr) * F4 (.001f); hit = hit + vpick (in, u * u, zero); v = vpick (in, vpick (down, VX - dv * F4 (.3f), v), v); v.store (w.v[q] + i); h.store (w.h[q] + i); }
                hit.store (w.hit + i); }
            else std::memset (w.hit, 0, sizeof w.hit);
            F4 M, D; const F4 CC (cc); for (int i = 0; i < Wn; i += 4) { const F4 e = F4::load (w.e + i) * CC + F4::load (w.hit + i) * F4 (.2f); e.store (w.e + i); const F4 r = nz() * vsqrt (e) * F4::load (w.lv + i);
                const auto bp = [&] (float* s1, float* s2, const float* G_, const float* D_, float k) { const F4 G = F4::load (G_ + i), DD = F4::load (D_ + i); F4 a = F4::load (s1 + i), b = F4::load (s2 + i); const F4 v3 = r - b, v1 = DD * a + G * DD * v3, v2 = b + G * v1; (v1 + v1 - a).store (s1 + i); (v2 + v2 - b).store (s2 + i); return v1 * F4 (k); };
                const F4 o = bp (w.a1, w.a2, w.ga, w.da, 2) * F4 (.7f) + bp (w.b1, w.b2, w.gb, w.db, 1.25f) * F4 (.75f); M = M + o; D = D + o * F4::load (w.pan + i); }
            const float Ej = env[j] * inv, a = Ej * Ej * airL; float q[4]; nz().store (q); const float m = vsum (M) + w.x.run (q[0] * a, g1, k1, d1) * .9f, s = vsum (D) + w.y.run (q[1] * a * .7f, g2, k1, d2) * .7f;
            w.m1 += (m - w.m1) * t1; w.s1 += (s - w.s1) * t1; w.m2 += (w.m1 - w.m2) * t2; w.s2 += (w.s1 - w.s2) * t2; const float top = inv > 0 ? kWires / inv : 0; mid[j] = w.m2 * top; side[j] = w.s2 * top;
        }
    }
    void grain (const TexCtl& c, float env, float E) {
        const float hi = FA (c.at); float hz, tau, rise = 0, amp, rate = rateOf (c, E); const bool first = p.first; p.first = false;
        if (kind == TX_DUST) { hz = hi * std::exp2 (rng.gauss() * (.4f + .7f * hash01 (c.seed * 17.3f))); tau = .0005f * std::exp2 ((1 - c.ch) * 2.4f) * rng.lg (.5f, 2); amp = std::min (3.f, .35f + .65f * rng.expo()) * (rng.uni() < .5f ? 1.f : -1.f); }
        else if (kind == TX_GLASS) { hz = hi * .9f * std::exp2 (rng.gauss() * .8f); tau = rng.lg (.004f, .04f) * std::pow (hi / hz, .5f); amp = std::min (2.6f, .35f + .65f * rng.expo()) * (rng.uni() < .5f ? 1.f : -1.f); }
        else { hz = first ? (c.hz > 60 && c.hz < 4000 ? c.hz : hi * .3f) : std::max (90.f, hi * .4f * std::exp2 (rng.gauss() * .85f)); const float r = 3 / hz, dm = .13f / r + .0072f * std::pow (r, -1.5f); tau = 1.3f / dm; rise = rng.uni() < .75f || first ? rng.lg (.03f, .35f) * dm : 0; amp = (first ? 1.f : .4f + .6f * rng.uni()) * std::pow (r / .006f, .3f) * 1.3f; }
        hz = std::min (hz, sr * .42f); tau = std::min (tau, Pn / (3.2f * rate)); const float cap = kind == TX_DUST ? 3.f : kind == TX_GLASS ? 2.3f : 1.8f, level = std::min (cap, 1.75f / std::sqrt (rate * tau)); amp *= env * level;
        const int k = p.j = (p.j + 1) % Pn; p.f[k] = hz; p.dec[k] = std::exp (-1 / (tau * sr)); p.rise[k] = rise; p.re[k] = amp; p.im[k] = 0; tune (k);
        const float open = 1 - E; switch (c.mv < .34f ? 0 : c.mv < .67f ? 1 : 2) { case 0: p.pan[k] = first && kind == TX_BUBBLES ? 0 : rng.bi(); break; case 1: p.pan[k] = rng.bi() * std::min (1.f, .08f + 1.5f * open); break; default: p.pan[k] = std::max (-1.f, std::min (1.f, (hash01 (c.seed * 9.1f + count) < .5f ? -1.f : 1.f) * (1 - 2.2f * open) + rng.gauss() * .18f)); }
    }
    void tune (int k) { const float a = std::min (3.1f, 6.2831853f * p.f[k] / sr); p.c[k] = p.dec[k] * std::cos (a); p.s[k] = p.dec[k] * std::sin (a); }
    float rateOf (const TexCtl& c, float E) const { E = std::min (1.f, E); if (kind == TX_DUST) { const float top = 60 * std::exp2 (c.ch * 8.7f); return 30 + top * (.08f + .92f * E); } if (kind == TX_GLASS) return 12 * std::exp2 (c.ch * 6.2f) * (.15f + .85f * E); return 4 * std::exp2 (c.ch * 6.4f) * (.2f + .8f * E); }
    void grains (const TexCtl& c, const float* env, float inv, float* mid, float* side, int n) {
        if (kind == TX_BUBBLES) for (int k = 0; k < Pn; ++k) if (p.rise[k] > 0 && std::abs (p.re[k]) + std::abs (p.im[k]) > 1e-6f) { p.f[k] = std::min (sr * .4f, p.f[k] * (1 + p.rise[k] * n / sr)); tune (k); }
        std::memset (mid, 0, sizeof (float) * (size_t) n); std::memset (side, 0, sizeof (float) * (size_t) n); int at = 0;
        while (at < n) { int to = n; const float E = env[at] * inv; if (E > 1e-3f || p.first) { if (p.next <= 0) { grain (c, env[at], E); p.next += std::max (.25, (double) (rng.expo() * sr / rateOf (c, E))); continue; } to = std::min (n, at + std::max (1, (int) p.next)); } else p.next = std::max (p.next, 1.);
            for (int g0 = 0; g0 < Pn; g0 += 4) { F4 r = F4::load (p.re + g0), q = F4::load (p.im + g0); const F4 C = F4::load (p.c + g0), S = F4::load (p.s + g0), pan = F4::load (p.pan + g0); if (vsum (r * r + q * q) < 1e-12f) continue; for (int j = at; j < to; ++j) { const F4 a = r * C - q * S; q = r * S + q * C; r = a; mid[j] += vsum (q); side[j] += vsum (q * pan); } r.store (p.re + g0); q.store (p.im + g0); }
            p.next -= to - at; at = to; }
    }
    void breath (const TexCtl& c, const float* env, float inv, float* mid, float* side, int n) {
        const float hi = FA (c.at), E = std::min (1.2f, env[0] * inv), sec = n / sr, gu = c.ch * 2, h = hash01 (c.seed * 7.7f); br.d1 = br.m1.step (25 + 45 * h, sec, rng); br.d2 = br.m2.step (12 + 28 * h, sec, rng); br.d3 = br.m3.step (90, sec, rng); br.d4 = br.m4.step (18, sec, rng);
        const float q = 1.25f - .6f * c.ch, sw = .3f + c.ch * .9f, fc = std::max (120.f, std::min (sr * .4f, hi * 1.35f * std::exp2 (sw * (E - 1) + br.d1 * .32f * gu))), k = 1 / q, g1 = tn (fc), d1 = 1 / (1 + g1 * (g1 + k)), g2 = tn (fc * 1.2f), d2 = 1 / (1 + g2 * (g2 + k)), g3 = tn (std::max (90.f, fc * .31f)), d3 = 1 / (1 + g3 * (g3 + .55f));
        // white noise at -1..1 has power 1/3 over sr/2; two equal band-passes let pi/4 f/Q of it through
        const float unit = 1.09f / std::sqrt (.3333f * .7854f * fc / q / (sr * .5f)), gust = std::exp (gu * (.26f * br.d1 + .2f * br.d3) - gu * gu * .05f), low = .28f * std::max (0.f, .6f + .6f * br.d2), sd = std::exp (gu * .26f * br.d2), mv = std::max (-.8f, std::min (.8f, br.d4 * .5f));
        for (int j = 0; j < n; ++j) { float z[4]; nz().store (z); const float a = env[j] * unit, m = (br.v.run (br.u.run (z[0], g1, k, d1), g1, k, d1) + br.z.run (z[1], g3, .55f, d3) * low) * a * gust, s = br.v2.run (br.u2.run (z[2], g2, k, d2), g2, k, d2) * a * sd * .8f; mid[j] = m; side[j] = s + m * mv; }
    }
    void foil (const TexCtl& c, const float* env, float, float* mid, float* side, int n) {
        const float sec = n / sr, dr = std::exp (.35f * br.m1.step (35, sec, rng)) * f.unit; (void) c; std::memset (mid, 0, sizeof (float) * (size_t) n); std::memset (side, 0, sizeof (float) * (size_t) n); float x[32];
        for (int j = 0; j < n; ++j) x[j] = rng.uni() < .35f ? rng.bi() * 1.7320508f * env[j] * dr : 0;
        for (int i = 0; i < Fn; i += 4) { F4 a = F4::load (f.a + i), b = F4::load (f.b + i); const F4 C = F4::load (f.c + i), D = F4::load (f.d + i), S = F4::load (f.s + i), G = F4::load (f.g + i), pan = F4::load (f.pan + i); for (int j = 0; j < n; ++j) { const F4 y = F4 (x[j]) * S + C * a + D * b; b = a; a = y; const F4 o = y * G; mid[j] += vsum (o); side[j] += vsum (o * pan); } a.store (f.a + i); b.store (f.b + i); }
    }
    void digital (const TexCtl& c, const float* env, float inv, float* mid, float* side, int n) {
        const float hi = FA (c.at), h = hash01 (c.seed * 5.3f), tone = sstep (.35f, 1.f, c.ch), sw = 2.4f * c.ch, c0 = std::min (sr * .5f, hi * (1.2f + 1.6f * h)), fr = 180 * std::exp2 (h * 2.3f) / sr, st = std::exp2 (std::round (7 - 4 * c.ch)); const bool shortLoop = c.ch > .6f; const float g1 = tn (hi * .25f), k1 = 1.6667f, d1 = 1 / (1 + g1 * (g1 + k1));
        for (int j = 0; j < n; ++j) { const float E = std::min (1.f, env[j] * inv); d.ph += c0 * (j & 7 ? d.t : d.t = fexp2 (sw * (E - 1))) / sr; if (d.ph >= 1) { d.ph -= std::floor (d.ph); const int b = (d.reg ^ (d.reg >> (shortLoop ? 6 : 1))) & 1; d.reg = d.reg >> 1 | b << 14; d.h = (d.reg & 1 ? 1.f : -1.f) * (.6f + .4f * rng.uni()); }
            d.p1 += fr; if (d.p1 >= 1) d.p1 -= 1; d.p2 += fr * 2.71f; if (d.p2 >= 1) d.p2 -= 1; const float x = d.h * (1 - .4f * tone) + (d.p1 < .5f ? 1.f : -1.f) * (d.p2 < .5f ? 1.f : -1.f) * .6f * tone, a = std::round (x * E * st) / st; mid[j] = inv > 0 ? (a * .75f - d.u.run (a, g1, k1, d1) * .5f) / inv * 2.22f : 0; side[j] = 0; }
    }
    void beads (const TexCtl& c, const float* env, float inv, float* mid, float* side, int n) {
        const float hi = FA (c.at), h = hash01 (c.seed * 3.9f), h2 = hash01 (c.seed * 12.7f), E = std::min (1.f, env[0] * inv), rate = 70 * std::exp2 (c.ch * 7.4f) * (.12f + .88f * E), tick = std::exp (-1 / (.0011f * std::exp2 (-1.2f * c.ch) * sr)), T = -1 / std::log (tick), lam = rate / sr * T; // lam: how many ticks overlap
        const float lv = std::min (4.6f, 1 / std::sqrt (lam * lam * .49f + lam * .26f)), rise = 1 - std::exp (-1 / ((.0025f + .009f * (1 - c.hard)) * sr)); // beads need a moment to fly across
        const float f1 = std::min (sr * .4f, hi * (.62f + .3f * h)), f2 = std::min (sr * .42f, hi * (1.35f + .5f * h2)), k1 = 1 / (1.8f + 2.4f * h2), k2 = 1 / 1.6f, g1 = tn (f1), d1 = 1 / (1 + g1 * (g1 + k1)), g2 = tn (f2), d2 = 1 / (1 + g2 * (g2 + k2)), hp = 1 - std::exp (-6.2831853f * std::min (sr * .3f, hi * .8f) / sr);
        const float u1 = 1 / std::sqrt (.5236f * f1 * k1 / (sr * .5f)), u2 = 1 / std::sqrt (.5236f * f2 * k2 / (sr * .5f)), p = rate / sr;
        for (int j = 0; j < n; ++j) { bd.on += (1 - bd.on) * rise; if (rng.uni() < p) bd.l += .4f + .6f * rng.uni(); const float a = bd.l * lv * env[j] * bd.on; bd.l *= tick; float z[4]; nz().store (z); const float x = z[0] * a, y = z[1] * a; bd.h1 += (x - bd.h1) * hp; bd.h2 += (y - bd.h2) * hp;
            mid[j] = bd.a.run (x, g1, k1, d1) * u1 * .62f + bd.b.run (x, g2, k2, d2) * u2 * .5f + (x - bd.h1) * .55f; side[j] = (bd.a2.run (y, g1, k1, d1) * u1 * .62f + bd.b2.run (y, g2, k2, d2) * u2 * .5f + (y - bd.h2) * .55f) * .5f; }
    }
    // what will switch, and when. Up to the middle a click grows into a relay: contacts bounce a few times, and let go when the sound ends.
    // Past it the drive starts looking: short bursts at the speed of a stepping motor
    void plan (const TexCtl& c) {
        auto& q = ct; q.n = q.i = q.t = 0; q.let = false; q.group = 0; q.left = .03f * sr; const auto put = [&] (float sec, float amp) { if (q.n < Contact::N) { q.at[q.n] = (int) (sec * sr); q.amp[q.n] = amp; q.pan[q.n++] = rng.bi(); } }; put (0, 1);
        const int bounces = (int) (5.99f * sstep (.14f, .5f, c.ch) * (1 - sstep (.75f, 1.f, c.ch))); float t = 0, gap = .0042f * (.7f + .6f * hash01 (c.seed * 8.7f)), a = .75f; for (int i = 0; i < bounces; ++i) { t += gap; put (t, a); gap *= .62f; a *= .72f; } }
    void contact (const TexCtl& c, const float* env, float inv, float* mid, float* side, int n) {
        auto& q = ct; const float hi = FA (c.at) * std::exp2 (1.3f * (c.hard - .85f)), edge = .8f * (.35f + .765f * c.hard), h = hash01 (c.seed * 6.3f), seek = sstep (.55f, .85f, c.ch), heavy = sstep (.2f, .7f, c.ch), g1 = tn (hi), k1 = .9f, d1 = 1 / (1 + g1 * (g1 + k1)), g2 = tn (std::min (hi * .8f, 420 + 700 * h)), k2 = .22f, d2 = 1 / (1 + g2 * (g2 + k2)), g3 = tn (hi * (.42f + .2f * h)), k3 = .14f, d3 = 1 / (1 + g3 * (g3 + k3)), top = inv > 0 ? 1 / inv : 0, motor = (72 + 70 * h) * std::exp2 (1.1f * (c.ch - .7f));
        for (int j = 0; j < n; ++j) { const float E = std::min (1.f, env[j] * inv); float x = 0; while (q.i < q.n && q.at[q.i] <= q.t) { x += q.amp[q.i]; q.p = q.pan[q.i++]; }
            if (! q.let && E < .34f && heavy > .05f) { q.let = true; x += .62f * heavy * (1 - seek); q.p = -q.p; } // it lets go
            if (seek > .01f && E > .06f && --q.left <= 0) { if (q.group <= 0) { q.group = 1 + (int) (rng.uni() * rng.uni() * 13); q.left = (.025f + .1f * rng.uni()) * sr; q.p = rng.bi() * .6f; } else { --q.group; q.left = sr / motor; x += seek * (.55f + .45f * rng.uni()) * std::sqrt (std::max (.05f, E)); } } ++q.t;
            x *= top; const float y = q.a.run (x * 7, g1, k1, d1) + x * edge + (q.b.run (x * 9, g2, k2, d2) * .8f + q.d.run (x * 8, g3, k3, d3) * .5f) * heavy; mid[j] = y * .84f; side[j] = y * q.p * .5f; }
    }
    // One bar of character, three things: up to a third a dimmer chops the mains, in the middle a phone sends its bursts 217 times a second,
    // eight frames of silence for every one, and at the end a charger whines. Next to each other two of them sound at once
    void leak (const TexCtl& c, const float* env, float inv, float* mid, float* side, int n) {
        auto& q = lk; const float hi = FA (c.at), h = hash01 (c.seed * 4.9f), h2 = hash01 (c.seed * 9.3f), wd = 1 - sstep (.15f, .4f, c.ch), ww = sstep (.62f, .88f, c.ch), wp = 1 - wd - ww, f1 = std::max (400.f, std::min (sr * .4f, hi * (.35f + .3f * h))), f2 = std::min (sr * .42f, hi * (1 + .5f * h2)), k1 = .3f, k2 = .42f, g1 = tn (f1), d1 = 1 / (1 + g1 * (g1 + k1)), g2 = tn (f2), d2 = 1 / (1 + g2 * (g2 + k2)), lift = std::exp2 ((.62f - c.at) * 1.6f) * (1 + .5f * wd), cut = .22f + .6f * hash01 (c.seed * 2.1f + c.ch), top = inv > 0 ? 1 / inv : 0, whine = std::min (sr * .4f, hi * (1.1f + .7f * h)), sag = (h2 - .5f) * .5f; const int slot = 4 + (int) (h * 5);
        for (int j = 0; j < n; ++j) { const float E = std::min (1.f, env[j] * inv), gate = E > .16f ? 1.f : 0.f; q.g += (gate * (.5f + .5f * E) - q.g) * .03f; float x = 0;
            if (wd > .01f) { q.ph += 100. / sr; if (q.ph >= 1) { q.ph -= 1; q.sign = -q.sign; } x += wd * q.sign * (q.ph > cut ? std::sin (3.1415927f * (float) q.ph) : 0) * 1.5f; }
            if (wp > .01f) { const double f = q.t * 216.68; const int fr = (int) f, u = fr % (q.group * slot + q.pause); const bool talk = u < q.group * slot && u % slot < slot - 1; const float in = (float) (f - fr); x += wp * (talk && in < .125f ? 1.6f * (1 + .15f * rng.bi()) : 0); }
            const float dx = x - q.last; q.last = x; q.low += (x - q.low) * .008f; const float a = q.a.run (dx * 5, g1, k1, d1), b = q.b.run (dx * 5, g2, k2, d2); float y = dx * .5f + a * 1.1f + b * .8f + (x - q.low) * (.3f * wd + .4f * wp), s = b * .5f - a * .25f;
            if (ww > .01f) { q.pm += 100. / sr; if (q.pm >= 1) q.pm -= 1; q.pw += whine * (1 + sag * std::exp (-q.t / .03f)) / sr; if (q.pw >= 1) q.pw -= std::floor (q.pw); const float am = .62f + .38f * sinTurn (q.pm), v = sinTurn (q.pw) * am; y += ww * (v * .95f + .12f * rng.bi() * am); s += ww * .3f * sinTurn (q.pw + .21 < 1 ? q.pw + .21 : q.pw - .79) * am; }
            q.t += 1 / sr; { const float k = q.g * top * (ww + (1 - ww) * lift); mid[j] = y * k; side[j] = s * k; } }
    }
    static constexpr float kWires = .5f;
};
} // namespace cip
