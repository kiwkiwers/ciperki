#pragma once
#include "Processor.h"

// Gives a press of the spacebar to the DAW, because the web view would otherwise swallow it (HostKeys.cpp)
void passSpaceToHost (void* windowHandle);

// Starts a real file drag that any program can accept. The mouse button is already down (HostKeys.cpp)
bool dragFileOut (const juce::File&); // true when something took it

// The window: the interface in ui/ shown in a web view, plus the messages between it and the engine
class CiperkiEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit CiperkiEditor (CiperkiProcessor&);
    ~CiperkiEditor() override;
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    static constexpr int kW = 1280, kH = 880;
    static juce::WebBrowserComponent::Options options (CiperkiEditor&);
    static std::optional<juce::WebBrowserComponent::Resource> resource (const juce::String& path);
    void timerCallback() override;
    void fromUi (const juce::var&);
    void sendState (bool again);
    void sendOut (const juce::String& kind, const juce::String& name, const juce::var& what, bool drag);
    static juce::var pack (const cip::HitInfo&);

    CiperkiProcessor& proc; juce::ComponentBoundsConstrainer shape; std::unique_ptr<juce::WebBrowserComponent> web; std::vector<CiperkiProcessor::KitDrum> kitOut; juce::String kitName; int lastExported = 0;
    std::array<float, cip::kParams> shown {}; std::array<juce::uint32, cip::kParams> gesture {}; int version = 0, tick = 0; bool ready = false, playing = false; double bpm = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CiperkiEditor)
};
