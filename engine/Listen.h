// Listens to a drum loop or a whole recording and says which drums are in it.
//   1  onsets: spectral flux on a log spectrum with a frequency max-filter, so ringing and vibrato don't count as hits
//   2  ears: a small neural network hears which kinds of drum are in each hit, several at once (weights in Ears.h)
//   3  groups: hits that are the same drum are clustered by their spectrum over time
//   4  for every drum: the cleanest hits, and what else sounded with them
//   5  tempo and groove
// Input is mono at 48 kHz. Work is cut into small steps so an interface can stay responsive.
#pragma once
#include "Engine.h"
#include <complex>
#include <memory>
#include <vector>
#if __has_include("Ears.h") && ! defined(CIP_NO_EARS)
 #include "Ears.h"
 #define CIP_EARS 1
#endif

namespace cip {
using cf = std::complex<float>;
struct FftF { int n; std::vector<cf> w; explicit FftF (int size) : n (size), w ((size_t) size / 2) { for (int i = 0; i < n / 2; ++i) w[(size_t) i] = cf ((float) std::cos (2 * kPi * i / n), (float) -std::sin (2 * kPi * i / n)); }
    void run (cf* a) const { for (int i = 1, j = 0; i < n; ++i) { int b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap (a[i], a[j]); } for (int l = 2; l <= n; l <<= 1) { const int st = n / l, h = l / 2; for (int i = 0; i < n; i += l) for (int k = 0; k < h; ++k) { const cf u = w[(size_t) (k * st)], v = a[i + k + h]; const cf t (v.real() * u.real() - v.imag() * u.imag(), v.real() * u.imag() + v.imag() * u.real()); a[i + k + h] = a[i + k] - t; a[i + k] += t; } } } };

class Listener {
public:
    static constexpr int kHop = 240, kLB = 24, kLS = 6, kCls = 9, kIn = kLS * kLB + 4 + 5; // six time slices of 24 bands: before the hit, then 0-20-30-60-115-200 ms
    enum Cls { KICK, SNARE, CLAP, HAT, CYMBAL, SHAKER, TOM, BLOCK, BELL };
    struct Hit { int at = 0, gap = 0, cl = -1, valid = 0; float amp = 0, iso = 0; float p[kCls] {}, s[kLS * kLB] {}, ex[5] {}; };
    struct Event { int at; int drum; float vel; };
    struct Drum { int cls = 0; float conf = 0, pitch = 0, decay = 0, loud = 0; std::vector<int> hits; int best = -1; bool alone = true; int with = 0; }; // hits: cleanest first. alone: false when it was only ever heard together with other drums (bits in 'with')

    std::vector<float> x; std::vector<Hit> hits; std::vector<Drum> drums; std::vector<Event> events; double bpm = 0, start = 0, beats = 0; bool isLoop = false;

