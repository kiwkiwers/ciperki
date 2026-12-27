#pragma once
#include "Engine.h"
#include "Library.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <deque>

// Something the window asked for, handed to the audio thread
struct UiEvent { enum Kind { hit, key, keyOff, hear, off } kind; int i; float vel, semis; int note; };

class CiperkiProcessor final : public juce::AudioProcessor, private juce::VST3ClientExtensions, private juce::Timer
{
public:
    CiperkiProcessor();
    ~CiperkiProcessor() override { stopTimer(); writer.removeAllJobs (true, 20000); }

    void prepareToPlay (double rate, int block) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    VST3ClientExtensions* getVST3ClientExtensions() override { return this; }
    bool getPluginHasMainInput() const override { return false; } // the input is a sidechain

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "ciperki"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ───────── used by the window (message thread) ─────────
    void setPad (int i, const std::vector<float>&);
    void setGlobals (const std::vector<float>&);
    void setPatterns (const std::vector<float>&);
    void setParam (int i, float value);          // plain value, tells the host
    float getParam (int i) const { return params[(size_t) i]->get(); }
    void touch (int i, bool down) { auto* p = params[(size_t) i]; if (down) p->beginChangeGesture(); else p->endChangeGesture(); } // the host lists some of them in another order than the engine does
    void push (const UiEvent&);
    std::vector<cip::HitInfo> takeHits();         // new hits since the last call; the last 64 are also remembered
    const std::deque<cip::HitInfo>& lastHits() const { return tape; }
    static int layoutOf (const std::vector<float>&); // the version that wrote these numbers
    juce::File render (const std::vector<float>& sound, float velocity, const juce::String& name) const; // one hit as a WAV file
    // a whole kit as WAV files, written in the background: every sound hard, and soft in the same proportion
    struct KitSound { juce::String name; std::vector<float> sound; }; struct KitDrum { juce::String name; std::vector<KitSound> sounds; };
    void exportKit (const juce::String& name, std::vector<KitDrum>); std::atomic<int> exported { 0 }, toExport { 0 }; juce::String exportName; // message thread only
    void setJson (const juce::String&);
    juce::String getJson() const { const juce::ScopedLock l (lock); return json; }

    std::unique_ptr<cip::Engine> engine = std::make_unique<cip::Engine>();
    std::atomic<bool> hostPlaying { false }; std::atomic<double> hostBpm { 0 };
    std::atomic<int> stateVersion { 0 };         // goes up whenever the host loads a project or preset
    std::atomic<float> windowScale { 1.0f }; std::atomic<bool> windowOpen { false }, panelOpen { false };

private:
    static BusesProperties makeBuses();
    void apply (const std::vector<float>& numbers, bool withParams, int version = 7);
    void timerCallback() override { if (! windowOpen) takeHits(); } // so hits played with the window closed are not lost
    std::vector<float> collect() const;

    juce::CriticalSection lock;                  // guards everything below except the event queue
    juce::String json; std::array<std::vector<float>, cip::kPads> pads; std::vector<float> globals, patterns, side;
    std::array<juce::AudioParameterFloat*, cip::kParams> params {};
    juce::AbstractFifo fifo { 256 }; std::array<UiEvent, 256> events {}; std::deque<cip::HitInfo> tape; juce::ThreadPool writer { 1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CiperkiProcessor)
};
