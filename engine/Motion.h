// What moves things. A kit has up to sixteen modulators of any kind, and four bars of its own that the DAW can automate.
// Every drum has its own connections from them to its bars. A modulator can also move another one, or the bars of the whole kit.
#pragma once
#include "Core.h"
#include "Fx.h"

namespace cip {
enum ModKind { M_NONE, M_LFO, M_ENV, M_DRIFT, M_STEPS, M_FOLLOW, M_TOUCH, M_PRESS, M_WHEEL, M_PACE, M_DICE, M_RISE, M_MAP, M_BAR, kModKinds };
constexpr int kSlots = 16, kOwn = 4, kSlotFlat = 40, kLinks = 16, kRoutes = 24, kTw = 11;
// where a connection of a drum can go. These numbers are in saved projects: add new ones at the end. 0 to 6 are the parts and the pitch
enum Dest { DE_X = 7, DE_Y, DE_FX, DE_FY = 12, DE_ROOM = 21, DE_SPRING, DE_SIMP, DE_TW, DE_CLOTH = DE_TW + kTw, DE_LVL = DE_CLOTH + 3, DE_PAN, DE_SKIP, DE_DEEP, kDests = DE_DEEP + kDeep };
constexpr int kToKit = 100; // a link to the kit: Sympathy, Finish, Dust, Duck

// the numbers of one modulator. v[0] is its kind
//   LFO     1 shape, 2 how many beats (or how often a second), 3 with the song, over again with every hit, or once, 4 where it starts, 5 seed, 6 how many drawn points, 7 in seconds, 8 smooth, 9.. the points
//   ENV     1 length, 2 how many points, 3.. x and y of each        DRIFT  1 speed, 2 where in the stream it begins
//   STEPS   1 how many, 2.. their heights, 18 on every how-manieth hit   FOLLOW 1 a drum, 16 the whole kit, 17 another track, 2 fade
//   TOUCH   1 how hard or how long since the last hit, 2 curve, 3 longest   PRESS 1 curve   WHEEL 1 glide
//   PACE    1 slowest, 2 curve, 3 the other way round                DICE   1 levels, 2 length of what repeats, 3 how likely it repeats, 4 seed
//   RISE    1 beats, 2 curve, 3 again and again, up and down, or once     MAP 1 across, up, or from the middle   BAR 1 strong beats or place in the bar, 2 beats in a bar
struct Slot { float v[kSlotFlat] {}; int kind() const { return (int) v[0]; } };
struct Link { int s = 0, to = 0, what = 0; float a = 0; }; // what: 0 how fast, 1 how much

// numbers of the nine fixed modulators of versions 1 to 6
inline std::vector<float> upgradeGlob (std::vector<float> f) {
    constexpr size_t kOld = 8 + 9 * 24, kNow = 8 + kSlots * kSlotFlat + 1 + kLinks * 4; if (f.size() >= kNow || f.size() < 8 + 7 * 24) return f; f.resize (kOld, 0.f); std::vector<float> o (kNow, 0.f); std::copy (f.begin(), f.begin() + 8, o.begin());
    static const int kind[9] = { M_LFO, M_LFO, M_ENV, M_DRIFT, M_STEPS, M_FOLLOW, M_TOUCH, M_PRESS, M_WHEEL }; for (int i = 0; i < 9; ++i) { const float* a = f.data() + 8 + i * 24; float* b = o.data() + 8 + i * kSlotFlat; b[0] = (float) kind[i]; std::copy (a, a + 24, b + 1); if (kind[i] == M_LFO) std::fill (b + 3, b + kSlotFlat, 0.f); if (kind[i] == M_DRIFT) { b[2] = 27; std::fill (b + 3, b + kSlotFlat, 0.f); } if (kind[i] == M_STEPS) { std::fill (b + 18, b + kSlotFlat, 0.f); b[18] = 1; } }
    return o;
}
} // namespace cip