    void begin (const float* in, int n) { x.assign (in, in + n); float pk = 1e-9f; for (float v : x) pk = std::max (pk, std::abs (v)); for (float& v : x) v /= pk; hits.clear(); drums.clear(); events.clear(); frames = n / kHop + 1; E.assign ((size_t) frames * kLB, 0); at = 0; stage = 0; setup(); }
    float step() { // returns 0..1
        if (stage == 0) { const int to = std::min (frames, at + 160); spectra (at, to); at = to; if (at >= frames) stage = 1; return .85f * at / frames; }
        if (stage == 1) { findOnsets(); stage = 2; at = 0; return .86f; }
        if (stage == 2) { const int to = std::min ((int) hits.size(), at + 60); for (int i = at; i < to; ++i) describe (hits[(size_t) i]); at = to; if (at >= (int) hits.size()) { weed(); stage = 3; } return .93f; }
        if (stage == 3) { tempo(); stage = 4; return .95f; } if (stage == 4) { group(); stage = 5; } return 1;
    }
    void input (const Hit& h, float* f) const { // what the network sees
        float mx = 1e-12f; for (int k = kLB; k < 4 * kLB; ++k) if (k / kLB <= h.valid) mx = std::max (mx, h.s[k]);
        for (int sl = 0; sl < kLS; ++sl) for (int b = 0; b < kLB; ++b) f[sl * kLB + b] = sl == 0 || sl <= h.valid ? std::max (-60.f, std::min (6.f, 10 * std::log10 (h.s[sl * kLB + b] / mx + 1e-9f))) / 30 + 1 : -1.f; float* g = f + kLS * kLB; for (int i = 0; i < 4; ++i) g[i] = h.valid >= i + 2 ? 1.f : 0.f; for (int i = 0; i < 5; ++i) g[4 + i] = h.ex[i];
    }
    static float distance (const Hit& a, const Hit& b) { // average difference in dB between two hits, level-matched, over the time both are heard
        const int v = std::max (1, std::min (a.valid, b.valid)); float ea = 1e-12f, eb = 1e-12f; for (int k = kLB; k < (v + 1) * kLB; ++k) { ea += a.s[k]; eb += b.s[k]; } float d = 0, w = 0; for (int k = kLB; k < (v + 1) * kLB; ++k) { const float p = a.s[k] / ea, q = b.s[k] / eb, m = std::max (p, q); if (m < 3e-5f) continue; const float wt = std::pow (m, .3f); d += wt * std::min (25.f, std::abs (4.3429448f * std::log ((p + 1e-5f) / (q + 1e-5f)))); w += wt; } float c = 0; for (int i = 0; i < kCls; ++i) c += std::abs (a.p[i] - b.p[i]); return d / (w + 1e-9f) + c * 2.2f;
    }
    // an audio excerpt that starts at a hit and stops before the next one, or after 'most' samples
    std::vector<float> cut (const Hit& h, int most, int pre = 48) const { const int a = std::max (0, h.at - pre), n = std::min ({ most, h.gap + pre - 96, (int) x.size() - a }); std::vector<float> o (x.begin() + a, x.begin() + a + std::max (0, n)); const int f = std::min ((int) o.size(), 96); for (int i = 0; i < f; ++i) o[o.size() - 1 - (size_t) i] *= (float) i / f; return o; }

private:
    float loudest = 1; int frames = 0, at = 0, stage = 0; std::vector<float> E; std::unique_ptr<FftF> f1, f2, f4; std::vector<float> w1, w2, w4; int lo1[kLB + 1], lo2[kLB + 1]; int split = 0; std::vector<cf> buf; std::vector<float> flux;

    void setup() {
        f1 = std::make_unique<FftF> (1024); f2 = std::make_unique<FftF> (2048); f4 = std::make_unique<FftF> (4096); const auto hann = [] (std::vector<float>& w, int n) { w.resize ((size_t) n); for (int i = 0; i < n; ++i) w[(size_t) i] = (float) (.5 - .5 * std::cos (2 * kPi * (i + .5) / n)); }; hann (w1, 1024); hann (w2, 2048); hann (w4, 4096); buf.resize (4096);
        split = 0; for (int b = 0; b <= kLB; ++b) { const double f = 38 * std::pow (18500. / 38, (double) b / kLB); lo1[b] = std::max (b ? lo1[b - 1] + 1 : 1, (int) std::lround (f * 1024 / 48000)); lo2[b] = std::max (b ? lo2[b - 1] + 1 : 1, (int) std::lround (f * 2048 / 48000)); if (f < 700) split = b; }
    }
    void spectra (int from, int to) { // two real frames per complex transform
        const int N = (int) x.size(); const auto run = [&] (const FftF& f, const std::vector<float>& w, const int* lo, int b0, int b1) { const int n = f.n; const float nrm = 1.f / (n * .375f * n); for (int t = from; t < to; t += 2) { const int c0 = t * kHop - n / 2, c1 = c0 + kHop; for (int i = 0; i < n; ++i) { const int p = c0 + i, q = c1 + i; buf[(size_t) i] = cf (p >= 0 && p < N ? x[(size_t) p] * w[(size_t) i] : 0, q >= 0 && q < N ? x[(size_t) q] * w[(size_t) i] : 0); } f.run (buf.data());
                for (int b = b0; b < b1; ++b) { float e0 = 0, e1 = 0; for (int k = lo[b]; k < std::min (n / 2, lo[b + 1]); ++k) { const cf a = buf[(size_t) k], z = std::conj (buf[(size_t) (n - k)]); e0 += std::norm (a + z); e1 += std::norm (a - z); } E[(size_t) (t * kLB + b)] = e0 * .25f * nrm; if (t + 1 < frames) E[(size_t) ((t + 1) * kLB + b)] = e1 * .25f * nrm; } } };
        run (*f2, w2, lo2, 0, split); run (*f1, w1, lo1, split, kLB);
    }
    const float* fr (int t) const { return E.data() + (size_t) std::max (0, std::min (frames - 1, t)) * kLB; }

