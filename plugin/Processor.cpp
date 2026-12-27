#include "Processor.h"
#include "Editor.h"
#include <BinaryData.h>

using juce::String;

juce::AudioProcessor::BusesProperties CiperkiProcessor::makeBuses()
{
    auto b = BusesProperties().withInput ("Follow", juce::AudioChannelSet::stereo(), false).withOutput ("Main", juce::AudioChannelSet::stereo(), true); // the input is only listened to, by a modulator that follows another track
    static const char* drums[] = { "Kick", "Sub", "Snare", "Clap", "Hat", "Open", "Shaker", "Rim", "Lo tom", "Hi tom", "Conga", "Wood", "Bell", "Cymbal", "Zap", "Glass" }; // the layout every kit shares
    for (int i = 1; i < cip::kOuts; ++i) b = b.withOutput ("Out " + String (i) + " " + drums[i - 1], juce::AudioChannelSet::stereo(), false);
    return b;
}

CiperkiProcessor::CiperkiProcessor() : AudioProcessor (makeBuses())
{
    static const char* ids[] = { "x", "y", "click", "smack", "air", "body", "tail", "boom", "pitch", "level", "pan" };
    static const char* names[] = { "Left/right", "Up/down", "Click", "Smack", "Texture", "Body", "Tail", "Boom", "Pitch", "Level", "Pan" };
    const auto pct = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v * 100)) + "%"; });
    const auto offset = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { const int n = juce::roundToInt (v * 100); return (n > 0 ? "+" : "") + String (n); });

    for (int d = 0; d < cip::kPads; ++d)
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> ("d" + String (d + 1), "Drum " + String (d + 1), " ");
        for (int k = 0; k < cip::kPP; ++k)
        {
            const bool isOffset = k >= cip::T_CLICK && k <= cip::T_PITCH; const float def = isOffset ? 0.0f : k == cip::LVL ? 0.8f : 0.5f;
            auto p = std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "d" + String (d + 1) + "_" + ids[k], 1 }, "Drum " + String (d + 1) + " " + names[k], juce::NormalisableRange<float> (isOffset ? -1.0f : 0.0f, 1.0f), def, isOffset ? offset : pct);
            params[(size_t) (d * cip::kPP + k)] = p.get(); group->addChild (std::move (p));
        }
        addParameterGroup (std::move (group));
    }
    static const char* kitIds[] = { "sharedair", "finish", "dust", "duck" }; static const char* kitNames[] = { "Sympathy", "Finish", "Dust", "Duck" }; static const float kitDef[] = { 0.28f, 0.45f, 0, 0 };
    for (int k = 0; k < 4; ++k) { auto* p = new juce::AudioParameterFloat (juce::ParameterID { kitIds[k], 1 }, kitNames[k], juce::NormalisableRange<float> (0, 1), kitDef[k], pct); params[(size_t) (cip::G_ROOM + k)] = p; addParameter (p); }

    // added in 0.2, after everything else so that automation in older projects still finds its controls
    static const char* fxIds[] = { "filter", "resonance", "echo" }; static const char* fxNames[] = { "Filter", "Resonance", "Echo" };
    const auto filter = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { const auto hz = [] (double f) { return f >= 1000 ? String (f / 1000, 1) + " kHz" : String (juce::roundToInt (f)) + " Hz"; }; return std::abs (v) < 0.012f ? String ("Off") : v < 0 ? "Below " + hz (20500 * std::exp2 (v * 8.1)) : "Above " + hz (18 * std::exp2 (v * 8.7)); });
    for (int d = 0; d < cip::kPads; ++d)
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> ("e" + String (d + 1), "Drum " + String (d + 1) + " effects", " ");
        for (int k = 0; k < cip::kFx; ++k) { auto p = std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "d" + String (d + 1) + "_" + fxIds[k], 2 }, "Drum " + String (d + 1) + " " + fxNames[k], juce::NormalisableRange<float> (k == 0 ? -1.0f : 0.0f, 1.0f), 0.0f, k == 0 ? filter : pct); params[(size_t) (cip::FX0 + d * cip::kFx + k)] = p.get(); group->addChild (std::move (p)); }
        addParameterGroup (std::move (group));
    }

    // added in 0.3, again after everything else
    { auto* p = new juce::AudioParameterFloat (juce::ParameterID { "spring", 3 }, "Shared room to spring", juce::NormalisableRange<float> (0, 1), 0.0f, pct); params[(size_t) cip::G_SPRING] = p; addParameter (p); }
    static const char* fyIds[] = { "width", "attack", "sustain", "ring", "drive", "crush", "squash", "open", "space" }; static const char* fyNames[] = { "Width", "Attack", "Sustain", "Ring", "Drive", "Crush", "Squash", "Filter open", "Shared room" };
    for (int d = 0; d < cip::kPads; ++d)
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> ("f" + String (d + 1), "Drum " + String (d + 1) + " shaping", " ");
        for (int k = 0; k < cip::kFy; ++k) { const bool two = k == cip::Y_ATTACK || k == cip::Y_SUSTAIN; auto p = std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "d" + String (d + 1) + "_" + fyIds[k], 3 }, "Drum " + String (d + 1) + " " + fyNames[k], juce::NormalisableRange<float> (two ? -1.0f : 0.0f, 1.0f), k == cip::Y_WIDTH || k == cip::Y_SPACE ? 0.5f : 0.0f, two ? offset : pct); params[(size_t) (cip::FY0 + d * cip::kFy + k)] = p.get(); group->addChild (std::move (p)); }
        addParameterGroup (std::move (group));
    }

    // added in 0.5, after everything else: every drum has its own room and its own spring
    for (int d = 0; d < cip::kPads; ++d)
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> ("g" + String (d + 1), "Drum " + String (d + 1) + " space", " ");
        for (int k = 0; k < 2; ++k) { auto p = std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "d" + String (d + 1) + (k ? "_spring" : "_room"), 5 }, "Drum " + String (d + 1) + (k ? " Spring" : " Space"), juce::NormalisableRange<float> (0, 1), 0.0f, pct); params[(size_t) ((k ? cip::SP0 : cip::RM0) + d)] = p.get(); group->addChild (std::move (p)); }
        addParameterGroup (std::move (group));
    }

    // added in 0.6, after everything else: one bar per drum that makes it simpler or more complicated
    const auto simple = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { const int n = juce::roundToInt (std::abs (v) * 100); return n == 0 ? String ("As it is") : (v < 0 ? "Simplify " : "Complicate ") + String (n) + "%"; }).withValueFromStringFunction ([] (const String& t) { const float n = t.retainCharacters ("0123456789.").getFloatValue() / 100; return juce::jlimit (-1.0f, 1.0f, t.containsIgnoreCase ("simpl") || t.containsChar ('-') ? -n : n); });
    { auto group = std::make_unique<juce::AudioProcessorParameterGroup> ("simplify", "Simplify and complicate", " ");
      for (int d = 0; d < cip::kPads; ++d) { auto p = std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "d" + String (d + 1) + "_simplify", 6 }, "Drum " + String (d + 1) + " Simplify", juce::NormalisableRange<float> (-1, 1), 0.0f, simple); params[(size_t) (cip::SM0 + d)] = p.get(); group->addChild (std::move (p)); }
      addParameterGroup (std::move (group)); }

    // added in 0.7, after everything else: Skip for every drum, and the four bars of the panel that move whatever they are connected to
    { auto group = std::make_unique<juce::AudioProcessorParameterGroup> ("skip", "Skip", " ");
      for (int d = 0; d < cip::kPads; ++d) { auto p = std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "d" + String (d + 1) + "_skip", 7 }, "Drum " + String (d + 1) + " Skip", juce::NormalisableRange<float> (0, 1), 0.0f, pct); params[(size_t) (cip::SK0 + d)] = p.get(); group->addChild (std::move (p)); }
      addParameterGroup (std::move (group)); }
    for (int k = 0; k < cip::kOwn; ++k) { auto* p = new juce::AudioParameterFloat (juce::ParameterID { "own" + String (k + 1), 7 }, "Your bar " + String (k + 1), juce::NormalisableRange<float> (0, 1), 0.0f, pct); params[(size_t) (cip::MC0 + k)] = p; addParameter (p); }

    // start with a playable kit, even if the window is never opened: the user's own if they chose one
    std::vector<float> f; if (! Library::startKit (json, f)) { json = String::fromUTF8 (data::default_json, data::default_jsonSize); f.resize ((size_t) data::default_binSize / sizeof (float)); std::memcpy (f.data(), data::default_bin, f.size() * sizeof (float)); }
    apply (f, true, layoutOf (f)); startTimerHz (8);
}

