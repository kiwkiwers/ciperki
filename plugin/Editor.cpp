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
    shape.setSizeLimits (kW * 6 / 10, kH * 6 / 10, kW * 22 / 10, kH * 22 / 10); shape.setFixedAspectRatio ((double) kW / kH); setConstrainer (&shape); setResizable (true, true);
    float z = proc.windowScale;
    // never open taller or wider than the screen, with room left for the DAW's title bar
    if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) z = juce::jmax (0.6f, juce::jmin (z, d->userBounds.getWidth() * 0.96f / kW, (d->userBounds.getHeight() - 70.0f) / kH));
    setSize (juce::roundToInt (kW * z), juce::roundToInt (kH * z)); cip::HitInfo h; while (proc.engine->popHit (h)) {} startTimerHz (60);
}
CiperkiEditor::~CiperkiEditor() { stopTimer(); proc.engine->preview = false; for (int i = 0; i < cip::kParams; ++i) if (gesture[(size_t) i]) proc.getParameters()[i]->endChangeGesture(); }
void CiperkiEditor::resized() { if (web) web->setBounds (getLocalBounds()); proc.windowScale = (float) getWidth() / kW; }
void CiperkiEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff3b3d4b)); if (web) return; g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (18.0f));
    g.drawFittedText ("ciperki plays, but its window needs the Microsoft Edge WebView2 Runtime.\nInstall it from Microsoft (search for \"WebView2 Runtime\"), then open this window again.", getLocalBounds().reduced (40), juce::Justification::centred, 4);
}

std::optional<Web::Resource> CiperkiEditor::resource (const String& path)
{
    struct F { const char* name; const char* d; int n; const char* type; };
    static const F files[] = { { "/", data::index_html, data::index_htmlSize, "text/html" }, { "/index.html", data::index_html, data::index_htmlSize, "text/html" }, { "/model.js", data::model_js, data::model_jsSize, "text/javascript" }, { "/host.js", data::host_js, data::host_jsSize, "text/javascript" }, { "/engine.js", data::engine_js, data::engine_jsSize, "text/javascript" }, { "/host-grotesk-400.woff2", data::hostgrotesk400_woff2, data::hostgrotesk400_woff2Size, "font/woff2" }, { "/host-grotesk-500.woff2", data::hostgrotesk500_woff2, data::hostgrotesk500_woff2Size, "font/woff2" } };
    for (auto& f : files) if (path == f.name) { const auto* b = reinterpret_cast<const std::byte*> (f.d); return Web::Resource { std::vector<std::byte> (b, b + f.n), f.type }; } return std::nullopt;
}

static std::vector<float> numbers (const var& v) { std::vector<float> f; if (auto* a = v.getArray()) { f.reserve ((size_t) a->size()); for (auto& x : *a) { const auto d = (float) (double) x; f.push_back (std::isfinite (d) ? d : 0.0f); } } return f; }

