#include "Editor.h"
#include <BinaryData.h>

using juce::var; using juce::String; using Web = juce::WebBrowserComponent;

Web::Options CiperkiEditor::options (CiperkiEditor& e)
{
    // one browser profile per process, so two DAWs never fight over it
    const auto profile = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ciperki-" + juce::File::getSpecialLocation (juce::File::hostApplicationPath).getFileNameWithoutExtension());
    auto o = Web::Options {};
   #if JUCE_WINDOWS
    o = o.withBackend (Web::Options::Backend::webview2);
   #endif
    return o.withWinWebView2Options (Web::Options::WinWebView2 {}.withUserDataFolder (profile).withStatusBarDisabled().withBuiltInErrorPageDisabled().withBackgroundColour (juce::Colour (0xff3b3d4b)))
        .withKeepPageLoadedWhenBrowserIsHidden().withNativeIntegrationEnabled()
        .withResourceProvider ([] (const String& path) { return resource (path); })
        .withEventListener ("ui", [&e] (var v) { e.fromUi (v); });
}

CiperkiEditor::CiperkiEditor (CiperkiProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setOpaque (true); version = proc.stateVersion; const auto o = options (*this);
    if (Web::areOptionsSupported (o)) { web = std::make_unique<Web> (o); addAndMakeVisible (*web); web->goToURL (Web::getResourceProviderRoot()); }
    setConstrainer (&shape); setResizable (true, true); fit (proc.windowScale); proc.windowOpen = true; startTimerHz (60);
}
void CiperkiEditor::fit (float z)
{
    // never taller or wider than the screen, with room left for the DAW's title bar
    const int w = wide(); if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) z = juce::jmax (0.6f, juce::jmin (z, (float) d->userBounds.getWidth() * 0.96f / (float) w, ((float) d->userBounds.getHeight() - 70.0f) / kH));
    shape.setFixedAspectRatio (0); shape.setSizeLimits (w * 6 / 10, kH * 6 / 10, w * 22 / 10, kH * 22 / 10); shape.setFixedAspectRatio ((double) w / kH); setSize (juce::roundToInt ((float) w * z), juce::roundToInt (kH * z));
}
CiperkiEditor::~CiperkiEditor() { stopTimer(); proc.engine->player.ui = 0; proc.windowOpen = false; for (int i = 0; i < cip::kParams; ++i) if (gesture[(size_t) i]) proc.touch (i, false); }
void CiperkiEditor::resized() { if (web) web->setBounds (getLocalBounds()); proc.windowScale = (float) getWidth() / (float) wide(); }
void CiperkiEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff3b3d4b)); if (web) return; g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (18.0f));
    g.drawFittedText ("ciperki plays, but its window needs the Microsoft Edge WebView2 Runtime.\nInstall it from Microsoft (search for \"WebView2 Runtime\"), then open this window again.", getLocalBounds().reduced (40), juce::Justification::centred, 4);
}

