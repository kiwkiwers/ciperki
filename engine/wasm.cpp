// The engine as WebAssembly: used by the browser preview, by sample import and by the tests.
#include "Engine.h"
#include "Match.h"
#include <memory>
#define API extern "C" __attribute__ ((used, visibility ("default")))
static cip::Engine* E = nullptr; static cip::Engine* O = nullptr; static float in_[4096], outL[4096], outR[4096], info[96]; static std::vector<float> big;
API float* ck_in() { return in_; }
API float* ck_left() { return outL; }
API float* ck_right() { return outR; }
API float* ck_info() { return info; }
API void ck_init (float sr) { if (! E) E = new cip::Engine(); E->prepare (sr); }
API void ck_pad (int i) { E->pad[i].back().read (in_); E->pad[i].publish(); }
API void ck_glob() { E->glob.back().read (in_); E->glob.publish(); }
API void ck_params (int n) { for (int i = 0; i < n && i < cip::kParams; ++i) E->param[i] = in_[i]; }
API void ck_param (int i, float v) { if (i >= 0 && i < cip::kParams) E->param[i] = v; }
API void ck_seq (int n, float len) { auto& q = E->seq.back(); q.n = n < cip::kMaxSeq ? n : cip::kMaxSeq; q.len = len; for (int i = 0; i < q.n; ++i) q.e[i] = { in_[i * 3], in_[i * 3 + 1], in_[i * 3 + 2] }; E->seq.publish(); }
API void ck_preview (int on) { E->preview = on != 0; }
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
API void ck_process (int n, int playing, double ppq, double bpm) { for (int i = 0; i < n; ++i) outL[i] = outR[i] = 0; float* o[2] = { outL, outR }; E->process (o, 1, n, { playing != 0, ppq, bpm }); }
API double ck_beat() { return E->beatNow(); }
API double ck_time() { return E->timeNow(); }
API int ck_pop() { cip::HitInfo h; if (! E->popHit (h)) return 0; float* f = info; *f++ = (float) h.pad; *f++ = h.vel; *f++ = h.x; *f++ = h.y; *f++ = h.dur; *f++ = h.fromX; *f++ = h.fromY; *f++ = h.n; std::memcpy (f, &h.s, sizeof h.s); f[cip::kSnd] = h.semis; f[cip::kSnd + 1] = h.flt; f[cip::kSnd + 2] = h.res; return 1; }
API void ck_meters() { for (int i = 0; i < cip::kPads; ++i) info[i] = E->meter[i]; info[16] = E->peakL; info[17] = E->peakR; info[18] = E->wheelNow; for (int i = 0; i < cip::kPads; ++i) info[19 + i] = E->pressNow[i]; }
// one hit of the sound in in_, without kit effects
API float* ck_render (float sr, int n, float vel) { if (! O) O = new cip::Engine(); O->prepare (sr); O->dry = true; O->pad[cip::kAudition].back().read (in_); O->pad[cip::kAudition].publish(); O->audition (vel); big.assign ((size_t) n, 0); std::vector<float> r ((size_t) n); float* o[2] = { big.data(), r.data() }; O->process (o, 1, n, {}); for (int i = 0; i < n; ++i) big[(size_t) i] = .5f * (big[(size_t) i] + r[(size_t) i]); return big.data(); }
// sample import: audio in, 68 numbers out (see Match.h)
static std::vector<float> smp; static std::unique_ptr<cip::Matcher> M;
API float* ck_sample (int n) { smp.assign ((size_t) n, 0); return smp.data(); }
API int ck_match_begin (float sr) { M.reset (new cip::Matcher()); return M->begin (smp.data(), (int) smp.size(), sr) ? 1 : 0; }
API float ck_match_step() { return M ? M->step() : 1; }
API float ck_match_error (int first) { return M ? (first ? M->firstError : M->bestError) : 0; }
API float* ck_match_result() { std::memcpy (info, &M->best, sizeof (cip::Sound)); return info; }
