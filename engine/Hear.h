// ciperki: listens to a sound before you do. One hit is played quietly inside, and written down the way an ear takes it in:
// how loud, how bright, how long, and a small picture of its tone at seven moments. Roll chooses with this.
#pragma once
#include "Engine.h"
#include "Listen.h"

namespace cip {
class Hearing {
public:
    static constexpr int kN = 512, kLen = 10800, kMoments = 7, kTones = 15, kHeard = 8 + kMoments * kTones;
    Hearing() { eng.dry = true; eng.prepare (kRate); for (int i = 0; i < kN; ++i) win[i] = (float) (.5 - .5 * std::cos (2 * kPi * i / kN)); }
    // pad: kPadFlat numbers. out: loudness dB, brightness (log2 Hz), length (log2 s), low end dB, attack dB, noisiness 0 to 1, harshness dB, peak, then the picture in dB
    void hear (const float* pad, float vel, float* out) {
        auto& p = eng.pad[kAudition].back(); p.read (pad); eng.pad[kAudition].publish(); eng.prepare (kRate, false); eng.audition (vel);
        float L[270], R[270]; std::fill (x, x + kN / 2 + kLen + kN, 0.f); float* y = x + kN / 2; for (int n = 0; n < kLen; n += 270) { std::fill (L, L + 270, 0.f); std::fill (R, R + 270, 0.f); float* o[2] = { L, R }; eng.process (o, 1, 270, {}); for (int j = 0; j < 270; ++j) y[n + j] = .5f * (L[j] + R[j]); }
        HitInfo h; while (eng.popHit (h)) {}
        // loudness, and how long until it is 20 dB down
        constexpr int H = 120; float env[kLen / H]; float pk = 0; for (int i = 0; i < kLen / H; ++i) { double e = 0; for (int j = 0; j < H; ++j) { const float v = y[i * H + j]; e += v * v; pk = std::max (pk, std::abs (v)); } env[i] = (float) (e / H); } const int nE = kLen / H; float best = 1e-12f; int at = 0; for (int i = 0; i + 8 <= nE; ++i) { float e = 0; for (int j = 0; j < 8; ++j) e += env[i + j]; if (e > best) { best = e; at = i; } }
        float top = 1e-12f; for (float v : env) top = std::max (top, v); int end = at; for (int i = at; i < nE; ++i) if (env[i] > top * .01f) end = i; float sec = (float) ((end + 1) * H / kRate); if (end >= nE - 2) sec = std::max (sec, .45f * std::min (3.f, 20.f / std::max (4.f, 10 * std::log10 (top / (env[nE - 1] + 1e-12f))))); // still ringing at the end: guess from the slope
        // the picture
        static const int when[kMoments] = { 0, 150, 390, 720, 1680, 3600, 7200 }; float* f = out + 8; float mx = 1e-12f; double c = 0, t = 0, low = 0, hs = 0, late = 0, fl = 0, fw = 0; std::vector<cf> z ((size_t) kN);
        for (int m = 0; m < kMoments; ++m) { for (int i = 0; i < kN; ++i) z[(size_t) i] = x[when[m] + i] * win[i]; fft.run (z.data()); const double span = m + 1 < kMoments ? when[m + 1] - when[m] : 3600; double lg = 0, su = 0; int cnt = 0;
            float pw[kN / 2]; for (int k = 1; k < kN / 2; ++k) { const float q = pw[k] = std::norm (z[(size_t) k]); const double hz = k * kRate / kN, w = q * span; c += w * std::log2 (hz); t += w; if (hz < 150) low += w; if (m >= 3) { late += w; if (hz > 2000 && hz < 6500) hs += w; } if (hz > 300) { lg += std::log (q + 1e-12); su += q; ++cnt; } } { const double fla = std::exp (lg / cnt) / (su / cnt + 1e-12); fl += fla * su * span; fw += su * span; }
            for (int b = 0; b < kTones; ++b) { const int lo = (int) std::pow (1.45, b), hi = std::min (kN / 2, std::max (lo + 1, (int) std::pow (1.45, b + 1))); float e = 0; for (int k = std::max (1, lo); k < hi; ++k) e += pw[k]; f[m * kTones + b] = e; mx = std::max (mx, e); } }
        for (int i = 0; i < kMoments * kTones; ++i) f[i] = 10 * std::log10 (f[i] / mx + 1e-6f);
        double a = 1e-12, b = 1e-12; for (int i = 0; i < 192; ++i) a += y[i] * y[i]; for (int i = 480; i < 1440; ++i) b += y[i] * y[i];
        const auto dB = [] (double v) { return (float) (10 * std::log10 (v + 1e-12)); }; out[0] = dB (best / 8); out[1] = t > 1e-9 ? (float) (c / t) : 8; out[2] = std::log2 (sec); out[3] = dB (low / (t + 1e-12)); out[4] = dB (a / 192) - dB (b / 960); out[5] = (float) std::min (1., fl / (fw + 1e-12) * 1.8); out[6] = dB (hs / (t + 1e-12)); out[7] = pk; (void) late;
    }
private:
    static constexpr double kRate = 24000; Engine eng; FftF fft { kN }; float win[kN], x[kN / 2 + kLen + kN];
};
} // namespace cip
