// ciperki: patterns. Four of them, one octave of notes each from C3. The first key of an octave plays the whole pattern,
// the next eleven play one lane each, for as long as they are held.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace cip {
constexpr int kPats = 4, kLanes = 11, kSteps = 64, kSplits = 8, kPatKeys = 48, kPatNote = 60, kPatMax = 41000; // kPatMax: numbers in the longest list
constexpr double kStepBeats[6] = { .125, 1 / 6., .25, 1 / 3., .5, 1 };

// Lilt: the steps of a beat, or of a few beats, are not equally long. from: where they are on paper, to: where they really fall, in beats
struct Lilt { static constexpr int N = 8; int n = 0; double per = 1; float from[N + 1] {}, to[N + 1] {};
    static double bend (const float* a, const float* b, int n, double per, double t) { const double c = std::floor (t / per + 1e-9), f = t - c * per; int i = 0; while (i < n - 1 && f >= a[i + 1]) ++i; return c * per + b[i] + (f - a[i]) / (a[i + 1] - a[i]) * (b[i + 1] - b[i]); }
    double at (double t) const { return n ? bend (from, to, n, per, t) : t; } double back (double t) const { return n ? bend (to, from, n, per, t) : t; } };
struct Pattern {
    struct Step { int n = 0; float p = 1, x = -1, y = 0, t = 0, v[kSplits] {}; };   // n hits, how likely, a spot of its own (x below 0: none), early or late
    struct Lane { int pad = 0, len = 16, used = 0; double beats = .25, push = 0; bool off = false; Step s[kSteps]; };
    float swing = 0, dens = 1, mul = 1; Lilt lilt; Lane l[kLanes];
};
struct Patterns {
    Pattern p[kPats];
    // swing, density, speed; after the four of them their lilts: how many beats, how many steps, where these are on paper and where they fall. For every lane: drum, length, step, timing, off, how many steps follow, and each step as index, n, p, x, y, t, strengths
    void read (const float* f, int n) {
        for (auto& q : p) { q = Pattern(); } int at = 0; const auto get = [&] { return at < n ? f[at++] : (at++, 0.f); }; const auto in = [&] (int a, int b) { return std::min (b, std::max (a, (int) get())); }; if (n < 4) return;
        for (auto& q : p) { if (at >= n) return; q.swing = std::min (.5f, std::max (0.f, get())); q.dens = std::min (1.f, std::max (.05f, get())); q.mul = std::min (4.f, std::max (.25f, get()));
            for (auto& l : q.l) { l.pad = in (0, 15); l.len = in (1, kSteps); l.beats = kStepBeats[in (0, 5)]; l.push = std::min (.25f, std::max (-.25f, get())); l.off = get() > .5f; const int c = in (0, kSteps);
                for (int k = 0; k < c; ++k) { auto& s = l.s[in (0, kSteps - 1)]; s.n = in (1, kSplits); s.p = get(); s.x = get(); s.y = get(); s.t = std::min (.5f, std::max (-.5f, get())); for (int j = 0; j < s.n; ++j) s.v[j] = std::min (1.f, std::max (0.f, get())); ++l.used; } } }
        for (auto& q : p) { auto& L = q.lilt; const float per = get(); const int c = in (0, Lilt::N); if (! (per >= .25f && per <= 16) || ! c) continue; L.per = per; for (float* z : { L.from, L.to }) for (int k = 1; k <= c; ++k) z[k] = std::max (z[k - 1] + .001f, std::min (per, get())); L.from[c] = L.to[c] = per; L.n = c; } // since version 6
    }
};
inline double warp (double t, double s) { if (s <= 0) return t; const double b = std::floor (t * 2), f = t * 2 - b; return (b + (f < .5 ? f * (1 + s) : (1 + s) / 2 + (f - .5) * (1 - s))) / 2; }
// when something x beats into a pattern sounds, and the way back
inline double unwarp (double t, double s) { if (s <= 0) return t; const double b = std::floor (t * 2), f = t * 2 - b, m = (1 + s) / 2; return (b + (f < m ? f / (1 + s) : .5 + (f - m) / (1 - s))) / 2; }
inline double when (const Pattern& p, double x) { return warp (p.lilt.at (x) / p.mul, p.swing); }
inline double whence (const Pattern& p, double t) { return p.lilt.back (unwarp (t, p.swing) * p.mul); }
// the same dice as in ui/pattern.js, so the picture shows which steps chance let through
inline float dice (int a, int b, int c) { uint32_t h = ((uint32_t) (a + 1) * 73856093u) ^ ((uint32_t) (b + 1) * 19349663u) ^ ((uint32_t) (c + 7) * 83492791u); h = (h ^ (h >> 13)) * 1274126177u; return (float) ((double) (h ^ (h >> 16)) / 4294967296.0); }

