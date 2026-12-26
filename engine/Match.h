// Turns a recording of one hit into the 68 numbers of a ciperki sound.
//   1  ESPRIT in subbands finds the ringing partials (frequency, decay, strength)
//   2  what is left over becomes eight decaying noise bands, a click and a smack
//   3  a separable CMA-ES loop renders the guess, compares it with the recording on two time scales and corrects it
// From a longer recording (Listen.h) it compares with the middle of several hits of the same drum, so whatever else was
// ringing at the time cancels out, and takes away drums that only ever sounded together with it.
#pragma once
#include "Engine.h"
#include "Listen.h"
#include <Eigen/Dense>
#include <complex>
#include <memory>
#include <vector>

namespace cip {
using cd = std::complex<double>;

struct Fft { // power-of-two complex FFT
    int n; std::vector<cd> w; explicit Fft (int size) : n (size), w ((size_t) size / 2) { for (int i = 0; i < n / 2; ++i) w[(size_t) i] = std::polar (1., -2 * kPi * i / n); }
    void run (cd* a) const { for (int i = 1, j = 0; i < n; ++i) { int b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap (a[i], a[j]); } for (int l = 2; l <= n; l <<= 1) { const int st = n / l; for (int i = 0; i < n; i += l) for (int k = 0; k < l / 2; ++k) { const cd t = a[i + k + l / 2] * w[(size_t) (k * st)]; a[i + k + l / 2] = a[i + k] - t; a[i + k] += t; } } }
};
struct Spec { // log-frequency spectrogram
    int n, hop, bands; Fft f; std::vector<double> win; std::vector<int> lo; Spec (int size, int h, int b) : n (size), hop (h), bands (b), f (size), win ((size_t) size), lo ((size_t) b + 1) { for (int i = 0; i < n; ++i) win[(size_t) i] = .5 - .5 * std::cos (2 * kPi * (i + .5) / n); const double a = std::log (std::max (40., 48000. / n)), z = std::log (20000.); for (int i = 0; i <= b; ++i) { lo[(size_t) i] = std::max (i ? lo[(size_t) i - 1] + 1 : 1, (int) std::lround (std::exp (a + (z - a) * i / b) * n / 48000)); } }
    void run (const std::vector<double>& x, int frames, std::vector<float>& out) const { out.assign ((size_t) (frames * bands), 0); std::vector<cd> a ((size_t) n); const int off = n / 2 - hop / 2; for (int t = 0; t < frames; ++t) { for (int i = 0; i < n; ++i) { const int j = t * hop + i - off; a[(size_t) i] = j >= 0 && j < (int) x.size() ? x[(size_t) j] * win[(size_t) i] : 0.; } f.run (a.data()); for (int b = 0; b < bands; ++b) { double e = 0; for (int k = lo[(size_t) b]; k < std::min (n / 2, lo[(size_t) b + 1]); ++k) e += std::norm (a[(size_t) k]); out[(size_t) (t * bands + b)] = (float) e; } } }
};

class Matcher {
public:
    Sound best {}; float bestError = 0, firstError = 0; float ch[3] { .85f, .15f, 0 };