std::optional<Web::Resource> CiperkiEditor::resource (const String& path)
{
    struct F { const char* name; const char* d; int n; const char* type; };
    static const F files[] = { { "/", data::index_html, data::index_htmlSize, "text/html" }, { "/index.html", data::index_html, data::index_htmlSize, "text/html" }, { "/model.js", data::model_js, data::model_jsSize, "text/javascript" }, { "/host.js", data::host_js, data::host_jsSize, "text/javascript" }, { "/rhythms.js", data::rhythms_js, data::rhythms_jsSize, "text/javascript" }, { "/pattern.js", data::pattern_js, data::pattern_jsSize, "text/javascript" }, { "/engine.js", data::engine_js, data::engine_jsSize, "text/javascript" }, { "/host-grotesk-400.woff2", data::hostgrotesk400_woff2, data::hostgrotesk400_woff2Size, "font/woff2" }, { "/host-grotesk-500.woff2", data::hostgrotesk500_woff2, data::hostgrotesk500_woff2Size, "font/woff2" } };
    for (auto& f : files) if (path == f.name)
    {
        const auto* b = reinterpret_cast<const std::byte*> (f.d); if (String (f.type).startsWith ("font")) return Web::Resource { std::vector<std::byte> (b, b + f.n), f.type };
        // web views disagree about the encoding of pages like this one, so everything beyond plain ASCII is written as an escape
        const auto text = String::fromUTF8 (f.d, f.n); const bool html = String (f.type).contains ("html"); int script = html ? text.lastIndexOf ("<script>") : 0; std::vector<std::byte> out; out.reserve ((size_t) f.n + 4096); const auto put = [&out] (const char* c) { for (; *c != 0; ++c) out.push_back ((std::byte) *c); }; int i = 0; char esc[16];
        for (auto c = text.getCharPointer(); ! c.isEmpty(); ++i) { const auto u = (unsigned int) c.getAndAdvance(); if (u < 128) out.push_back ((std::byte) u); else { std::snprintf (esc, sizeof esc, i < script ? "&#x%x;" : "\\u%04x", u); put (esc); } }
        return Web::Resource { std::move (out), f.type };
    }
    return std::nullopt;
}

static std::vector<float> numbers (const var& v) { std::vector<float> f; if (auto* a = v.getArray()) { f.reserve ((size_t) a->size()); for (auto& x : *a) { const auto d = (float) (double) x; f.push_back (std::isfinite (d) ? d : 0.0f); } } return f; }

void CiperkiEditor::fromUi (const var& v)
{
    const auto* a = v.getArray(); if (a == nullptr || a->isEmpty()) return; const auto k = a->getReference (0).toString(); const auto at = [a] (int i) -> var { return i < a->size() ? a->getReference (i) : var(); }; const auto num = [&at] (int i) { return (float) (double) at (i); };
    if (k == "param") { const int i = (int) at (1); if (i < 0 || i >= cip::kParams) return; auto& g = gesture[(size_t) i]; if (! g) proc.touch (i, true); g = juce::Time::getMillisecondCounter() | 1u; shown[(size_t) i] = num (2); proc.setParam (i, num (2)); }
    else if (k == "pad") proc.setPad (juce::jlimit (0, 15, (int) at (1)), numbers (at (2)));
    else if (k == "glob") proc.setGlobals (numbers (at (1)));
    else if (k == "params") { const auto f = numbers (at (1)); for (int i = 0; i < std::min ((int) f.size(), (int) cip::kParams); ++i) { shown[(size_t) i] = f[(size_t) i]; if (std::abs (proc.getParam (i) - f[(size_t) i]) > 1.0e-4f) proc.setParam (i, f[(size_t) i]); } }
    else if (k == "pats") proc.setPatterns (numbers (at (1)));
    else if (k == "keys") proc.engine->player.ui = (juce::uint64) (juce::uint32) (int) at (1) | (juce::uint64) (juce::uint32) (int) at (2) << 24;
    else if (k == "samples") { const auto what = at (1).toString(); if (what == "begin") { kitOut.clear(); kitName = at (2).toString(); } else if (what == "drum") { CiperkiProcessor::KitDrum d; d.name = at (2).toString(); if (auto* l = at (3).getArray()) for (auto& s : *l) if (auto* q = s.getArray(); q != nullptr && q->size() == 2) d.sounds.push_back ({ q->getReference (0).toString(), numbers (q->getReference (1)) }); if (kitOut.size() < 16) kitOut.push_back (std::move (d)); } else if (what == "end") { lastExported = 0; proc.exportKit (kitName, std::move (kitOut)); kitOut.clear(); } }
    else if (k == "hit") proc.push ({ UiEvent::hit, (int) at (1), num (2), 0, (int) at (3) });
    else if (k == "off") proc.push ({ UiEvent::off, (int) at (1), 0, 0, 0 });
    else if (k == "key") proc.push ({ UiEvent::key, (int) at (1), num (3), num (2), (int) at (4) });
    else if (k == "keyoff") proc.push ({ UiEvent::keyOff, 0, 0, 0, (int) at (1) });
    else if (k == "hear") { proc.setPad (cip::kPads, numbers (at (1))); proc.push ({ UiEvent::hear, 0, 0.9f, 0, 0 }); }
    else if (k == "snip") { juce::MemoryOutputStream m; if (juce::Base64::convertFromBase64 (m, at (1).toString())) { auto& q = proc.engine->snip.back(); q.n = std::min ((int) cip::kSnip, (int) (m.getDataSize() / 2)); q.rate = juce::jlimit (8000.0f, 192000.0f, num (2)); const auto* d = static_cast<const juce::int16*> (m.getData()); for (int i = 0; i < q.n; ++i) q.d[i] = (float) d[i] / 32768.0f; proc.engine->snip.publish(); } }
    else if (k == "lib") { auto* o = new juce::DynamicObject(); const auto q = at (2).toString(); juce::Array<var> rest; for (int i = 3; i < a->size(); ++i) rest.add (a->getReference (i)); o->setProperty ("id", at (1)); o->setProperty ("data", Library::answer (q, rest)); web->emitEventIfBrowserIsVisible ("lib", var (o)); }
    else if (k == "out") sendOut (at (1).toString(), at (2).toString(), at (3), (int) at (4) != 0);
    else if (k == "save") proc.setJson (at (1).toString());
    else if (k == "size") { const float z = juce::jlimit (0.6f, 2.2f, num (1)); before = 0; shape.setFixedAspectRatio ((double) wide() / kH); setSize (juce::roundToInt ((float) wide() * z), juce::roundToInt (kH * z)); }
    else if (k == "panel") { const bool on = (int) at (1) != 0; if (on != proc.panelOpen) { const float z = proc.windowScale; proc.panelOpen = on; if (on) { fit (z); before = proc.windowScale < z - 0.004f ? z : 0; } else { fit (before > 0 ? before : z); before = 0; } } }
    else if (k == "space") passSpaceToHost (getWindowHandle());
    else if (k == "ready") { ready = true; sendState (false); juce::Array<var> l; for (auto& h : proc.lastHits()) l.add (pack (h)); if (! l.isEmpty()) web->emitEventIfBrowserIsVisible ("tape", l); }
}