// ───────── state ─────────
void CiperkiProcessor::setPad (int i, const std::vector<float>& f)
{
    if (i < 0 || i > cip::kPads || f.size() != (size_t) cip::kPadFlat) return;
    const juce::ScopedLock l (lock); if (i < cip::kPads) pads[(size_t) i] = f; auto& p = engine->pad[i]; p.back().read (f.data()); p.publish();
}
void CiperkiProcessor::setGlobals (const std::vector<float>& f) { if (f.size() != (size_t) cip::kGlobFlat) return; const juce::ScopedLock l (lock); globals = f; engine->glob.back().read (f.data()); engine->glob.publish(); }
void CiperkiProcessor::setPatterns (const std::vector<float>& f) { if (f.size() > (size_t) cip::kPatMax) return; const juce::ScopedLock l (lock); patterns = f; engine->pats.back().read (f.data(), (int) f.size()); engine->pats.publish(); }
void CiperkiProcessor::setParam (int i, float v) { if (i >= 0 && i < cip::kParams) { auto* p = params[(size_t) i]; const float n = p->convertTo0to1 (p->range.snapToLegalValue (v)); if (std::abs (p->get() - v) > 1.0e-6f) p->setValueNotifyingHost (n); } }
void CiperkiProcessor::setJson (const String& s) { { const juce::ScopedLock l (lock); if (json == s) return; json = s; } updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }

// Which version wrote these numbers? Since version 4 the patterns at the end start with a mark. Before that a groove stood there, which says how long the whole thing should be
static constexpr float kPatMark = -4.0f;
struct Layout { int pad, glob, par; }; static constexpr Layout kLayouts[7] = { { cip::kPadFlat1, cip::kGlobFlat1, cip::kParams1 }, { cip::kPadFlat2, cip::kGlobFlat2, cip::kParams2 }, { cip::kPadFlat3, cip::kGlobFlat2, cip::kParams4 }, { cip::kPadFlat4, cip::kGlobFlat2, cip::kParams4 }, { cip::kPadFlat5, cip::kGlobFlat2, cip::kParams5 }, { cip::kPadFlat6, cip::kGlobFlat2, cip::kParams6 }, { cip::kPadFlat, cip::kGlobFlat, cip::kParams } };
int CiperkiProcessor::layoutOf (const std::vector<float>& f)
{
    const auto end = [] (int v) { const auto& l = kLayouts[v - 1]; return (size_t) (cip::kPads * l.pad + l.glob + l.par); }; for (int v = 7; v > 3; --v) if (f.size() > end (v) && f[end (v)] == kPatMark) return v;
    for (int v = 3; v > 0; --v) if (const auto at = end (v); f.size() >= at + 2 && f.size() == at + 2 + 3 * (size_t) juce::jlimit (0, 4096, (int) f[at])) return v;
    return 5;
}
void CiperkiProcessor::apply (const std::vector<float>& f, bool withParams, int version)
{
    const auto& l = kLayouts[juce::jlimit (1, 7, version) - 1]; std::vector<std::vector<float>> drums;
    size_t at = 0; const auto take = [&] (size_t n) { std::vector<float> v; if (at + n <= f.size()) v.assign (f.begin() + (long) at, f.begin() + (long) (at + n)); at += n; return v; };
    for (int i = 0; i < cip::kPads; ++i) { auto p = cip::upgradePad (take ((size_t) l.pad)); setPad (i, p); drums.push_back (std::move (p)); }
    setGlobals (cip::upgradeGlob (take ((size_t) l.glob))); auto pv = take ((size_t) l.par); if (version < 7 && ! pv.empty()) pv = cip::upgradeParams (pv, drums); if (withParams && pv.size() == (size_t) cip::kParams) for (int i = 0; i < cip::kParams; ++i) { auto* p = params[(size_t) i]; p->setValueNotifyingHost (p->convertTo0to1 (p->range.snapToLegalValue (pv[(size_t) i]))); }
    std::vector<float> pat; if (version >= 4 && at < f.size() && f[at] == kPatMark) pat.assign (f.begin() + (long) at + 1, f.end()); setPatterns (pat); // the groove of an older project becomes a pattern when its window opens
}
std::vector<float> CiperkiProcessor::collect() const
{
    std::vector<float> f; for (auto& p : pads) f.insert (f.end(), p.begin(), p.end()); f.insert (f.end(), globals.begin(), globals.end()); for (auto* p : params) f.push_back (p->get()); f.push_back (kPatMark); f.insert (f.end(), patterns.begin(), patterns.end()); return f;
}
static constexpr int kMagic1 = 0x43495031, kMagic = 0x43495037; // "CIP1" to "CIP7", one per layout
void CiperkiProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    const juce::ScopedLock l (lock); juce::MemoryOutputStream o (dest, false); o.writeInt (kMagic); o.writeFloat (windowScale); o.writeInt (panelOpen ? 1 : 0); o.writeString (json); const auto f = collect(); o.writeInt ((int) f.size()); for (float v : f) o.writeFloat (v);
}
void CiperkiProcessor::setStateInformation (const void* d, int size)
{
    juce::MemoryInputStream in (d, (size_t) size, false); const int magic = in.readInt(); if (magic < kMagic1 || magic > kMagic) return; windowScale = juce::jlimit (0.5f, 2.5f, in.readFloat()); if (magic == kMagic) { const bool open = in.readInt() == 1; if (! windowOpen) panelOpen = open; /* a window that is open stays as it is */ } const auto s = in.readString(); const int n = in.readInt(); if (n < 0 || n > 60000 || in.getNumBytesRemaining() < (juce::int64) n * 4) return;
    std::vector<float> f ((size_t) n); for (auto& v : f) { v = in.readFloat(); if (! std::isfinite (v)) v = 0; } { const juce::ScopedLock l (lock); json = s; } apply (f, true, magic - kMagic1 + 1); ++stateVersion;
}