    bool begin (const float* in, int count, float rate) {
        std::vector<double> x = resample (in, count, rate); double pk = 0; for (double v : x) pk = std::max (pk, std::abs (v)); if (pk < 1e-4 || x.size() < 480) return false;
        size_t on = 0; while (std::abs (x[on]) < pk * .03) ++on; on = on > 24 ? on - 24 : 0; x.erase (x.begin(), x.begin() + (long) on); if (x.size() > 115200) x.resize (115200); for (double& v : x) v /= pk;
        size_t end = x.size(); while (end > 2400 && std::abs (x[end - 1]) < .0008) --end; x.resize (end); y = x; takes = { y }; cutShort = false; std::vector<Partial> ps = partials (x); build (x, ps); prepareLoss(); setup(); return true;
    }
    // one drum of a longer recording
    bool begin (const Listener& li, int drum) {
        const auto& d = li.drums[(size_t) drum]; cutShort = true; takes.clear(); for (int i : d.hits) { const auto& h = li.hits[(size_t) i]; if (! takes.empty() && Listener::distance (h, li.hits[(size_t) d.best]) > 6) continue; auto t = segment (li, h); if (! d.alone) separate (li, d, t); if (level (t) && (takes.empty() || t.size() > 1900)) takes.push_back (std::move (t)); if (takes.size() == 7) break; } if (takes.empty() || takes[0].size() < 960) return false;
        y = takes[0]; std::vector<Partial> ps = partials (y); build (y, ps); prepareLoss(); setup(); return true;
    }
    // another way the same drum was played, starting from the sound already found. k counts from 0; false when there is no k-th one
    bool beginTake (const Listener& li, int drum, int k, const Sound& from) {
        const auto& d = li.drums[(size_t) drum]; std::vector<int> pool, got { d.best }; for (size_t i = 1; i < d.hits.size() && pool.size() < 28; ++i) if (li.hits[(size_t) d.hits[i]].gap > 2600) pool.push_back (d.hits[i]); int w = -1; for (int q = 0; q <= k; ++q) { w = -1; float bd = 2.4f; for (int i : pool) { float m = 1e9f; for (int g : got) m = std::min (m, Listener::distance (li.hits[(size_t) i], li.hits[(size_t) g])); if (m > bd) { bd = m; w = i; } } if (w < 0) return false; got.push_back (w); }
        cutShort = true; auto t = segment (li, li.hits[(size_t) w]); if (! d.alone) separate (li, d, t); if (t.size() < 1900 || ! level (t)) return false; y = t; takes = { y }; base = from; flam = base.k[MB] > .3f; prepareLoss(); setup(); sigma = .16; gens = 12; return true;
    }
    const Sound& guess() const { return base; }   // before any comparing
    // one render-and-compare; returns progress 0..1
    float step() {
        if (gen >= gens) return 1; if (it == 0 && gen == 0 && ! seeded) { seeded = true; firstError = bestError = (float) error (make (mean)); best = make (mean); return .001f; }
        Vec z = Vec::Zero(); for (int i = 0; i < kD; ++i) z[i] = gauss(); Vec p = mean + sigma * diag.cwiseProduct (z); for (int i = 0; i < kD; ++i) p[i] = std::min (1.6, std::max (-1.6, p[i])); const Sound s = make (p); const double e = error (s); pop[(size_t) it] = { e, p }; if (e < bestError) { bestError = (float) e; best = s; }
        if (++it == kPop) { it = 0; ++gen; update(); } if (gen >= gens && ! dressed) { dressed = true; if (! cutShort) dress(); } return (float) (gen * kPop + it) / (gens * kPop);
    }

private:
    static constexpr int kD = 27, kPop = 14, kGens = 30; using Vec = Eigen::Matrix<double, kD, 1>;
    struct Partial { double f, tau, a; }; std::vector<double> y; std::vector<std::vector<double>> takes; bool cutShort = false; int gens = kGens; Sound base {}; bool flam = false;
    Vec mean = Vec::Zero(), diag = Vec::Ones(), pc = Vec::Zero(), ps_ = Vec::Zero(); double sigma = .25; int it = 0, gen = 0; bool seeded = false, dressed = false; struct Cand { double e; Vec p; }; std::array<Cand, kPop> pop; Rng rng;
    std::unique_ptr<Engine> eng; std::unique_ptr<Spec> big, fine; int fb = 0, ff = 0; std::vector<float> tb, tf;

    double gauss() { return std::sqrt (-2 * std::log (rng.uni() + 1e-12)) * std::cos (2 * kPi * rng.uni()); }
    static std::vector<double> resample (const float* in, int n, double rate) { const double r = rate / 48000; const int m = std::min (240000, (int) (n / r)); std::vector<double> o ((size_t) std::max (0, m)); if (std::abs (r - 1) < 1e-6) { for (int i = 0; i < m; ++i) o[(size_t) i] = in[i]; return o; } const double c = std::min (1., 1 / r) * .96; for (int i = 0; i < m; ++i) { const double t = i * r; const int k0 = (int) std::floor (t); double s = 0; for (int k = k0 - 23; k <= k0 + 24; ++k) { if (k < 0 || k >= n) continue; const double d = t - k, w = .5 + .5 * std::cos (kPi * d / 25), q = kPi * d * c; s += in[k] * w * c * (std::abs (q) < 1e-9 ? 1 : std::sin (q) / q); } o[(size_t) i] = s; } return o; }

