#include "Processor.h"
#include "Editor.h"
#include <BinaryData.h>

using juce::String;

juce::AudioProcessor::BusesProperties CiperkiProcessor::makeBuses()
{
    auto b = BusesProperties().withOutput ("Main", juce::AudioChannelSet::stereo(), true);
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
    static const char* kitIds[] = { "sharedair", "finish", "dust", "duck" }; static const char* kitNames[] = { "Space", "Finish", "Dust", "Duck" }; static const float kitDef[] = { 0.28f, 0.45f, 0, 0 };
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
    { auto* p = new juce::AudioParameterFloat (juce::ParameterID { "spring", 3 }, "Room to spring", juce::NormalisableRange<float> (0, 1), 0.0f, pct); params[(size_t) cip::G_SPRING] = p; addParameter (p); }
    static const char* fyIds[] = { "width", "attack", "sustain", "ring", "drive", "crush", "squash", "open", "space" }; static const char* fyNames[] = { "Width", "Attack", "Sustain", "Ring", "Drive", "Crush", "Squash", "Filter open", "Space" };
    for (int d = 0; d < cip::kPads; ++d)
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> ("f" + String (d + 1), "Drum " + String (d + 1) + " shaping", " ");
        for (int k = 0; k < cip::kFy; ++k) { const bool two = k == cip::Y_ATTACK || k == cip::Y_SUSTAIN; auto p = std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "d" + String (d + 1) + "_" + fyIds[k], 3 }, "Drum " + String (d + 1) + " " + fyNames[k], juce::NormalisableRange<float> (two ? -1.0f : 0.0f, 1.0f), k == cip::Y_WIDTH || k == cip::Y_SPACE ? 0.5f : 0.0f, two ? offset : pct); params[(size_t) (cip::FY0 + d * cip::kFy + k)] = p.get(); group->addChild (std::move (p)); }
        addParameterGroup (std::move (group));
    }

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
void CiperkiProcessor::setSequence (const std::vector<float>& f, float length)
{
    const juce::ScopedLock l (lock); auto& q = engine->seq.back(); q.n = std::min (cip::kMaxSeq, (int) f.size() / 3); q.len = std::max (1.0f, length);
    for (int i = 0; i < q.n; ++i) q.e[i] = { f[(size_t) i * 3], juce::jlimit (0.0f, 15.0f, f[(size_t) i * 3 + 1]), f[(size_t) i * 3 + 2] };
    engine->seq.publish(); sequence.assign ({ (float) (f.size() / 3), length }); sequence.insert (sequence.end(), f.begin(), f.end());
}
void CiperkiProcessor::setParam (int i, float v) { if (i >= 0 && i < cip::kParams) { auto* p = params[(size_t) i]; const float n = p->convertTo0to1 (p->range.snapToLegalValue (v)); if (std::abs (p->get() - v) > 1.0e-6f) p->setValueNotifyingHost (n); } }
void CiperkiProcessor::setJson (const String& s) { { const juce::ScopedLock l (lock); if (json == s) return; json = s; } updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }

// which version wrote these numbers? The groove at the end says how long the whole thing should be
int CiperkiProcessor::layoutOf (const std::vector<float>& f)
{
    const auto fits = [&f] (int pad, int glob, int par) { const size_t at = (size_t) (cip::kPads * pad + glob + par); return f.size() >= at + 2 && f.size() == at + 2 + 3 * (size_t) juce::jlimit (0, cip::kMaxSeq, (int) f[at]); };
    return fits (cip::kPadFlat, cip::kGlobFlat, cip::kParams) ? 3 : fits (cip::kPadFlat2, cip::kGlobFlat, cip::kParams2) ? 2 : fits (cip::kPadFlat1, cip::kGlobFlat1, cip::kParams1) ? 1 : 3;
}
void CiperkiProcessor::apply (const std::vector<float>& f, bool withParams, int version)
{
    const bool v1 = version == 1, old = version < 3; std::vector<std::vector<float>> drums;
    size_t at = 0; const auto take = [&] (size_t n) { std::vector<float> v; if (at + n <= f.size()) v.assign (f.begin() + (long) at, f.begin() + (long) (at + n)); at += n; return v; };
    for (int i = 0; i < cip::kPads; ++i) { auto p = cip::upgradePad (take ((size_t) (v1 ? cip::kPadFlat1 : old ? cip::kPadFlat2 : cip::kPadFlat))); setPad (i, p); drums.push_back (std::move (p)); }
    auto g = take ((size_t) (v1 ? cip::kGlobFlat1 : cip::kGlobFlat)); if (v1 && ! g.empty()) g.resize ((size_t) cip::kGlobFlat, 0.0f); setGlobals (g); auto pv = take ((size_t) (v1 ? cip::kParams1 : old ? cip::kParams2 : cip::kParams)); if (old && ! pv.empty()) pv = cip::upgradeParams (pv, drums); if (withParams && pv.size() == (size_t) cip::kParams) for (int i = 0; i < cip::kParams; ++i) { auto* p = params[(size_t) i]; p->setValueNotifyingHost (p->convertTo0to1 (p->range.snapToLegalValue (pv[(size_t) i]))); }
    if (at + 2 <= f.size()) { const auto head = take (2); setSequence (take ((size_t) juce::jlimit (0, cip::kMaxSeq, (int) head[0]) * 3), head[1]); }
}
std::vector<float> CiperkiProcessor::collect() const
{
    std::vector<float> f; for (auto& p : pads) f.insert (f.end(), p.begin(), p.end()); f.insert (f.end(), globals.begin(), globals.end()); for (auto* p : params) f.push_back (p->get()); f.insert (f.end(), sequence.begin(), sequence.end()); return f;
}
static constexpr int kMagic1 = 0x43495031, kMagic = 0x43495033; // "CIP1" to "CIP3", one per layout
void CiperkiProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    const juce::ScopedLock l (lock); juce::MemoryOutputStream o (dest, false); o.writeInt (kMagic); o.writeFloat (windowScale); o.writeString (json); const auto f = collect(); o.writeInt ((int) f.size()); for (float v : f) o.writeFloat (v);
}
void CiperkiProcessor::setStateInformation (const void* d, int size)
{
    juce::MemoryInputStream in (d, (size_t) size, false); const int magic = in.readInt(); if (magic < kMagic1 || magic > kMagic) return; windowScale = juce::jlimit (0.5f, 2.5f, in.readFloat()); const auto s = in.readString(); const int n = in.readInt(); if (n < 0 || n > 20000 || in.getNumBytesRemaining() < (juce::int64) n * 4) return;
    std::vector<float> f ((size_t) n); for (auto& v : f) { v = in.readFloat(); if (! std::isfinite (v)) v = 0; } { const juce::ScopedLock l (lock); json = s; } apply (f, true, magic - kMagic1 + 1); ++stateVersion;
}

// ───────── audio ─────────
void CiperkiProcessor::prepareToPlay (double rate, int) { engine->prepare (rate); }
bool CiperkiProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    for (int i = 1; i < l.outputBuses.size(); ++i) if (! l.outputBuses[i].isDisabled() && l.outputBuses[i] != juce::AudioChannelSet::stereo()) return false;
    return l.inputBuses.isEmpty();
}
void CiperkiProcessor::push (const UiEvent& e) { const auto w = fifo.write (1); if (w.blockSize1 > 0) events[(size_t) w.startIndex1] = e; else if (w.blockSize2 > 0) events[(size_t) w.startIndex2] = e; }

void CiperkiProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const juce::ScopedNoDenormals noDenormals; const int n = buffer.getNumSamples(); buffer.clear(); if (n == 0 || buffer.getNumChannels() < 2) return;
    for (int i = 0; i < cip::kParams; ++i) engine->param[i].store (params[(size_t) i]->get(), std::memory_order_relaxed);

    cip::Transport t; if (auto* ph = getPlayHead()) if (const auto pos = ph->getPosition()) { t.playing = pos->getIsPlaying() && pos->getPpqPosition().hasValue(); t.ppq = pos->getPpqPosition().orFallback (0.0); t.bpm = pos->getBpm().orFallback (0.0); }
    hostPlaying = t.playing; hostBpm = t.bpm;

    { const auto r = fifo.read (fifo.getNumReady()); const auto run = [&] (int start, int size) { for (int i = start; i < start + size; ++i) { const auto& e = events[(size_t) i]; switch (e.kind) { case UiEvent::hit: engine->hit (e.i, e.vel, e.note != 0); break; case UiEvent::off: engine->release (e.i); break; case UiEvent::key: engine->keyOn (juce::jlimit (0, 15, e.i), e.semis, e.vel, e.note); break; case UiEvent::keyOff: engine->noteOff (e.note); break; case UiEvent::hear: engine->audition (e.vel); break; } } }; run (r.startIndex1, r.blockSize1); run (r.startIndex2, r.blockSize2); }

    std::array<float*, cip::kOuts * 2> out {}; const auto render = [&] (int from, int to)
    {
        if (to <= from) return; int buses = 0; for (int b = 0; b < std::min ((int) cip::kOuts, getBusCount (false)); ++b) { const auto* bus = getBus (false, b); const bool on = bus->isEnabled() && bus->getNumberOfChannels() == 2; const int c = on ? getChannelIndexInProcessBlockBuffer (false, b, 0) : -1; const bool ok = on && c + 1 < buffer.getNumChannels(); out[(size_t) b * 2] = ok ? buffer.getWritePointer (c, from) : nullptr; out[(size_t) b * 2 + 1] = ok ? buffer.getWritePointer (c + 1, from) : nullptr; buses = b + 1; }
        auto tr = t; tr.ppq += from / getSampleRate() * tr.bpm / 60.0; engine->process (out.data(), buses, to - from, tr);
    };
    int pos = 0; for (const auto m : midi)
    {
        const auto msg = m.getMessage(); const int at = juce::jlimit (0, n, m.samplePosition); if (! (msg.isNoteOnOrOff() || msg.isAllNotesOff() || msg.isAllSoundOff() || msg.isPitchWheel() || msg.isAftertouch() || msg.isChannelPressure() || msg.isControllerOfType (1))) continue; render (pos, at); pos = std::max (pos, at);
        if (msg.isNoteOn()) engine->noteOn (msg.getNoteNumber(), msg.getFloatVelocity()); else if (msg.isNoteOff()) engine->noteOff (msg.getNoteNumber()); else if (msg.isAllSoundOff()) engine->panic(); else if (msg.isPitchWheel()) engine->bend ((float) (msg.getPitchWheelValue() - 8192) / 8192.0f); else if (msg.isAftertouch()) engine->pressure (msg.getNoteNumber(), (float) msg.getAfterTouchValue() / 127.0f); else if (msg.isChannelPressure()) engine->channelPressure ((float) msg.getChannelPressureValue() / 127.0f); else if (msg.isAllNotesOff()) { for (int i = 0; i < 128; ++i) engine->noteOff (i); } else if (msg.isController()) engine->wheel ((float) msg.getControllerValue() / 127.0f);
    }
    render (pos, n);
}

std::vector<cip::HitInfo> CiperkiProcessor::takeHits() { std::vector<cip::HitInfo> v; cip::HitInfo h; while (engine->popHit (h)) { v.push_back (h); if (h.pad >= 0) { tape.push_back (h); if (tape.size() > 64) tape.pop_front(); } } return v; }

juce::File CiperkiProcessor::render (const std::vector<float>& sound, float velocity, const String& name) const
{
    if (sound.size() != (size_t) cip::kPadFlat) return {}; const double sr = getSampleRate() > 8000 ? getSampleRate() : 48000.0; auto e = std::make_unique<cip::Engine>(); e->dry = true; e->prepare (sr); e->pad[cip::kPads].back().read (sound.data()); e->pad[cip::kPads].publish(); e->audition (juce::jlimit (0.05f, 1.0f, velocity));
    juce::AudioBuffer<float> b (2, (int) (sr * 8)); b.clear(); int n = 0; const int step = 512; float peak = 0; for (; n + step <= b.getNumSamples(); n += step) { float* o[2] = { b.getWritePointer (0, n), b.getWritePointer (1, n) }; e->process (o, 1, step, {}); const float m = b.getMagnitude (n, step); peak = std::max (peak, m); if (n > sr / 10 && m < peak * 2.0e-5f) break; }
    if (peak < 1.0e-6f) return {}; n = std::min (n, b.getNumSamples()); b.applyGain (0.891f / peak); b.applyGainRamp (std::max (0, n - 480), std::min (n, 480), 1.0f, 0.0f); const auto file = Library::folder ("Hits").getNonexistentChildFile (juce::File::createLegalFileName (name), ".wav", false);
    juce::WavAudioFormat wav; auto stream = std::unique_ptr<juce::OutputStream> (file.createOutputStream()); if (stream == nullptr) return {}; auto w = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24)); if (w == nullptr || ! w->writeFromAudioSampleBuffer (b, 0, n)) return {}; w.reset(); return file;
}

juce::AudioProcessorEditor* CiperkiProcessor::createEditor() { return new CiperkiEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CiperkiProcessor(); }