    void findOnsets() {
        std::vector<float> tot ((size_t) frames); for (int t = 0; t < frames; ++t) { float e = 0; for (int b = 0; b < kLB; ++b) e += fr (t)[b]; tot[(size_t) t] = e; } std::vector<float> so = tot; std::sort (so.begin(), so.end()); const float ref = std::max (1e-9f, so[(size_t) (so.size() * .97)]), fl = ref * 2e-5f; std::vector<float> L (E.size()); for (size_t i = 0; i < E.size(); ++i) L[i] = std::log10 (E[i] + fl);
        flux.assign ((size_t) frames, 0); for (int t = 0; t < frames; ++t) { float s = 0, lw = 0; const float* a = L.data() + (size_t) t * kLB; const int u = t - 2; for (int b = 0; b < kLB; ++b) { float m = -9e9f; if (u >= 0) { const float* q = L.data() + (size_t) u * kLB; for (int c = std::max (0, b - 1); c <= std::min (kLB - 1, b + 1); ++c) m = std::max (m, q[c]); } else m = std::log10 (fl); const float d = std::max (0.f, a[b] - m); s += d; if (b < 6) lw += d; } flux[(size_t) t] = s / kLB + .5f * lw / 6; }
        int last = -99; float lastV = 0; const int N = (int) x.size();
        for (int t = 0; t < frames; ++t) { const float v = flux[(size_t) t]; bool pk = v > .11f; for (int u = std::max (0, t - 4); u <= std::min (frames - 1, t + 4) && pk; ++u) if (flux[(size_t) u] > v || (flux[(size_t) u] == v && u < t)) pk = false; if (! pk) continue; float m = 0; int c = 0; for (int u = std::max (0, t - 24); u <= std::min (frames - 1, t + 6); ++u) { m += flux[(size_t) u]; ++c; } if (v < m / c * 1.27f + .065f) continue;
            float e = 0, before = 1e-12f; for (int u = t; u < std::min (frames, t + 6); ++u) e = std::max (e, tot[(size_t) u]); for (int u = std::max (0, t - 5); u <= std::max (0, t - 3); ++u) before = std::max (before, t >= 3 ? tot[(size_t) u] : 1e-12f); if (e < ref * 3e-4f) continue; (void) before; if (t - last < 6 && v < lastV * 1.6f) continue; if (t - last < 6 && ! hits.empty()) hits.pop_back();
            Hit h; h.at = refine (t, N); if (! hits.empty() && h.at - hits.back().at < 1000) continue; hits.push_back (h); last = t; lastV = v; }
        for (size_t i = 0; i < hits.size(); ++i) hits[i].gap = (i + 1 < hits.size() ? hits[i + 1].at : N) - hits[i].at;
    }
    int refine (int t, int N) const { // the millisecond where the sound starts to rise the most
        const int a = std::max (0, t * kHop - 480), b = std::min (N, t * kHop + 1100), M = (b - a) / 48; if (M < 6) return a; std::vector<float> e ((size_t) M); float mx = 1e-9f; for (int m = 0; m < M; ++m) { float s = 0, r = 0; for (int i = a + m * 48; i < a + m * 48 + 48 && i + 4 < N; ++i) { s += std::abs (x[(size_t) i] - 2 * x[(size_t) i + 2] + x[(size_t) i + 4]); r += std::abs (x[(size_t) i]); } e[(size_t) m] = s + .12f * r; mx = std::max (mx, e[(size_t) m]); }
        int best = 0; float bs = -1; for (int m = 0; m < M - 1; ++m) { float pre = mx * .015f; for (int k = std::max (0, m - 4); k < m; ++k) pre = std::max (pre, e[(size_t) k]); float post = 0; for (int k = m; k < std::min (M, m + 5); ++k) post = std::max (post, e[(size_t) k]); const float r = std::log (post / pre) * std::sqrt (post / mx) * (e[(size_t) m] > post * .12f ? 1.f : .3f); if (r > bs) { bs = r; best = m; } } return a + best * 48;
    }
    void weed() { // false alarms: nothing the ears know was struck there
       #if CIP_EARS
        std::vector<Hit> k; for (auto& h : hits) { float m = 0; for (float p : h.p) m = std::max (m, p); if (m > .32f) k.push_back (h); } if (k.size() * 3 > hits.size()) hits = k; for (size_t i = 0; i < hits.size(); ++i) hits[i].gap = (i + 1 < hits.size() ? hits[i + 1].at : (int) x.size()) - hits[i].at;
       #endif
    }
    void describe (Hit& h) {
        static const int from[kLS] = { -5, 2, 4, 7, 13, 23 }, to[kLS] = { -3, 3, 6, 12, 22, 40 }; const int f = (h.at + kHop / 2) / kHop, room = h.gap / kHop - 2; h.valid = 1; for (int sl = 2; sl < kLS; ++sl) if (room >= from[sl] + (to[sl] - from[sl]) / 3) h.valid = sl; float pre[kLB]; for (int sl = 0; sl < kLS; ++sl) for (int b = 0; b < kLB; ++b) { float e = 0; int c = 0; for (int t = from[sl]; t <= to[sl]; ++t) { if (sl && t > from[sl] && t > room) break; if (f + t < 0) continue; e += fr (f + t)[b]; ++c; } e = c ? e / c : 0; if (! sl) { pre[b] = e; h.s[b] = e; } else h.s[sl * kLB + b] = std::max (e - .7f * pre[b], e * .03f) + 1e-12f; }
        float e = 0, p = 0; for (int b = 0; b < kLB; ++b) { e += std::max ({ h.s[kLB + b], h.s[2 * kLB + b], h.s[3 * kLB + b] }); p += pre[b]; } h.amp = std::sqrt (e); h.iso = p / (e + 1e-12f);
        // fine spectrum just after the strike: how tonal each range is, and the lowest strong tone
        const int n = std::min ({ 4096, std::max (1024, h.gap - 200), (int) x.size() - h.at - 144 }); for (auto& v : buf) v = 0; for (int i = 0; i < n; ++i) buf[(size_t) i] = x[(size_t) (h.at + 144 + i)] * (.5f - .5f * std::cos (6.2831853f * (i + .5f) / n)); f4->run (buf.data()); static const int rg[4] = { 17, 85, 340, 1024 }; for (int r = 0; r < 3; ++r) { double lg = 0, s = 1e-15; for (int k = rg[r]; k < rg[r + 1]; ++k) { const double q = std::norm (buf[(size_t) k]) + 1e-12; lg += std::log (q); s += q; } h.ex[r] = (float) (std::exp (lg / (rg[r + 1] - rg[r])) / (s / (rg[r + 1] - rg[r]))) * 1.6f; }
        double be = 0, all = 1e-12; int bk = 3; for (int k = 3; k < 1500; ++k) { const double q = std::norm (buf[(size_t) k]); all += q; if (k < 40 && q > be) { be = q; bk = k; } } h.ex[3] = (float) std::log2 (bk * 11.72 / 40) / 3.5f; h.ex[4] = (float) std::sqrt (be / all) * 1.5f; hear (h);
    }
    void hear (Hit& h) const {
       #if CIP_EARS
        float in[kIn]; input (h, in); float a[ears::H1], b[ears::H2]; for (int i = 0; i < kIn; ++i) in[i] = (in[i] - ears::mean[i] * ears::ms) * ears::inv[i] * ears::is; for (int j = 0; j < ears::H1; ++j) { float t = ears::b1[j] * ears::sb1; for (int i = 0; i < kIn; ++i) t += in[i] * ears::w1[j * kIn + i] * ears::s1; a[j] = std::max (0.f, t); } for (int j = 0; j < ears::H2; ++j) { float t = ears::b2[j] * ears::sb2; for (int i = 0; i < ears::H1; ++i) t += a[i] * ears::w2[j * ears::H1 + i] * ears::s2; b[j] = std::max (0.f, t); } for (int j = 0; j < kCls; ++j) { float t = ears::b3[j] * ears::sb3; for (int i = 0; i < ears::H2; ++i) t += b[i] * ears::w3[j * ears::H2 + i] * ears::s3; h.p[j] = 1 / (1 + std::exp (-t)); }
       #else
        (void) h;
       #endif
    }