    // ESPRIT on a frequency-shifted, decimated slice of the spectrum
    void subband (const std::vector<double>& x, double lo, double hi, int maxK, std::vector<Partial>& out) const {
        const double fc = (lo + hi) / 2, bw = hi - lo; const int D = std::max (1, (int) (48000 / (bw * 1.7))), T = std::max (8, D * 5), start = 144, N = std::min (180, (int) (((int) x.size() - start) / D) - 1); if (N < 24) return;
        std::vector<double> h ((size_t) T * 2 + 1); double hs = 0; for (int i = -T; i <= T; ++i) { const double q = kPi * i * bw * 1.05 / 48000, w = .42 + .5 * std::cos (kPi * i / T) + .08 * std::cos (2 * kPi * i / T); h[(size_t) (i + T)] = w * (i ? std::sin (q) / q : 1); hs += h[(size_t) (i + T)]; }
        Eigen::VectorXcd s (N); for (int n = 0; n < N; ++n) { cd a = 0; const int c = start + n * D; for (int i = -T; i <= T; ++i) { const int j = c + i; if (j < start || j >= (int) x.size()) continue; a += x[(size_t) j] * h[(size_t) (i + T)] * std::polar (1., -2 * kPi * fc * j / 48000); } s[n] = a * 2. / hs; }
        const int L = N / 2, M = N - L + 1; Eigen::MatrixXcd H (L, M); for (int i = 0; i < L; ++i) for (int j = 0; j < M; ++j) H (i, j) = s[i + j]; const Eigen::MatrixXcd R = H * H.adjoint(); Eigen::SelfAdjointEigenSolver<Eigen::MatrixXcd> es (R); if (es.info() != Eigen::Success) return; const auto& ev = es.eigenvalues();
        const double floor_ = std::max (ev[L / 3], ev[L - 1] * 1e-9); int K = 0; while (K < maxK && K < L / 3 && ev[L - 1 - K] > floor_ * 60 && ev[L - 1 - K] > ev[L - 1] * 2e-5) ++K; if (! K) return;
        const Eigen::MatrixXcd U = es.eigenvectors().rightCols (K); const Eigen::MatrixXcd A = U.topRows (L - 1), B = U.bottomRows (L - 1); const Eigen::MatrixXcd Phi = (A.adjoint() * A).ldlt().solve (A.adjoint() * B); Eigen::ComplexEigenSolver<Eigen::MatrixXcd> ce (Phi, false); if (ce.info() != Eigen::Success) return; const auto z = ce.eigenvalues();
        std::vector<cd> keep; for (int k = 0; k < K; ++k) { const double r = std::abs (z[k]); if (r > .2 && r < 1.0005) keep.push_back (z[k]); } if (keep.empty()) return; const int G = (int) keep.size(); Eigen::MatrixXcd V (N, G); for (int k = 0; k < G; ++k) { cd p = 1; for (int n = 0; n < N; ++n) { V (n, k) = p; p *= keep[(size_t) k]; } } const Eigen::VectorXcd am = (V.adjoint() * V + 1e-9 * Eigen::MatrixXcd::Identity (G, G)).ldlt().solve (V.adjoint() * s);
        const double fs = 48000. / D; for (int k = 0; k < G; ++k) { const double f = fc + std::arg (keep[(size_t) k]) * fs / (2 * kPi), tau = -1 / (std::log (std::min (.99999, std::abs (keep[(size_t) k]))) * fs); if (f < lo + bw * .08 || f > hi - bw * .08 || tau < .006 || f < 28) continue; const double a = std::abs (am[k]) * std::exp (start / 48000. / tau); if (a > .0015 && a < 4) out.push_back ({ f, std::min (tau, 6.), a }); }
    }
    std::vector<Partial> partials (const std::vector<double>& x) const {
        std::vector<Partial> p; static const double e[][2] = { { 25, 190 }, { 150, 460 }, { 400, 950 }, { 850, 1800 }, { 1650, 3300 }, { 3000, 6000 }, { 5500, 10500 }, { 9800, 16500 } }; for (auto& b : e) subband (x, b[0], b[1], 10, p);
        std::sort (p.begin(), p.end(), [] (const Partial& a, const Partial& b) { return a.a * a.a * a.tau > b.a * b.a * b.tau; }); std::vector<Partial> o; for (auto& q : p) { bool dup = false; for (auto& r : o) if (std::abs (std::log2 (q.f / r.f)) < .015) dup = true; if (! dup) o.push_back (q); } if (o.size() > 40) o.resize (40); return o;
    }
    static double bandE (const std::vector<double>& x, int from, int to, double lo, double hi, const Fft& f) { std::vector<cd> a ((size_t) f.n); const int n = std::min (f.n, to - from); for (int i = 0; i < n; ++i) if (from + i < (int) x.size()) a[(size_t) i] = x[(size_t) (from + i)] * (.5 - .5 * std::cos (2 * kPi * (i + .5) / n)); f.run (a.data()); double e = 0; for (int k = std::max (1, (int) (lo * f.n / 48000)); k < std::min (f.n / 2, (int) (hi * f.n / 48000) + 1); ++k) e += std::norm (a[(size_t) k]); return e / (.375 * n * f.n / 2.); }

