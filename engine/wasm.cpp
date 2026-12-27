// The engine as WebAssembly: used by the browser preview, by sample import and by the tests.
#include "Engine.h"
#include "Match.h"
#include "Hear.h"
#include <memory>
#define API extern "C" __attribute__ ((used, visibility ("default")))
static cip::Engine* E = nullptr; static cip::Engine* O = nullptr; static float in_[cip::kPatMax], outL[4096], outR[4096], info[160]; static std::vector<float> big;
API float* ck_in() { return in_; }
API float* ck_left() { return outL; }
API float* ck_right() { return outR; }
API float* ck_info() { return info; }
API void ck_init (float sr) { if (! E) E = new cip::Engine(); E->prepare (sr); }
API void ck_pad (int i) { E->pad[i].back().read (in_); E->pad[i].publish(); }
API void ck_glob() { E->glob.back().read (in_); E->glob.publish(); }
API void ck_params (int n) { for (int i = 0; i < n && i < cip::kParams; ++i) E->param[i] = in_[i]; }
API void ck_param (int i, float v) { if (i >= 0 && i < cip::kParams) E->param[i] = v; }
API void ck_pats (int n) { E->pats.back().read (in_, n); E->pats.publish(); }
API void ck_keys (int lo, int hi) { E->player.ui = (uint64_t) (uint32_t) lo | (uint64_t) (uint32_t) hi << 24; } // the keys held in the window, 24 at a time
API float ck_salt() { return (float) E->player.salt.load(); }
API int ck_shown (int half) { return (int) (E->player.shown.load() >> (half ? 24 : 0) & 0xffffff); }
API void ck_hit (int i, float vel, int held) { E->hit (i, vel, held != 0); }
API void ck_off (int i) { E->release (i); }
API void ck_bend (float x) { E->bend (x); }
API void ck_wheel (float x) { E->wheel (x); }
API void ck_press (int note, float x) { if (note < 0) E->channelPressure (x); else E->pressure (note, x); }
API void ck_snip (int n, float rate, int from, int count) { auto& q = E->snip.back(); for (int i = 0; i < count && from + i < cip::kSnip; ++i) q.d[from + i] = in_[i]; if (from + count >= n) { q.n = n < cip::kSnip ? n : cip::kSnip; q.rate = rate; E->snip.publish(); } }
API void ck_key (int i, float semis, float vel, int note) { E->keyOn (i, semis, vel, note); }
API void ck_keyoff (int note) { E->noteOff (note); }
API void ck_note (int note, float vel) { E->noteOn (note, vel); }
API void ck_audition (float vel) { E->audition (vel); }
API void ck_dry (int on) { E->dry = on != 0; }
static float side_[4096]; API float* ck_side() { return side_; } static bool useSide = false; API void ck_sidechain (int on) { useSide = on != 0; }
API void ck_process (int n, int playing, double ppq, double bpm) { for (int i = 0; i < n; ++i) outL[i] = outR[i] = 0; float* o[2] = { outL, outR }; E->process (o, 1, n, { playing != 0, ppq, bpm }, useSide ? side_ : nullptr); }
API double ck_beat() { return E->beatNow(); }
API double ck_time() { return E->timeNow(); }
API int ck_pop() { cip::HitInfo h; if (! E->popHit (h)) return 0; float* f = info; *f++ = (float) h.pad; *f++ = h.vel; *f++ = h.x; *f++ = h.y; *f++ = h.dur; *f++ = h.fromX; *f++ = h.fromY; *f++ = h.n; std::memcpy (f, &h.s, sizeof h.s); f[cip::kSnd] = h.semis; f[cip::kSnd + 1] = h.flt; f[cip::kSnd + 2] = h.res; std::memcpy (f + cip::kSnd + 3, h.fx, sizeof h.fx); std::memcpy (f + cip::kSnd + 3 + cip::kFy, h.cl, sizeof h.cl); f += cip::kSnd + 3 + cip::kFy + cip::kCloth; f[0] = h.skip; f[1] = h.moved; std::memcpy (f + 2, h.deep, sizeof h.deep); return 1; }
API void ck_meters() { for (int i = 0; i < cip::kPads; ++i) info[i] = E->meter[i]; info[16] = E->peakL; info[17] = E->peakR; info[18] = E->wheelNow; for (int i = 0; i < cip::kPads; ++i) info[19 + i] = E->pressNow[i]; for (int i = 0; i < cip::kPads; ++i) { info[35 + i] = E->springNow[i]; info[51 + i] = E->roomNow[i]; info[67 + i] = E->srcNow[i]; info[83 + i] = E->srcAt[i]; } }
// one hit of the sound in in_, without kit effects
API float* ck_render (float sr, int n, float vel) { if (! O) O = new cip::Engine(); O->dry = true; O->prepare (sr); O->pad[cip::kAudition].back().read (in_); O->pad[cip::kAudition].publish(); O->audition (vel); big.assign ((size_t) n, 0); std::vector<float> r ((size_t) n); float* o[2] = { big.data(), r.data() }; O->process (o, 1, n, {}); for (int i = 0; i < n; ++i) big[(size_t) i] = .5f * (big[(size_t) i] + r[(size_t) i]); return big.data(); }
// what one hit of the drum in in_ sounds like, see Hear.h
API float* ck_ear (float vel) { static cip::Hearing* h = nullptr; if (! h) h = new cip::Hearing(); h->hear (in_, vel, info); return info; }
// sample import: audio in, 80 numbers out (see Match.h)
static std::vector<float> smp; static std::unique_ptr<cip::Matcher> M;
API float* ck_sample (int n) { smp.assign ((size_t) n, 0); return smp.data(); }
API int ck_match_begin (float sr) { M.reset (new cip::Matcher()); return M->begin (smp.data(), (int) smp.size(), sr) ? 1 : 0; }
API float ck_match_step() { return M ? M->step() : 1; }
API float ck_match_error (int first) { return M ? (first ? M->firstError : M->bestError) : 0; }
API float* ck_match_result() { std::memcpy (info, &M->best, sizeof (cip::Sound)); return info; }
API float* ck_match_guess() { std::memcpy (info, &M->guess(), sizeof (cip::Sound)); return info; }
// listening to a loop or a recording (see Listen.h): fill ck_sample with mono at 48 kHz, then step until it returns 1
static std::unique_ptr<cip::Listener> Li;
API void ck_listen_begin() { Li.reset (new cip::Listener()); Li->begin (smp.data(), (int) smp.size()); }
API float ck_listen_step() { return Li->step(); }
API void ck_listen_info() { info[0] = (float) Li->drums.size(); info[1] = (float) Li->events.size(); info[2] = (float) Li->bpm; info[3] = (float) Li->beats; info[4] = (float) Li->start; info[5] = Li->isLoop; info[6] = (float) Li->hits.size(); }
API void ck_listen_drum (int i) { const auto& d = Li->drums[(size_t) i]; const auto& h = Li->hits[(size_t) d.best]; info[0] = (float) d.cls; info[1] = d.conf; info[2] = (float) d.hits.size(); info[3] = h.at / 48000.f; info[4] = h.gap / 48000.f; info[5] = d.alone; info[6] = (float) d.with; info[7] = d.pitch; info[8] = d.decay; info[9] = d.loud; }
API float* ck_listen_events() { big.clear(); for (auto& e : Li->events) { big.push_back (e.at / 48000.f); big.push_back ((float) e.drum); big.push_back (e.vel); } return big.data(); }
API float* ck_listen_cut (int i, int most) { big = Li->cut (Li->hits[(size_t) Li->drums[(size_t) i].best], most); info[0] = (float) big.size(); return big.data(); }
API void ck_hear() { int b = -1; for (size_t i = 0; i < Li->hits.size(); ++i) if (b < 0 || Li->hits[i].amp > Li->hits[(size_t) b].amp) b = (int) i; for (int j = 0; j < 9; ++j) info[j] = b < 0 ? 0 : Li->hits[(size_t) b].p[j]; info[9] = b < 0 ? 0 : Li->hits[(size_t) b].ex[3]; info[10] = (float) Li->hits.size(); }
API int ck_match_drum (int i) { M.reset (new cip::Matcher()); return M->begin (*Li, i) ? 1 : 0; }
static cip::Sound mainSound;
API int ck_match_take (int i, int k) { if (k == 0) mainSound = M->best; M.reset (new cip::Matcher()); return M->beginTake (*Li, i, k, mainSound) ? 1 : 0; }