    struct Cluster { std::vector<int> h; Hit mid; int mask = 0; float lp[kCls] {}; };
    // where a sound sits in the bar says something about what it is: loud hits on beats two and four are rarely a hat
    void context (Cluster& c, float top) const {
        if (bpm <= 0 || c.h.size() < 2) return; int back = 0; std::vector<char> on ((size_t) std::max (1., std::ceil (beats / 2)), 0); double amp = 0; for (int i : c.h) { const Hit& h = hits[(size_t) i]; amp += h.amp; const double b = (h.at / 48000. - start) * bpm / 60, q = (b - 1) / 2, d = std::abs (q - std::round (q)) * 2; if (d < .13) { ++back; const int k = (int) std::lround (q); if (k >= 0 && k < (int) on.size()) on[(size_t) k] = 1; } }
        int cov = 0; for (char o : on) cov += o; const float s = (float) cov / on.size() * std::sqrt ((float) back / c.h.size()), loud = clamp01 ((float) (amp / c.h.size()) / top * 1.6f - .2f); c.lp[SNARE] += 3.4f * s * loud; c.lp[CLAP] += 1.2f * s * loud; for (int j : { (int) HAT, (int) CYMBAL, (int) SHAKER }) c.lp[j] -= (3.4f * s + .8f) * loud * loud; for (int j = 0; j < kCls; ++j) c.mid.p[j] = 1 / (1 + std::exp (-c.lp[j]));
    }
    static bool lowDrum (int c) { return c == KICK || c == TOM; } static bool highDrum (int c) { return c == HAT || c == CYMBAL || c == SHAKER; }
    static float logit (float p) { p = std::max (.002f, std::min (.998f, p)); return std::log (p / (1 - p)); }
    Cluster summary (std::vector<int> m) const { // the middle of the least covered hits
        Cluster c; std::sort (m.begin(), m.end(), [&] (int a, int b) { return clean (hits[(size_t) a]) > clean (hits[(size_t) b]); }); c.h = m; const size_t n = std::min<size_t> (9, m.size()); c.mid = hits[(size_t) m[0]]; std::vector<float> v; for (int k = 0; k < kLS * kLB; ++k) { const int sl = k / kLB; v.clear(); for (size_t i = 0; i < n; ++i) { const Hit& h = hits[(size_t) m[i]]; if (sl > h.valid) continue; v.push_back (h.s[k] / (h.amp * h.amp + 1e-12f)); } if (v.empty()) continue; std::sort (v.begin(), v.end()); c.mid.s[k] = v[(v.size() - 1) / 2]; c.mid.valid = std::max (c.mid.valid, sl); } c.mid.amp = 1;
        for (int j = 0; j < kCls; ++j) { double s = 0, w = 0; for (int i : m) { const Hit& h = hits[(size_t) i]; const double q = .15 + clean (h); s += q * logit (h.p[j]); w += q; } c.lp[j] = (float) (s / w); c.mid.p[j] = 1 / (1 + std::exp (-c.lp[j])); }
        context (c, loudest); int top = 0; for (int j = 0; j < kCls; ++j) { if (c.lp[j] > 0) c.mask |= 1 << j; if (c.lp[j] > c.lp[top]) top = j; } if (! c.mask) c.mask = 1 << top; prune (c, top); return c;
    }
    static void prune (Cluster& c, int top) { // of two kinds that sound alike keep the likelier one
        static const int alike[][2] = { { HAT, CYMBAL }, { HAT, SHAKER }, { CYMBAL, SHAKER }, { SNARE, CLAP }, { TOM, KICK }, { BLOCK, BELL }, { BLOCK, TOM }, { SNARE, TOM } }; for (auto& a : alike) if ((c.mask >> a[0] & 1) && (c.mask >> a[1] & 1)) c.mask &= ~(1 << (c.lp[a[0]] >= c.lp[a[1]] ? a[1] : a[0])); int n = 0; for (int j = 0; j < kCls; ++j) n += c.mask >> j & 1; while (n > 3) { int w = -1; for (int j = 0; j < kCls; ++j) if ((c.mask >> j & 1) && j != top && (w < 0 || c.lp[j] < c.lp[w])) w = j; c.mask &= ~(1 << w); --n; }
    }
    static float clean (const Hit& h) { return std::min (1.f, h.gap / 14400.f) * (1 / (1 + 25 * h.iso)); }
    static int bits (int m) { int n = 0; for (; m; m &= m - 1) ++n; return n; }