// ───────── audio ─────────
void CiperkiProcessor::prepareToPlay (double rate, int block) { side.assign ((size_t) juce::jmax (block, 4096), 0.0f); engine->prepare (rate); }
bool CiperkiProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    for (int i = 1; i < l.outputBuses.size(); ++i) if (! l.outputBuses[i].isDisabled() && l.outputBuses[i] != juce::AudioChannelSet::stereo()) return false;
    return l.inputBuses.isEmpty() || (l.inputBuses.size() == 1 && (l.inputBuses[0].isDisabled() || l.inputBuses[0] == juce::AudioChannelSet::stereo() || l.inputBuses[0] == juce::AudioChannelSet::mono()));
}
void CiperkiProcessor::push (const UiEvent& e) { const auto w = fifo.write (1); if (w.blockSize1 > 0) events[(size_t) w.startIndex1] = e; else if (w.blockSize2 > 0) events[(size_t) w.startIndex2] = e; }

void CiperkiProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const juce::ScopedNoDenormals noDenormals; const int n = buffer.getNumSamples();
    // another track, for a modulator that follows it. It has to be read first, because the outputs share its memory
    const float* follow = nullptr; if (const auto* in = getBusCount (true) > 0 ? getBus (true, 0) : nullptr; in != nullptr && in->isEnabled() && n <= (int) side.size())
    {
        const int c = getChannelIndexInProcessBlockBuffer (true, 0, 0), k = std::min (2, in->getNumberOfChannels()); if (k > 0 && c >= 0 && c + k <= buffer.getNumChannels()) { const float *a = buffer.getReadPointer (c), *b = buffer.getReadPointer (c + k - 1); for (int i = 0; i < n; ++i) side[(size_t) i] = 0.5f * (a[i] + b[i]); follow = side.data(); }
    }
    buffer.clear(); if (n == 0 || buffer.getNumChannels() < 2) return;
    for (int i = 0; i < cip::kParams; ++i) engine->param[i].store (params[(size_t) i]->get(), std::memory_order_relaxed);

    cip::Transport t; if (auto* ph = getPlayHead()) if (const auto pos = ph->getPosition()) { t.playing = pos->getIsPlaying() && pos->getPpqPosition().hasValue(); t.ppq = pos->getPpqPosition().orFallback (0.0); t.bpm = pos->getBpm().orFallback (0.0); }
    hostPlaying = t.playing; hostBpm = t.bpm;

    { const auto r = fifo.read (fifo.getNumReady()); const auto run = [&] (int start, int size) { for (int i = start; i < start + size; ++i) { const auto& e = events[(size_t) i]; switch (e.kind) { case UiEvent::hit: engine->hit (e.i, e.vel, e.note != 0); break; case UiEvent::off: engine->release (e.i); break; case UiEvent::key: engine->keyOn (juce::jlimit (0, 15, e.i), e.semis, e.vel, e.note); break; case UiEvent::keyOff: engine->noteOff (e.note); break; case UiEvent::hear: engine->audition (e.vel); break; } } }; run (r.startIndex1, r.blockSize1); run (r.startIndex2, r.blockSize2); }

    std::array<float*, cip::kOuts * 2> out {}; const auto render = [&] (int from, int to)
    {
        if (to <= from) return; int buses = 0; for (int b = 0; b < std::min ((int) cip::kOuts, getBusCount (false)); ++b) { const auto* bus = getBus (false, b); const bool on = bus->isEnabled() && bus->getNumberOfChannels() == 2; const int c = on ? getChannelIndexInProcessBlockBuffer (false, b, 0) : -1; const bool ok = on && c + 1 < buffer.getNumChannels(); out[(size_t) b * 2] = ok ? buffer.getWritePointer (c, from) : nullptr; out[(size_t) b * 2 + 1] = ok ? buffer.getWritePointer (c + 1, from) : nullptr; buses = b + 1; }
        auto tr = t; tr.ppq += from / getSampleRate() * tr.bpm / 60.0; engine->process (out.data(), buses, to - from, tr, follow != nullptr ? follow + from : nullptr);
    };
    int pos = 0; for (const auto m : midi)
    {
        const auto msg = m.getMessage(); const int at = juce::jlimit (0, n, m.samplePosition); if (! (msg.isNoteOnOrOff() || msg.isAllNotesOff() || msg.isAllSoundOff() || msg.isPitchWheel() || msg.isAftertouch() || msg.isChannelPressure() || msg.isControllerOfType (1))) continue; render (pos, at); pos = std::max (pos, at);
        if (msg.isNoteOn()) engine->noteOn (msg.getNoteNumber(), msg.getFloatVelocity()); else if (msg.isNoteOff()) engine->noteOff (msg.getNoteNumber()); else if (msg.isAllSoundOff()) engine->panic(); else if (msg.isPitchWheel()) engine->bend ((float) (msg.getPitchWheelValue() - 8192) / 8192.0f); else if (msg.isAftertouch()) engine->pressure (msg.getNoteNumber(), (float) msg.getAfterTouchValue() / 127.0f); else if (msg.isChannelPressure()) engine->channelPressure ((float) msg.getChannelPressureValue() / 127.0f); else if (msg.isAllNotesOff()) { for (int i = 0; i < 128; ++i) engine->noteOff (i); } else if (msg.isController()) engine->wheel ((float) msg.getControllerValue() / 127.0f);
    }
    render (pos, n);
}