// finds the next hit of every sounding lane. No list, so lanes of any length can drift past each other forever
class PatternPlayer {
public:
    struct Hit { int pad; float vel, x, y; double at; };
    std::atomic<uint64_t> ui { 0 }, shown { 0 }; std::atomic<int> salt { 0 };        // keys held in the window; keys held by notes; what chance starts from
    bool on() const { return (ui.load (std::memory_order_relaxed) | notes) != 0; }
    void note (int key, float vel) { notes |= 1ull << key; keyVel[key] = std::min (1.27f, vel * 1.27f); }  // a note at velocity 100 plays the pattern as drawn
    void noteOff (int key) { notes &= ~(1ull << key); }
    void clear() { notes = 0; }
    void rewind (bool fresh) { cur = -1e9; for (auto& l : st) if (fresh) l = State(); else l.ready = false; } // fresh: playing starts. Otherwise the song only jumped
    void changed() { for (auto& l : st) l.ready = false; }                           // the pattern was edited: look again
    // calls play for every hit that starts now, and returns after how many samples the next one comes (or len)
    template <class F> int run (const Patterns& P, double a, double bps, int len, F&& play) {
        const double eps = bps * .5; if (std::abs (a - cur) > .25) { for (auto& l : st) l.ready = false; for (auto& t : last) t = -9; cur = a - eps; } const uint64_t u = ui.load (std::memory_order_relaxed), all = u | notes; shown.store (notes, std::memory_order_relaxed);
        double next = 1e18; Hit now[16]; bool any[16] {};
        for (int pi = 0; pi < kPats; ++pi) for (int li = 0; li < kLanes; ++li) {
            const auto& p = P.p[pi]; const auto& l = p.l[li]; auto& s = st[pi * kLanes + li]; const int whole = pi * 12, own = whole + 1 + li; const bool go = ((all >> whole | all >> own) & 1) != 0 && l.used && ! l.off; if (! go) { if (s.on) { s.on = s.ready = false; s.offAt = a; } continue; }
            if (! s.ready) { const double grace = s.on || a - s.offAt < .1 ? 0 : .06; seek (p, l, s, pi * 16 + li, s.on ? std::max (cur, a - eps) : a - eps - grace); s.on = s.ready = true; } // a key pressed a moment late still gets the first hit
            while (s.at < a + eps) { if (s.v > 0) { const auto g = [&] (int k) { return (all >> k & 1) ? (notes >> k & 1 ? keyVel[k] : 1.f) : 0.f; }; const float v = std::min (1.f, s.v * std::max (g (whole), g (own))); auto& h = now[l.pad]; if ((! any[l.pad] || v > h.vel) && std::abs (s.at - last[l.pad]) > .012) { h = { l.pad, v, s.x, s.y, s.at }; any[l.pad] = true; } } seek (p, l, s, pi * 16 + li, s.at + 1e-7); }
            next = std::min (next, s.at); }
        for (int i = 0; i < 16; ++i) if (any[i]) { last[i] = now[i].at; play (now[i]); }
        cur = a + eps; return std::max (1, std::min (len, (int) std::ceil (std::min (1e6, (next - a) / bps - .5))));
    }
private:
    struct State { bool on = false, ready = false; double at = 1e18, offAt = -1e9; float v = 0, x = -1, y = 0; }; State st[kPats * kLanes]; double cur = -1e9, last[16] { -9, -9, -9, -9, -9, -9, -9, -9, -9, -9, -9, -9, -9, -9, -9, -9 }; uint64_t notes = 0; float keyVel[kPatKeys] {};
    void seek (const Pattern& p, const Pattern::Lane& l, State& s, int id, double from) const {
        const double sl = l.beats / p.mul; const float least = (1 - p.dens) * .95f; const int z = salt.load (std::memory_order_relaxed); s.at = 1e18; s.v = 0;
        const long long k0 = (long long) std::floor (whence (p, std::max (0., from - l.push)) / l.beats) - 2 - (long long) std::ceil (.13 / sl); const double reach = .75 + sl; double end = 0;
        for (long long k = std::max (0ll, k0), n = 0; n < 4 * kSteps; ++k, ++n) { // early and late steps may swap places, so look a little further than the first find
            const double base = when (p, k * l.beats) + l.push; end = base; if (s.v > 0 && base > s.at + reach) return; const auto& q = l.s[k % l.len]; if (! q.n || (q.p < 1 && dice (id, (int) k, 5 + z) >= q.p)) continue;
            for (int j = 0; j < q.n; ++j) { if (q.v[j] <= .02f || q.v[j] < least) continue; const double b = when (p, (k + (double) j / q.n) * l.beats) + l.push + q.t; if (b >= from && b < s.at) { s.at = b; s.v = q.v[j]; s.x = q.x; s.y = q.y; } } }
        if (s.v <= 0) { s.at = std::max (end, from + .01); } // nothing for a long while: come back and look on from there
    }
};
} // namespace cip