    void group() {
        const int N = (int) hits.size(); if (! N) return; { std::vector<float> a; for (auto& h : hits) a.push_back (h.amp); std::sort (a.begin(), a.end()); loudest = a[(size_t) ((a.size() - 1) * .93)] + 1e-9f; }
        // average-link clustering of the clearest hits; the rest join the nearest cluster
        std::vector<int> pick ((size_t) N); for (int i = 0; i < N; ++i) pick[(size_t) i] = i; if (N > 260) { std::sort (pick.begin(), pick.end(), [&] (int a, int b) { return clean (hits[(size_t) a]) > clean (hits[(size_t) b]); }); pick.resize (260); } const int M = (int) pick.size(); std::vector<float> D ((size_t) (M * M), 0); for (int i = 0; i < M; ++i) for (int j = 0; j < i; ++j) D[(size_t) (i * M + j)] = D[(size_t) (j * M + i)] = distance (hits[(size_t) pick[(size_t) i]], hits[(size_t) pick[(size_t) j]]);
        std::vector<std::vector<int>> cl ((size_t) M); std::vector<int> live; for (int i = 0; i < M; ++i) { cl[(size_t) i] = { pick[(size_t) i] }; live.push_back (i); }
        while (live.size() > 1) { float best = kSame; int a = -1, b = -1; for (size_t i = 0; i < live.size(); ++i) for (size_t j = 0; j < i; ++j) { const float d = D[(size_t) (live[i] * M + live[j])]; if (d < best) { best = d; a = live[j]; b = live[i]; } } if (a < 0) break; const float na = (float) cl[(size_t) a].size(), nb = (float) cl[(size_t) b].size(); for (int k : live) if (k != a && k != b) { const float d = (D[(size_t) (a * M + k)] * na + D[(size_t) (b * M + k)] * nb) / (na + nb); D[(size_t) (a * M + k)] = D[(size_t) (k * M + a)] = d; } cl[(size_t) a].insert (cl[(size_t) a].end(), cl[(size_t) b].begin(), cl[(size_t) b].end()); live.erase (std::find (live.begin(), live.end(), b)); }
        std::vector<Cluster> C; for (int k : live) C.push_back (summary (cl[(size_t) k])); if (M < N) { std::vector<std::vector<int>> g; for (auto& c : C) g.push_back (c.h); std::vector<char> in ((size_t) N, 0); for (int i : pick) in[(size_t) i] = 1; for (int i = 0; i < N; ++i) if (! in[(size_t) i]) { size_t b = 0; float bd = 1e9f; for (size_t k = 0; k < C.size(); ++k) { const float d = distance (hits[(size_t) i], C[k].mid); if (d < bd) { bd = d; b = k; } } g[b].push_back (i); } C.clear(); for (auto& q : g) C.push_back (summary (q)); }

        // drums heard on their own first. Clusters of the same kind that sound alike are one drum played in different ways
        struct Own { int cls; std::vector<int> cl; }; std::vector<Own> own; std::vector<int> ord ((size_t) C.size()); for (size_t i = 0; i < ord.size(); ++i) ord[i] = (int) i; std::sort (ord.begin(), ord.end(), [&] (int a, int b) { return C[(size_t) a].h.size() > C[(size_t) b].h.size(); });
        for (int i : ord) { const Cluster& c = C[(size_t) i]; if (bits (c.mask) != 1) continue; int cls = 0; while (! (c.mask >> cls & 1)) ++cls; Own* to = nullptr; float bd = c.h.size() < 2 && N > 24 ? kAlike * 1.5f : kAlike; for (auto& o : own) if (o.cls == cls) for (int k : o.cl) { const float d = distance (C[(size_t) k].mid, c.mid); if (d < bd) { bd = d; to = &o; } } if (to) to->cl.push_back (i); else own.push_back ({ cls, { i } }); }
        // kinds that only ever sounded together with something else
        for (int j = 0; j < kCls; ++j) { bool have = false; for (auto& o : own) have |= o.cls == j; if (have) continue; int b = -1; float bs = -1e9f; for (size_t i = 0; i < C.size(); ++i) if (C[i].mask >> j & 1) { const float s = C[i].lp[j] - bits (C[i].mask) + .3f * std::log ((float) C[i].h.size()); if (s > bs) { bs = s; b = (int) i; } } if (b >= 0 && C[(size_t) b].lp[j] > .4f) own.push_back ({ j, { b } }); }
        for (auto& o : own) { Drum d; d.cls = o.cls; for (int k : o.cl) d.hits.insert (d.hits.end(), C[(size_t) k].h.begin(), C[(size_t) k].h.end()); const Cluster& c = C[(size_t) o.cl[0]]; d.alone = bits (c.mask) == 1; d.with = c.mask & ~(1 << o.cls); float mx = 0; for (int i : d.hits) mx = std::max (mx, hits[(size_t) i].amp); const auto sc = [&] (int i) { const Hit& h = hits[(size_t) i]; return clean (h) * std::pow (h.amp / mx, .5f) / (1 + .12f * distance (h, c.mid)); }; std::sort (d.hits.begin(), d.hits.end(), [&] (int a, int b) { return sc (a) > sc (b); }); d.best = d.hits[0]; const Hit& h = hits[(size_t) d.best]; d.conf = c.mid.p[o.cls]; d.pitch = 40 * std::exp2 (h.ex[3] * 3.5f); float e1 = 0, e2 = 0; for (int b = 0; b < kLB; ++b) { e1 += c.mid.s[kLB + b]; e2 += c.mid.s[std::min (4, c.mid.valid) * kLB + b]; } d.decay = std::sqrt (e2 / (e1 + 1e-12f)); { std::vector<float> a; for (int i : d.hits) a.push_back (d.alone ? hits[(size_t) i].amp : level (hits[(size_t) i], d.cls)); std::sort (a.begin(), a.end()); d.loud = a[(a.size() - 1) * 9 / 10] / loudest; } drums.push_back (d); }
        // which drums each hit is made of, and how hard
        const auto drumOf = [&] (int j, size_t i) { int b = -1; float bd = 1e9f; for (size_t q = 0; q < own.size(); ++q) if (own[q].cls == j) { float dd = 1e9f; for (int k : own[q].cl) dd = std::min (dd, k == (int) i ? 0 : part (C[(size_t) k].mid, C[i].mid, j)); if (dd < bd) { bd = dd; b = (int) q; } } return b; };
        const auto madeOf = [&] (size_t i, const Hit& h) { Cluster c; int t = 0; for (int j = 0; j < kCls; ++j) { c.lp[j] = kOwn * logit (h.p[j]) + (1 - kOwn) * C[i].lp[j]; if (c.lp[j] > c.lp[t]) t = j; } for (int j = 0; j < kCls; ++j) if (c.lp[j] > 0 || (j == t && c.lp[j] > -1.2f)) c.mask |= 1 << j; prune (c, t); std::vector<int> o; for (int j = 0; j < kCls; ++j) if (c.mask >> j & 1) { const int d = drumOf (j, i); if (d >= 0) o.push_back (d); } return o; };
        std::vector<float> lv (drums.size(), 1e-9f); struct Raw { int at, d; float a; }; std::vector<Raw> raw; for (size_t i = 0; i < C.size(); ++i) for (int h : C[i].h) for (int d : madeOf (i, hits[(size_t) h])) { const float a = level (hits[(size_t) h], drums[(size_t) d].cls); raw.push_back ({ hits[(size_t) h].at, d, a }); lv[(size_t) d] = std::max (lv[(size_t) d], a); } for (auto& r : raw) events.push_back ({ r.at, r.d, std::max (.12f, std::min (1.f, std::pow (r.a / lv[(size_t) r.d], .77f))) }); std::sort (events.begin(), events.end(), [] (const Event& a, const Event& b) { return a.at < b.at; });
    }
    static void rangeOf (int c, int& a, int& b) { a = lowDrum (c) ? 0 : highDrum (c) ? 17 : c == SNARE ? 6 : 8; b = lowDrum (c) ? 9 : kLB; } // the bands where a kind is loudest
    static float level (const Hit& h, int c) { int a, b; rangeOf (c, a, b); float e = 0; for (int k = a; k < b; ++k) e += std::max (h.s[kLB + k], h.s[2 * kLB + k]); return std::sqrt (e); }
    static float part (const Hit& p, const Hit& q, int c) { int a, b; rangeOf (c, a, b); float ep = 1e-12f, eq = 1e-12f, d = 0; for (int k = a; k < b; ++k) { ep += p.s[kLB + k]; eq += q.s[kLB + k]; } for (int k = a; k < b; ++k) d += std::abs (10 * std::log10 ((p.s[kLB + k] / ep + 1e-4f) / (q.s[kLB + k] / eq + 1e-4f))); return d / (b - a); }