    void build (const std::vector<double>& x, std::vector<Partial>& ps) {
        // remove what the partials explain, keep the rest for noise
        std::vector<double> r = x; { const int G = std::min<int> (24, (int) ps.size()), N = std::min<int> ((int) x.size(), 24000); if (G > 0) { Eigen::MatrixXd V (N / 3, G * 2); Eigen::VectorXd t (N / 3); for (int i = 0; i < N / 3; ++i) { const double s = i * 3 / 48000.; t[i] = x[(size_t) i * 3]; for (int k = 0; k < G; ++k) { const double en = std::exp (-s / ps[(size_t) k].tau), w = 2 * kPi * ps[(size_t) k].f * s; V (i, k * 2) = en * std::cos (w); V (i, k * 2 + 1) = en * std::sin (w); } } const Eigen::VectorXd c = (V.transpose() * V + 1e-3 * Eigen::MatrixXd::Identity (G * 2, G * 2)).ldlt().solve (V.transpose() * t); for (int i = 0; i < (int) x.size(); ++i) { const double s = i / 48000.; double q = 0; for (int k = 0; k < G; ++k) { const double en = std::exp (-s / ps[(size_t) k].tau), w = 2 * kPi * ps[(size_t) k].f * s; q += en * (c[k * 2] * std::cos (w) + c[k * 2 + 1] * std::sin (w)); } r[(size_t) i] -= q; } for (int k = 0; k < G; ++k) ps[(size_t) k].a = std::max (.05 * ps[(size_t) k].a, std::hypot (c[k * 2], c[k * 2 + 1])); } }
        Sound s {}; auto& K = s.k; std::vector<Partial> body; Partial low { 0, 0, 0 }; double tot = 1e-9; for (auto& p : ps) tot += p.a * p.a * p.tau;
        for (auto& p : ps) if (p.f < 135 && p.tau > .035 && p.a * p.a * p.tau > low.a * low.a * low.tau) low = p; const bool isLow = low.f > 0 && low.a * low.a * low.tau > .04 * tot;
        for (auto& p : ps) { if (isLow && std::abs (std::log2 (p.f / low.f)) < .35 && p.f < 170) continue; body.push_back (p); } if (body.empty()) body.push_back ({ isLow ? low.f * 2 : 200, .05, .02 });
        std::sort (body.begin(), body.end(), [] (const Partial& a, const Partial& b) { return a.a * std::sqrt (a.tau) > b.a * std::sqrt (b.tau); }); if (body.size() > kModes) body.resize (kModes); double mx = 0, tm = 0, td = 0; for (auto& p : body) mx = std::max (mx, p.a); for (auto& p : body) { tm += p.tau * p.a * p.a; td += p.a * p.a; } tm = std::max (.012, tm / td);
        std::sort (body.begin(), body.end(), [] (const Partial& a, const Partial& b) { return a.f < b.f; }); double f0 = body[0].f; for (auto& p : body) if (p.a > .2 * mx) { f0 = p.f; break; } f0 = std::min (f0, 2030.);
        const double E40 = [&] { double e = 0; const int n = std::min<int> (1920, (int) x.size()); for (int i = 0; i < n; ++i) e += x[(size_t) i] * x[(size_t) i]; return std::sqrt (e / n); }(); (void) E40;
        K[P] = clamp01 (iF0 ((float) f0)); K[TAIL] = clamp01 ((float) std::log2 (tm / .03) / 6); double as = 0; for (auto& p : body) as += p.a; const double g = 1 / std::max (.2, .9); // absolute scale is matched later, only balance matters
        K[BODY] = clamp01 ((float) std::pow (std::min (1., mx * g / .55), 1 / 1.4)); K[BOOM] = isLow ? clamp01 ((float) std::pow (std::min (1., low.a * g / .95), 1 / 1.2)) : 0; K[BP] = isLow ? clamp01 (iFB ((float) low.f)) : .6f; K[BL] = isLow ? clamp01 ((float) std::log2 (low.tau / .06) / 4.3f) : .1f; K[BD] = isLow ? .4f : 0;
        double inh = 0; for (int i = 0; i < kModes; ++i) { float* m = s.m + i * 3; if (i < (int) body.size()) { m[0] = (float) std::log2 (body[(size_t) i].f / f0); m[1] = (float) (body[(size_t) i].a / mx); m[2] = (float) std::min (2., std::max (.05, body[(size_t) i].tau / tm)); if (body[(size_t) i].f > 700) inh += m[1]; } else { m[0] = 2.5f + i * .1f; m[1] = 0; m[2] = .3f; } } K[MAT] = clamp01 ((float) (.08 + (f0 > 900 ? .35 : f0 > 450 ? .2 : 0) + std::min (.5, inh * .16) * (tm > .12 ? 1.2 : .6)));
        // noise: level and decay of the residual in eight bands
        static const double ed[kBands + 1] = { 170, 350, 700, 1400, 2800, 5400, 8800, 13000, 20000 }; const Fft f (1024); double lv[kBands], tu[kBands], sum = 0, ta = 0; for (int b = 0; b < kBands; ++b) { std::vector<double> e; const int hop = 384; for (int t = 0; t * hop < (int) r.size() && t < 90; ++t) e.push_back (10 * std::log10 (bandE (r, 96 + t * hop, 96 + t * hop + 1024, ed[b], ed[b + 1], f) + 1e-12)); size_t pk = 0; for (size_t i = 0; i < std::min<size_t> (8, e.size()); ++i) if (e[i] > e[pk]) pk = i; double sx = 0, sy = 0, sxx = 0, sxy = 0; int n = 0; for (size_t i = pk; i < e.size(); ++i) { if (e[i] < e[pk] - 26) break; const double q = (double) i - (double) pk; sx += q; sy += e[i]; sxx += q * q; sxy += q * e[i]; ++n; } double sl = n > 2 ? (n * sxy - sx * sy) / (n * sxx - sx * sx) : -20; sl = std::min (-.15, sl); tu[b] = std::min (2.5, std::max (.006, 8.6859 / -sl * hop / 48000)); lv[b] = std::sqrt (std::pow (10, e.empty() ? -12 : e[pk] / 10) * 1.3) ; sum += lv[b] * lv[b]; ta += lv[b] * lv[b] * tu[b]; }
        ta = std::max (.012, ta / (sum + 1e-12)); const double nl = std::sqrt (sum); double cen = 0; for (int b = 0; b < kBands; ++b) { s.b[b] = (float) (lv[b] / (nl + 1e-9)); s.b[b + kBands] = (float) std::min (2.5, std::max (.08, tu[b] / ta)); cen += lv[b] * lv[b] * b; } cen /= sum + 1e-12; K[AT] = clamp01 ((float) ((cen - 1.6) / 5.6)); K[AL] = clamp01 ((float) std::log2 (ta / .012) / 6.6f); const double a2 = K[AT] * K[AT]; K[AIR] = clamp01 ((float) std::pow (std::min (1., nl * g / (.62 * (.47 + 1.1 * a2 * a2))), 1 / 1.3));
        const double c0 = std::sqrt (bandE (x, 0, 144, 3000, 20000, f)), c1 = std::sqrt (bandE (x, 480, 1056, 3000, 20000, f)), sm = std::sqrt (std::max (0., bandE (r, 0, 960, 900, 3500, f) - bandE (r, 1920, 2880, 900, 3500, f))); K[CLICK] = clamp01 ((float) (.1 + std::min (.8, std::max (0., c0 - c1) * 2.6))); K[CT] = .6f; K[SMACK] = clamp01 ((float) (.08 + std::min (.8, sm * 3)));
        // several strikes in the first 45 ms? (high-passed, so a low tone's own waves don't count)
        { std::vector<double> e; for (int t = 0; t < 45; ++t) { double q = 0; for (int i = t * 48; i < t * 48 + 48 && i + 4 < (int) x.size(); ++i) q += std::abs (x[(size_t) i] - 2 * x[(size_t) i + 2] + x[(size_t) i + 4]); e.push_back (q); } int pk = 0; double hi = *std::max_element (e.begin(), e.end()); for (int t = 1; t < 44; ++t) if (e[(size_t) t] > e[(size_t) t - 1] * 1.25 && e[(size_t) t] >= e[(size_t) t + 1] && e[(size_t) t] > hi * .35) { double dip = 1e9; for (int u = std::max (0, t - 6); u < t; ++u) dip = std::min (dip, e[(size_t) u]); if (dip < e[(size_t) t] * .5) ++pk; } flam = pk >= 2 && K[AIR] > .45f && K[BOOM] < .3f && mx < .6; K[MB] = flam ? .85f : 0; } K[W] = 0; base = s;
    }
    void prepareLoss() { eng = std::make_unique<Engine>(); eng->prepare (48000); eng->dry = eng->still = true; big = std::make_unique<Spec> (1024, 384, 34); fine = std::make_unique<Spec> (256, 64, 14); size_t len = 0; for (auto& t : takes) len = std::max (len, t.size()); const int n = (int) std::min<size_t> (48000, cutShort ? std::max<size_t> (len, 1536) : std::max<size_t> (len, 9600)); fb = n / 384; ff = std::min (60, n / 64); target (*big, fb, tb); target (*fine, ff, tf); }
    void target (const Spec& sp, int fr, std::vector<float>& out) const { // the middle of all takes, wherever each of them still lasts
        std::vector<std::vector<float>> S (takes.size()); for (size_t i = 0; i < takes.size(); ++i) { sp.run (takes[i], fr, S[i]); double e = 1e-12; const int m = std::max (1, std::min (fr, (int) std::min<size_t> (takes[i].size(), 2400) / sp.hop)); for (int k = 0; k < m * sp.bands; ++k) e += S[i][(size_t) k]; for (auto& v : S[i]) v = (float) (v / e); } out = S[0]; if (takes.size() < 2) return; std::vector<float> v;
        for (int t = 0; t < fr; ++t) for (int b = 0; b < sp.bands; ++b) { v.clear(); for (size_t i = 0; i < takes.size(); ++i) if ((t + 1) * sp.hop + 96 < (int) takes[i].size()) v.push_back (S[i][(size_t) (t * sp.bands + b)]); if (v.empty()) { out[(size_t) (t * sp.bands + b)] = t ? out[(size_t) ((t - 1) * sp.bands + b)] * .7f : S[0][(size_t) b]; continue; } std::sort (v.begin(), v.end()); out[(size_t) (t * sp.bands + b)] = v[(v.size() - 1) / 2]; }
    }
    static std::vector<double> segment (const Listener& li, const Listener::Hit& h) { const auto f = li.cut (h, 48000, 24); return { f.begin(), f.end() }; }
    static bool level (std::vector<double>& t) { double pk = 0; for (size_t i = 0; i < std::min<size_t> (t.size(), 4800); ++i) pk = std::max (pk, std::abs (t[i])); if (pk < 1e-4) return false; for (auto& v : t) v /= pk; return true; }
    // takes other drums out of a hit: with what they sound like alone if the recording has that, by range if not
    static void separate (const Listener& li, const Listener::Drum& d, std::vector<double>& t) {
        constexpr int n = 1024, hop = 256; const int N = (int) t.size(), fr = N / hop + 4; const Fft f (n); std::vector<double> win (n); for (int i = 0; i < n; ++i) win[(size_t) i] = .5 - .5 * std::cos (2 * kPi * (i + .5) / n); const auto frame = [&] (const std::vector<double>& x, int q, cd* a) { for (int i = 0; i < n; ++i) { const int j = (q - 3) * hop + i; a[i] = j >= 0 && j < (int) x.size() ? x[(size_t) j] * win[(size_t) i] : 0.; } f.run (a); };
        std::vector<double> G ((size_t) (fr * (n / 2 + 1)), 1.); std::vector<cd> a (n), b (n); for (int c = 0; c < Listener::kCls; ++c) { if (! (d.with >> c & 1)) continue; const Listener::Drum* o = nullptr; for (auto& q : li.drums) if (q.cls == c && q.alone) { o = &q; break; }
            if (o) { auto y = segment (li, li.hits[(size_t) o->best]); int lo = 1, hi = n / 2; if (c == Listener::HAT || c == Listener::CYMBAL || c == Listener::SHAKER) lo = 130; else if (c == Listener::KICK || c == Listener::TOM) hi = 9; std::vector<double> rt; for (int q = 3; q < std::min (fr, 14); ++q) { frame (t, q, a.data()); frame (y, q, b.data()); double ea = 1e-15, eb = 1e-15; for (int k = lo; k < hi; ++k) { ea += std::norm (a[(size_t) k]); eb += std::norm (b[(size_t) k]); } if (eb > 1e-6) rt.push_back (ea / eb); } if (rt.empty()) continue; std::sort (rt.begin(), rt.end()); const double g = rt[rt.size() / 3] * 1.25; for (int q = 0; q < fr; ++q) { frame (t, q, a.data()); frame (y, q, b.data()); for (int k = 0; k <= n / 2; ++k) G[(size_t) (q * (n / 2 + 1) + k)] *= std::sqrt (std::max (.0025, 1 - g * std::norm (b[(size_t) k]) / (std::norm (a[(size_t) k]) + 1e-15))); } }
            else { const bool lowMe = d.cls == Listener::KICK || d.cls == Listener::TOM, highO = c == Listener::HAT || c == Listener::CYMBAL || c == Listener::SHAKER, lowO = c == Listener::KICK || c == Listener::TOM; if (! (lowMe && highO) && ! lowO) continue; for (int q = 0; q < fr; ++q) for (int k = 0; k <= n / 2; ++k) { const double oct = std::log2 (std::max (1, k) * 46.9 / (lowO ? 350. : 2600.)), att = lowO ? std::min (0., oct * 18) : q < 5 ? 0. : std::min (0., -oct * 14); G[(size_t) (q * (n / 2 + 1) + k)] *= std::pow (10, std::max (-40., att) / 20); } } }
        std::vector<double> o ((size_t) N, 0.), w ((size_t) N, 1e-9); for (int q = 0; q < fr; ++q) { frame (t, q, a.data()); for (int k = 0; k <= n / 2; ++k) { const double g = G[(size_t) (q * (n / 2 + 1) + k)]; a[(size_t) k] *= g; if (k && k < n / 2) a[(size_t) (n - k)] *= g; } for (auto& v : a) v = std::conj (v); f.run (a.data()); for (int i = 0; i < n; ++i) { const int j = (q - 3) * hop + i; if (j >= 0 && j < N) { o[(size_t) j] += a[(size_t) i].real() / n * win[(size_t) i]; w[(size_t) j] += win[(size_t) i] * win[(size_t) i]; } } } for (int i = 0; i < N; ++i) t[(size_t) i] = o[(size_t) i] / w[(size_t) i];
    }