void CiperkiEditor::fromUi (const var& v)
{
    const auto* a = v.getArray(); if (a == nullptr || a->isEmpty()) return; const auto k = a->getReference (0).toString(); const auto at = [a] (int i) -> var { return i < a->size() ? a->getReference (i) : var(); }; const auto num = [&at] (int i) { return (float) (double) at (i); };
    if (k == "param") { const int i = (int) at (1); if (i < 0 || i >= cip::kParams) return; auto& g = gesture[(size_t) i]; if (! g) proc.getParameters()[i]->beginChangeGesture(); g = juce::Time::getMillisecondCounter() | 1u; shown[(size_t) i] = num (2); proc.setParam (i, num (2)); }
    else if (k == "pad") proc.setPad (juce::jlimit (0, 15, (int) at (1)), numbers (at (2)));
    else if (k == "glob") proc.setGlobals (numbers (at (1)));
    else if (k == "params") { const auto f = numbers (at (1)); for (int i = 0; i < std::min ((int) f.size(), (int) cip::kParams); ++i) { shown[(size_t) i] = f[(size_t) i]; if (std::abs (proc.getParam (i) - f[(size_t) i]) > 1.0e-4f) proc.setParam (i, f[(size_t) i]); } }
    else if (k == "seq") proc.setSequence (numbers (at (1)), num (2));
    else if (k == "preview") proc.engine->preview = (bool) at (1);
    else if (k == "hit") proc.push ({ UiEvent::hit, (int) at (1), num (2), 0, 0 });
    else if (k == "key") proc.push ({ UiEvent::key, (int) at (1), num (3), num (2), (int) at (4) });
    else if (k == "keyoff") proc.push ({ UiEvent::keyOff, 0, 0, 0, (int) at (1) });
    else if (k == "hear") { proc.setPad (cip::kPads, numbers (at (1))); proc.push ({ UiEvent::hear, 0, 0.9f, 0, 0 }); }
    else if (k == "save") proc.setJson (at (1).toString());
    else if (k == "size") { const float z = juce::jlimit (0.6f, 2.2f, num (1)); setSize (juce::roundToInt (kW * z), juce::roundToInt (kH * z)); }
    else if (k == "space") passSpaceToHost (getWindowHandle());
    else if (k == "ready") { ready = true; sendState (false); }
}

void CiperkiEditor::sendState (bool again)
{
    juce::Array<var> p; for (int i = 0; i < cip::kParams; ++i) p.add (shown[(size_t) i] = proc.getParam (i)); auto* o = new juce::DynamicObject(); o->setProperty ("json", proc.getJson()); o->setProperty ("params", p); o->setProperty ("again", again); web->emitEventIfBrowserIsVisible ("state", var (o)); bpm = -1;
}

void CiperkiEditor::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounter(); for (int i = 0; i < cip::kParams; ++i) if (auto& g = gesture[(size_t) i]; g && now - g > 350) { g = 0; proc.getParameters()[i]->endChangeGesture(); }
    if (! web || ! ready) return; ++tick; auto& e = *proc.engine;
    if (const int s = proc.stateVersion; s != version) { version = s; sendState (true); }

    juce::Array<var> hits; cip::HitInfo h; while (e.popHit (h)) { juce::Array<var> f; f.ensureStorageAllocated (77); for (float x : { (float) h.pad, h.vel, h.x, h.y, h.dur, h.fromX, h.fromY, h.n }) f.add (x); const auto* q = reinterpret_cast<const float*> (&h.s); for (int i = 0; i < cip::kSnd; ++i) f.add (q[i]); f.add (h.semis); hits.add (f); }
    if (! hits.isEmpty() || tick % 2 == 0) { juce::Array<var> m; for (auto& x : e.meter) m.add (x.load()); m.add (e.peakL.load()); m.add (e.peakR.load()); auto* o = new juce::DynamicObject(); o->setProperty ("h", hits); o->setProperty ("m", m); o->setProperty ("beat", e.beatNow()); o->setProperty ("time", e.timeNow()); web->emitEventIfBrowserIsVisible ("eng", var (o)); }
    if (tick % 2) return;
    juce::Array<var> changed; for (int i = 0; i < cip::kParams; ++i) { const float x = proc.getParam (i); if (! gesture[(size_t) i] && std::abs (x - shown[(size_t) i]) > 5.0e-4f) { shown[(size_t) i] = x; changed.add (juce::Array<var> { i, x }); } } if (! changed.isEmpty()) web->emitEventIfBrowserIsVisible ("params", changed);
    if (const bool pl = proc.hostPlaying; pl != playing || std::abs (proc.hostBpm - bpm) > 1.0e-3) { playing = pl; bpm = proc.hostBpm; auto* o = new juce::DynamicObject(); o->setProperty ("playing", playing); o->setProperty ("bpm", bpm > 0 ? bpm : 120.0); web->emitEventIfBrowserIsVisible ("host", var (o)); }
}