var CiperkiEditor::pack (const cip::HitInfo& h)
{
    juce::Array<var> f; f.ensureStorageAllocated (150); for (float x : { (float) h.pad, h.vel, h.x, h.y, h.dur, h.fromX, h.fromY, h.n }) f.add (x); const auto* q = reinterpret_cast<const float*> (&h.s); for (int i = 0; i < cip::kSnd; ++i) f.add (q[i]); f.add (h.semis); f.add (h.flt); f.add (h.res); for (float x : h.fx) f.add (x); for (float x : h.cl) f.add (x); f.add (h.skip); f.add (h.moved); if (h.moved > 0) for (float x : h.deep) f.add (x); return f;
}

// A hit as WAV or a groove as MIDI. Files stay in Documents/ciperki, because Live keeps pointing at the file it was given.
void CiperkiEditor::sendOut (const String& kind, const String& name, const var& what, bool drag)
{
    juce::File f; if (kind == "wav") { if (auto* w = what.getArray(); w != nullptr && w->size() == 2) f = proc.render (numbers (w->getReference (0)), (float) (double) w->getReference (1), name); }
    else if (kind == "midi") { juce::MemoryOutputStream m; if (juce::Base64::convertFromBase64 (m, what.toString())) { f = Library::folder ("Grooves").getNonexistentChildFile (juce::File::createLegalFileName (name), ".mid", false); if (! f.replaceWithData (m.getData(), m.getDataSize())) f = juce::File(); } }
    const auto say = [this] (const String& t) { if (web) web->emitEventIfBrowserIsVisible ("note", t); }; if (f == juce::File()) { say ("Couldn't write the file."); return; }
    if (! drag) { say ("Saved as " + f.getFileName() + " in Documents, ciperki, " + f.getParentDirectory().getFileName() + "."); return; }
    juce::MessageManager::callAsync ([f, me = juce::Component::SafePointer<CiperkiEditor> (this)]
    {
        const bool taken = dragFileOut (f); if (me == nullptr || ! me->web) return; // the DAW may close the window during the drag
        me->web->emitEventIfBrowserIsVisible ("note", taken ? "Handed over " + f.getFileName() + "." : "Nothing took it, but " + f.getFileName() + " is in Documents, ciperki, " + f.getParentDirectory().getFileName() + ".");
    });
}