std::vector<cip::HitInfo> CiperkiProcessor::takeHits() { std::vector<cip::HitInfo> v; cip::HitInfo h; while (engine->popHit (h)) { v.push_back (h); if (h.pad >= 0) { tape.push_back (h); if (tape.size() > 64) tape.pop_front(); } } return v; }

// one hit without the kit's room and echo, and how long it is
static int play (const std::vector<float>& sound, float velocity, double sr, juce::AudioBuffer<float>& b, float& peak)
{
    auto e = std::make_unique<cip::Engine>(); e->dry = true; e->prepare (sr); e->pad[cip::kPads].back().read (sound.data()); e->pad[cip::kPads].publish(); e->audition (juce::jlimit (0.05f, 1.0f, velocity));
    b.setSize (2, (int) (sr * 8)); b.clear(); int n = 0; const int step = 512; peak = 0; for (; n + step <= b.getNumSamples(); n += step) { float* o[2] = { b.getWritePointer (0, n), b.getWritePointer (1, n) }; e->process (o, 1, step, {}); const float m = b.getMagnitude (n, step); peak = std::max (peak, m); if (n > sr / 10 && m < peak * 2.0e-5f) break; }
    return peak < 1.0e-6f ? 0 : std::min (n, b.getNumSamples());
}
static bool write (const juce::File& file, juce::AudioBuffer<float>& b, int n, float gain, double sr)
{
    b.applyGain (gain); b.applyGainRamp (std::max (0, n - 480), std::min (n, 480), 1.0f, 0.0f); file.deleteFile(); juce::WavAudioFormat wav; auto stream = std::unique_ptr<juce::OutputStream> (file.createOutputStream()); if (stream == nullptr) return false;
    auto w = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24)); return w != nullptr && w->writeFromAudioSampleBuffer (b, 0, n);
}
juce::File CiperkiProcessor::render (const std::vector<float>& sound, float velocity, const String& name) const
{
    if (sound.size() != (size_t) cip::kPadFlat) return {}; const double sr = getSampleRate() > 8000 ? getSampleRate() : 48000.0; juce::AudioBuffer<float> b; float peak = 0; const int n = play (sound, velocity, sr, b, peak); if (n == 0) return {};
    const auto file = Library::folder ("Hits").getNonexistentChildFile (juce::File::createLegalFileName (name), ".wav", false); return write (file, b, n, 0.891f / peak, sr) ? file : juce::File();
}
void CiperkiProcessor::exportKit (const String& name, std::vector<KitDrum> kit)
{
    int n = 0; for (auto& d : kit) n += (int) d.sounds.size() * 2; if (n == 0 || writer.getNumJobs() > 0) return; const auto dir = Library::folder ("Samples").getNonexistentChildFile (juce::File::createLegalFileName (name), "", false); if (! dir.createDirectory()) return;
    exportName = dir.getFileName(); exported = 0; toExport = n; const double sr = getSampleRate() > 8000 ? getSampleRate() : 48000.0;
    // the 16 drums lie on top, ready to be dropped on a Drum Rack together. Softer hits and the other corners are one folder down
    writer.addJob ([this, dir, sr, kit = std::move (kit)]
    {
        const auto soft = dir.getChildFile ("Soft"), more = dir.getChildFile ("Variations"); soft.createDirectory(); more.createDirectory(); juce::AudioBuffer<float> b; int done = 0;
        for (auto& d : kit) for (auto& s : d.sounds)
        {
            float peak = 0, p2 = 0; if (s.sound.size() == (size_t) cip::kPadFlat) for (int k = 0; k < 2; ++k)
            {
                if (auto* t = juce::ThreadPoolJob::getCurrentThreadPoolJob(); t != nullptr && t->shouldExit()) return; const int len = play (s.sound, k == 0 ? 0.95f : 0.4f, sr, b, p2); if (k == 0) peak = p2; if (len == 0 || peak <= 0) continue;
                const auto n_ = juce::File::createLegalFileName (d.name + (s.name.isEmpty() ? String() : " " + s.name) + (k && s.name.isNotEmpty() ? " soft" : "")) + ".wav"; write ((s.name.isNotEmpty() ? more : k ? soft : dir).getChildFile (n_), b, len, 0.891f / peak, sr); // soft keeps its distance to hard
            }
            exported = done += 2;
        }
    });
}

juce::AudioProcessorEditor* CiperkiProcessor::createEditor() { return new CiperkiEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CiperkiProcessor(); }