    void setup() { mean.setZero(); diag.setOnes(); static const double sc[13] = { .5, .3, .5, 1, .5, .4, 1, 1, .8, .5, .4, .3, .12 }; for (int i = 0; i < 13; ++i) diag[i] = sc[i]; for (int i = 13; i < 21; ++i) diag[i] = .8; for (int i = 21; i < 27; ++i) diag[i] = .6; if (base.k[BOOM] < .02f) diag[0] = diag[1] = diag[2] = diag[3] = .02; if (! flam) diag[11] = .02; sigma = .22; rng.seed (7); gens = kGens; it = gen = 0; seeded = dressed = false; pc.setZero(); ps_.setZero(); }
    Sound make (const Vec& v) const {
        Sound s = base; auto& k = s.k; static const int id[13] = { BOOM, BP, BL, BD, BODY, TAIL, CLICK, CT, SMACK, AIR, AL, MB, P }; static const double st[13] = { .4, .2, .3, .5, .4, .3, .5, .5, .5, .4, .3, .3, .03 }; for (int i = 0; i < 13; ++i) k[id[i]] = clamp01 (k[id[i]] + (float) (v[i] * st[i])); double e = 1e-9; for (int b = 0; b < kBands; ++b) { s.b[b] = (float) (s.b[b] * std::exp2 (v[13 + b] * 1.6)); e += s.b[b] * s.b[b]; } e = 1 / std::sqrt (e); for (int b = 0; b < kBands; ++b) s.b[b] = (float) (s.b[b] * e);
        for (int b = 0; b < kBands; ++b) { const double q = b / 7. * 3; const int j = std::min (2, (int) q); s.b[b + kBands] = std::min (2.5f, std::max (.05f, (float) (s.b[b + kBands] * std::exp2 (v[21 + j] + (v[22 + j] - v[21 + j]) * (q - j))))); } double mx = 1e-6; for (int i = 0; i < kModes; ++i) { float* m = s.m + i * 3; m[1] = (float) (m[1] * std::exp2 (v[25] * m[0] * .8)); m[2] = std::min (2.f, std::max (.03f, (float) (m[2] * std::exp2 (v[26] * m[0] * .6)))); mx = std::max (mx, (double) m[1]); } for (int i = 0; i < kModes; ++i) s.m[i * 3 + 1] = (float) (s.m[i * 3 + 1] / mx); return s;
    }
    // the comparing is done with the plain hiss. Now see whether a livelier texture is closer still; if none is, the hiss at least flutters
    void dress() {
        best.x[TC] = .45f; best.x[HB] = .12f; if (best.k[AIR] < .12f) return; static const int kinds[6] = { TX_WIRES, TX_DUST, TX_BREATH, TX_FOIL, TX_GLASS, TX_DIGITAL }; const auto judge = [this] (const Sound& q) { double e = 0; for (int i = 0; i < 2; ++i) e += error (q); return e / 2; };
        const Sound plain = best; double e0 = judge (plain) * .985; for (int k : kinds) for (float c : { .2f, .5f, .8f }) { Sound q = plain; q.x[TX] = (float) k; q.x[TC] = c; const double e = judge (q); if (e < e0) { e0 = e; best = q; } } bestError = std::min (bestError, (float) e0);
    }
    double error (const Sound& s) {
        auto& p = eng->pad[kAudition].back(); p = PadState(); p.gen = 3; for (auto& a : p.a) a = s; for (int i = 0; i < 3; ++i) p.ch[i] = ch[i]; p.plan(); eng->pad[kAudition].publish(); eng->prepare (48000, false); eng->audition (.85f); const int n = fb * 384 + 1024; std::vector<float> L ((size_t) n), R ((size_t) n); float* o[2] = { L.data(), R.data() }; eng->process (o, 1, n, {}); std::vector<double> x ((size_t) n); for (int i = 0; i < n; ++i) x[(size_t) i] = .5 * (L[(size_t) i] + R[(size_t) i]);
        std::vector<float> a, b; big->run (x, fb, a); fine->run (x, ff, b); return dist (a, tb, fb, big->bands) + .7 * dist (b, tf, ff, fine->bands);
    }
    // difference in dB, level-matched, where either sound is audible
    static double dist (const std::vector<float>& a, const std::vector<float>& b, int fr, int bn) {
        double ea = 1e-12, eb = 1e-12; for (float v : a) ea += v; for (float v : b) eb += v; const double g = eb / ea, fl = eb / (fr * 1.) * 3e-6 + 1e-14; double d = 0, w = 0; for (int t = 0; t < fr; ++t) for (int k = 0; k < bn; ++k) { const double p = a[(size_t) (t * bn + k)] * g + fl, q = b[(size_t) (t * bn + k)] + fl, m = std::max (p, q), wt = std::pow (m / eb * fr, .22) / (1 + t * 3. / fr); if (m < fl * 2) continue; d += wt * std::min (30., std::abs (4.3429448 * std::log (p / q))); w += wt; } return w > 0 ? d / w : 60;
    }
    void update() { // separable CMA-ES
        std::sort (pop.begin(), pop.end(), [] (const Cand& a, const Cand& b) { return a.e < b.e; }); constexpr int mu = kPop / 2; static double w[mu], me = 0; if (me == 0) { double s = 0, q = 0; for (int i = 0; i < mu; ++i) s += w[i] = std::log (mu + .5) - std::log (i + 1.); for (auto& v : w) { v /= s; q += v * v; } me = 1 / q; }
        const Vec old = mean; mean.setZero(); for (int i = 0; i < mu; ++i) mean += w[i] * pop[(size_t) i].p; const double n = kD, cs = (me + 2) / (n + me + 5), ds = 1 + cs, cc = 4 / (n + 4), c1 = 2 / ((n + 1.3) * (n + 1.3) + me) * (n + 2) / 3, cm = std::min (1 - c1, 2 * (me - 2 + 1 / me) / ((n + 2) * (n + 2) + me) * (n + 2) / 3), chi = std::sqrt (n) * (1 - 1 / (4 * n) + 1 / (21 * n * n));
        const Vec d = (mean - old) / sigma; ps_ = (1 - cs) * ps_ + std::sqrt (cs * (2 - cs) * me) * d.cwiseQuotient (diag); pc = (1 - cc) * pc + std::sqrt (cc * (2 - cc) * me) * d; Vec C = diag.cwiseProduct (diag) * (1 - c1 - cm) + c1 * pc.cwiseProduct (pc); for (int i = 0; i < mu; ++i) { const Vec q = (pop[(size_t) i].p - old) / sigma; C += cm * w[i] * q.cwiseProduct (q); } diag = C.cwiseSqrt().cwiseMax (1e-4); sigma = std::min (.6, sigma * std::exp (cs / ds * (ps_.norm() / chi - 1)));
    }
};
} // namespace cip
