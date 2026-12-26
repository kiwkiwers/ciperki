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
    std::vector<float> rest ((size_t) (cip::kGlobFlat + cip::kParams)); if (std::fread (rest.data(), 4, rest.size(), p) == rest.size()) for (int i = 0; i < cip::kParams; ++i) e.param[i] = rest[(size_t) (cip::kGlobFlat + i)];
    std::fclose (p);
    std::vector<float> l (256), r (256); float* out[2] = { l.data(), r.data() }; const int blocks = 48000 * 20 / 256; double sum = 0, total = 0; std::vector<double> each;
    for (int b = 0; b < blocks; ++b)
    {
        const auto t = std::chrono::steady_clock::now();
        if (b % 94 == 0) for (int i = 0; i < 16; ++i) e.hit (i, .9f);
        std::fill (l.begin(), l.end(), 0.f); std::fill (r.begin(), r.end(), 0.f); e.process (out, 1, 256, {}); sum += l[0];
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(); total += s; each.push_back (s);
    }
    std::sort (each.begin(), each.end()); std::printf ("16 drums ringing together: %.1f%% of one core, 99%% of blocks under %.1f%% (%g)\n", 100 * total / 20, 100 * each[each.size() * 99 / 100] * 48000 / 256, sum); return 0;
}