    void tempo() {
        if (hits.size() < 3) return; const double dur = x.size() / 48000., fps = 48000. / kHop; std::vector<float> o (flux.begin(), flux.end()); float m = 0; for (float v : o) m += v; m /= o.size(); for (float& v : o) v = std::max (0.f, v - m); // smooth a little so small timing differences still line up
        { std::vector<float> s = o; for (int t = 1; t + 1 < frames; ++t) s[(size_t) t] = .5f * o[(size_t) t] + .25f * (o[(size_t) t - 1] + o[(size_t) t + 1]); o = s; } const int most = std::min (frames, 24000); const auto ac = [&] (double lag) { const int a = (int) lag; const float f = (float) (lag - a); if (a < 1 || a + 1 >= most) return 0.; double s = 0; for (int t = a + 1; t < most; ++t) s += o[(size_t) t] * (o[(size_t) (t - a)] * (1 - f) + o[(size_t) (t - a - 1)] * f); return s / (most - a); }; const double z = ac (1) + 1e-9;
        const auto score = [&] (double b) { const double L = fps * 60 / b; double s = ac (L) + .5 * ac (L / 2) + .35 * ac (L / 4) + .6 * ac (L * 2) + .5 * ac (L * 4); const double q = std::log2 (b / 118) / .85; return s / z * std::exp (-.5 * q * q); };
        double bb = 0, bs = -1; for (double b = 62; b < 195; b *= 1.004) { const double s = score (b); if (s > bs) { bs = s; bb = b; } } for (double b = bb * .99; b < bb * 1.01; b *= 1.0005) { const double s = score (b); if (s > bs) { bs = s; bb = b; } }
        // a file cut to a whole number of beats says its tempo itself
        const double first = hits[0].at / 48000.; double lb = 0, ls = -1; int lk = 0; if (first < .06 && dur < 40) for (int k = 2; k <= 64; k = k < 4 ? k + 1 : k + 4) { const double b = 60. * k / dur; if (b < 65 || b > 190) continue; const double s = score (b) * (k % 16 == 0 ? 1.25 : k % 8 == 0 ? 1.18 : k % 4 == 0 ? 1.1 : .8); if (s > ls) { ls = s; lb = b; lk = k; } } if (ls > bs * .72) { isLoop = true; bb = lb; beats = lk; start = 0; } bpm = bb; if (isLoop) return;
        // otherwise four bars, from the first strong hit
        start = first; beats = std::min (16., std::max (4., std::floor ((dur - first) * bpm / 60 / 4 + .25) * 4));
    }
   #ifdef TUNE
public: static inline float kSame = 5.5f, kAlike = 10.f, kOwn = .6f;
   #else
    static constexpr float kSame = 5.5f, kAlike = 10.f, kOwn = .6f;
   #endif
};
} // namespace cip
