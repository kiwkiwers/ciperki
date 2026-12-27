// speed.exe plugin/default.bin : how much of one core sixteen drums ringing together need
#include "../Engine.h"
#include <chrono>
#include <cstdio>
#include <vector>
int main (int argc, char** argv)
{
    std::vector<float> f ((size_t) cip::kPadFlat * 16); FILE* p = argc > 1 ? std::fopen (argv[1], "rb") : nullptr;
    if (p == nullptr || std::fread (f.data(), 4, f.size(), p) != f.size()) { std::puts ("give me plugin/default.bin"); return 1; }
    static cip::Engine e; e.prepare (48000);
    for (int i = 0; i < 16; ++i) { e.pad[i].back().read (f.data() + cip::kPadFlat * i); e.pad[i].publish(); }
    std::vector<float> rest ((size_t) (cip::kGlobFlat + cip::kParams)); if (std::fread (rest.data(), 4, rest.size(), p) == rest.size()) { e.glob.back().read (rest.data()); e.glob.publish(); } for (int i = 0; i < cip::kParams; ++i) e.param[i] = rest[(size_t) (cip::kGlobFlat + i)];
    std::vector<float> pats ((size_t) cip::kPatMax); const size_t np = std::fread (pats.data(), 4, pats.size(), p); if (np > 1) { e.pats.back().read (pats.data() + 1, (int) np - 1); e.pats.publish(); }
    std::fclose (p);
    std::vector<float> l (256), r (256); float* out[2] = { l.data(), r.data() }; const int blocks = 48000 * 20 / 256; double sum = 0, total = 0; std::vector<double> each;
    for (int b = 0; b < blocks; ++b)
    {
        const auto t = std::chrono::steady_clock::now();
        if (b % 94 == 0) for (int i = 0; i < 16; ++i) e.hit (i, .9f);
        std::fill (l.begin(), l.end(), 0.f); std::fill (r.begin(), r.end(), 0.f); e.process (out, 1, 256, {}); sum += l[0];
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(); total += s; each.push_back (s);
    }
    std::sort (each.begin(), each.end()); std::printf ("16 drums ringing together: %.1f%% of one core, 99%% of blocks under %.1f%% (%g)\n", 100 * total / 20, 100 * each[each.size() * 99 / 100] * 48000 / 256, sum);
    for (float amount : { -1.f, 1.f }) { for (int i = 0; i < 16; ++i) e.param[cip::SM0 + i] = amount; e.prepare (48000); total = 0; for (int b = 0; b < blocks; ++b) { const auto t = std::chrono::steady_clock::now(); if (b % 94 == 0) for (int i = 0; i < 16; ++i) e.hit (i, .9f); std::fill (l.begin(), l.end(), 0.f); std::fill (r.begin(), r.end(), 0.f); e.process (out, 1, 256, {}); total += std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(); }
        std::printf ("the same, all %s: %.1f%% of one core\n", amount < 0 ? "as simple as they get" : "as complicated as they get", 100 * total / 20); } for (int i = 0; i < 16; ++i) e.param[cip::SM0 + i] = 0;
    for (int i = 0; i < 16; ++i) { e.param[cip::RM0 + i] = .5f; e.param[cip::SP0 + i] = .5f; } e.prepare (48000); total = 0; for (int b = 0; b < blocks; ++b) { const auto t = std::chrono::steady_clock::now(); if (b % 94 == 0) for (int i = 0; i < 16; ++i) e.hit (i, .9f); std::fill (l.begin(), l.end(), 0.f); std::fill (r.begin(), r.end(), 0.f); e.process (out, 1, 256, {}); total += std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(); }
    std::printf ("the same, each in a room and on a spring of its own: %.1f%% of one core\n", 100 * total / 20); for (int i = 0; i < 16; ++i) { e.param[cip::RM0 + i] = rest[(size_t) (cip::kGlobFlat + cip::RM0 + i)]; e.param[cip::SP0 + i] = 0; }
    e.prepare (48000); total = 0; int hits = 0; for (int b = 0; b < blocks; ++b) { if (b == 0) e.player.ui = 1ull | 1ull << 12 | 1ull << 24 | 1ull << 36; const auto t = std::chrono::steady_clock::now(); std::fill (l.begin(), l.end(), 0.f); std::fill (r.begin(), r.end(), 0.f); e.process (out, 1, 256, { true, b * 256 / 48000. * 170 / 60, 170 }); total += std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(); cip::HitInfo h; while (e.popHit (h)) ++hits; }
    std::printf ("all four patterns at 170 bpm: %.1f%% of one core, %d hits in 20 s\n", 100 * total / 20, hits); return 0;
}