void CiperkiEditor::sendState (bool again)
{
    juce::Array<var> p; for (int i = 0; i < cip::kParams; ++i) p.add (shown[(size_t) i] = proc.getParam (i)); auto* o = new juce::DynamicObject(); o->setProperty ("json", proc.getJson()); o->setProperty ("params", p); o->setProperty ("again", again); o->setProperty ("panel", proc.panelOpen.load()); web->emitEventIfBrowserIsVisible ("state", var (o)); bpm = -1;
}

void CiperkiEditor::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounter(); for (int i = 0; i < cip::kParams; ++i) if (auto& g = gesture[(size_t) i]; g && now - g > 350) { g = 0; proc.touch (i, false); }
    if (! web || ! ready) return; ++tick; auto& e = *proc.engine;
    if (const int s = proc.stateVersion; s != version) { version = s; sendState (true); }

    juce::Array<var> hits; for (auto& h : proc.takeHits()) hits.add (pack (h));
    if (! hits.isEmpty() || tick % 2 == 0) { juce::Array<var> m; for (auto& x : e.meter) m.add (x.load()); m.add (e.peakL.load()); m.add (e.peakR.load()); m.add (e.wheelNow.load()); for (auto& x : e.pressNow) m.add (x.load()); for (auto& x : e.springNow) m.add (x.load()); for (auto& x : e.roomNow) m.add (x.load()); for (auto& x : e.srcNow) m.add (x.load()); for (auto& x : e.srcAt) m.add (x.load()); auto* o = new juce::DynamicObject(); o->setProperty ("h", hits); o->setProperty ("m", m); o->setProperty ("beat", e.beatNow()); o->setProperty ("time", e.timeNow()); const auto held = e.player.shown.load(); o->setProperty ("k", juce::Array<var> { (int) (held & 0xffffff), (int) (held >> 24) }); o->setProperty ("z", e.player.salt.load()); web->emitEventIfBrowserIsVisible ("eng", var (o)); }
    if (tick % 2) return;
    if (const int d = proc.exported, all = proc.toExport; d != lastExported) { lastExported = d; web->emitEventIfBrowserIsVisible ("note", d < all ? "Writing " + String (d) + " of " + String (all) + " samples." : "Saved " + String (all) + " samples in Documents, ciperki, Samples, " + proc.exportName + "."); }
    juce::Array<var> changed; for (int i = 0; i < cip::kParams; ++i) { const float x = proc.getParam (i); if (! gesture[(size_t) i] && std::abs (x - shown[(size_t) i]) > 5.0e-4f) { shown[(size_t) i] = x; changed.add (juce::Array<var> { i, x }); } } if (! changed.isEmpty()) web->emitEventIfBrowserIsVisible ("params", changed);
    if (const bool pl = proc.hostPlaying; pl != playing || std::abs (proc.hostBpm - bpm) > 1.0e-3) { playing = pl; bpm = proc.hostBpm; auto* o = new juce::DynamicObject(); o->setProperty ("playing", playing); o->setProperty ("bpm", bpm > 0 ? bpm : 120.0); web->emitEventIfBrowserIsVisible ("host", var (o)); }
}
