// Simplify and Complicate: three pairs of materials that change how a drum is worked out.
//
//   tone    Silk pulls the overtones onto each other's harmonics and takes the metal out. Rust pushes them apart until they beat, and
//           shakes loose parts
//   hit     Wool is a soft beater on a damped drum. Porcelain is a hard contact on something thin that rings on top
//   amount  Polyester lets the strongest part of a sound push the others out, and breaks noise into single static clicks. Bark brings the
//           weak parts up and makes every hit come out a little different
//
// What is here are the small parts they need. How they change the sound itself is Engine::cloth.
#pragma once
#include "Core.h"

namespace cip {
enum Cloth { C_TONE, C_HIT, C_AMOUNT, kCloth }; // below zero: Silk, Wool, Polyester. Above: Rust, Porcelain, Bark

struct Ring2 { // a small resonance that is struck
    float a = 0, b = 0, c = 0, s = 0; void set (float hz, float sec, float sr) { const float r = std::exp (-1 / (sec * sr)), w = 6.2831853f * std::min (hz, sr * .45f) / sr; c = r * std::cos (w); s = r * std::sin (w); }
    float run (float x) { const float y = a * c - b * s + x; b = a * s + b * c; a = y; return b; } };

// Loose parts on a drum that shakes: each lies on the surface, is thrown up by the movement, and lands again. The harder it shakes, the longer
// it flies, and when the drum no longer moves enough to lift it, it stays down
struct Rattle {
    static constexpr int M = 5; float t[M] {}, amp[M] {}, pan[M] {}, w[M] {}; Ring2 r[M][2]; float env = 0; bool on = false; Rng rng;
    void start (float seed, Rng& r0, float sr) { rng.seed (r0.next()); on = true; for (int i = 0; i < M; ++i) { const float h = hash01 (i * 3.7f + seed * 29), g = hash01 (i * 5.9f + seed * 13); w[i] = .5f + h; pan[i] = 2 * g - 1; const float f = 950 * std::exp2 (h * 2.2f); r[i][0].set (f, .012f + .03f * g, sr); r[i][1].set (f * (2.3f + .9f * g), .006f + .016f * h, sr); t[i] = (.004f + .02f * rng.uni()) * sr; amp[i] = 0; } }
    // body: what the drum is doing. amt: how many are loose, and how loud
    void run (const float* body, float amt, float* mid, float* side, int n, float sr) {
        const float dc = std::exp (-1 / (.018f * sr)), g = amt * .24f; float top = 0;
        for (int j = 0; j < n; ++j) { const float x = std::abs (body[j]); env = std::max (x, env * dc); float m = 0, s = 0;
            for (int i = 0; i < M; ++i) { float k = 0; if (--t[i] <= 0) { const float e = env * w[i]; if (e > .02f && i < 1 + (int) (amt * M)) { k = std::sqrt (std::min (1.f, e)) * (.35f + .65f * rng.uni()); t[i] = (.0035f + .021f * std::sqrt (std::min (1.f, e)) * (.4f + rng.uni())) * sr; } else t[i] = .004f * sr; } const float y = r[i][0].run (k * .5f) + r[i][1].run (k * .3f); m += y; s += y * pan[i]; }
            mid[j] += m * g; side[j] += s * g * .7f; top = std::max (top, std::abs (m)); }
        if (env < 1e-4f && top < 1e-5f) on = false; }
};

// What rings on top of a cup or a plate when something hard touches it
struct Chink {
    Ring2 r[3]; float left = 0, e = 0; void strike (float seed, float hard, float sr) { for (int i = 0; i < 3; ++i) { static const float lo[3] = { 2500, 4300, 7300 }; r[i].set (lo[i] * std::exp2 (.65f * hash01 (seed * 17 + i * 2.7f)), (.07f - .017f * i) * (.6f + .8f * hash01 (seed * 7 + i)), sr); } e = std::pow (std::max (.02f, hard), 1.2f); left = .5f * sr; }
    void run (float amt, float* L, float* R, int n) { if (left <= 0) return; left -= n; float x = e * amt; e = 0; for (int j = 0; j < n; ++j) { const float a = r[0].run (x), b = r[1].run (x * .6f), c = r[2].run (x * .4f); x = 0; L[j] += a + b * .7f + c * .4f; R[j] += a + b * .4f + c * .7f; } }
};

// Noise that comes apart: fewer and fewer of its samples are let through, until single clicks are left. They fall in the same places on every hit
struct Static {
    Rng rng; float next = 0, z1 = 0, z2 = 0, pan = 0, e = 0, top = 0, gap = 0; int tick = 0, more = 0, wait = 0;
    void strike (float seed) { rng.seed ((uint64_t) (seed * 1e6) + 99); tick = 0; more = 2 + (int) (rng.uni() * 3); gap = 0; wait = 1; top = e = 0; }
    // air, side: the noise, replaced here. x: how far apart it has come, 0 to 1. hz: its colour. own: how loud a click of its own may be
    void run (float* air, float* side, float x, float hz, float own, int n, float sr) {
        const float in = sstep (.06f, .5f, x), rate = 9000 * std::exp2 (-7.7f * std::pow (x, .8f)), f = 2 * std::sin (3.1415927f * std::min (hz, sr * .16f) / sr), damp = mixf (.9f, .2f, sstep (.3f, 1.f, x)), unit = std::sqrt (2 * damp / f), // a click of 1 carries the energy of one sample of 1
            g = std::min (4.2f / (unit * f), .5f * std::sqrt (std::max (1.f, sr / rate))) * unit, mine = own * sstep (.45f, 1.f, x) * .9f / (unit * f) * unit, dc = std::exp (-1 / (.0025f * sr));
        for (int j = 0; j < n; ++j) { float k = 0; e = std::max (std::abs (air[j]), e * dc);
            if (wait) { top = std::max (top, e); if (++wait > (int) (.045f * sr) || (e < top * .8f && top > 1e-5f && wait > (int) (.0008f * sr))) { wait = 0; next = 0; e = top; } } // the first one falls where the noise is loudest
            else if (--next <= 0) { k = e * g * (.75f + .5f * rng.uni()) * (rng.uni() < .5f ? -1.f : 1.f); next = std::max (1.f, -std::log (rng.uni() + 1e-6f) * sr / rate); pan = rng.bi(); }
            if (mine > 1e-5f && more > 0 && --gap <= 0) { if (tick) { k += mine * (rng.uni() < .5f ? -1.f : 1.f) * (.5f + .5f * rng.uni()); pan = rng.bi(); --more; } tick = 1; gap = (.018f + .11f * rng.uni() * rng.uni()) * sr; }
            z1 += f * z2; const float h = k - z1 - damp * z2; z2 += f * h; air[j] = air[j] * (1 - in) + z2 * in; side[j] = side[j] * (1 - in) + z2 * pan * .5f * in; } }
};
} // namespace cip
