#pragma once
#include "Engine.h"
#include <juce_audio_utils/juce_audio_utils.h>

// Something the window asked for, handed to the audio thread
struct UiEvent { enum Kind { hit, key, keyOff, hear } kind; int i; float vel, semis; int note; };

class CiperkiProcessor final : public juce::AudioProcessor
{
public:
    CiperkiProcessor();
    ~CiperkiProcessor() override = default;

    void prepareToPlay (double rate, int block) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "ciperki"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }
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
    void setSequence (const std::vector<float>&, float length);
    void setParam (int i, float value);          // plain value, tells the host
    float getParam (int i) const { return params[(size_t) i]->get(); }
    void push (const UiEvent&);
    void setJson (const juce::String&);
    juce::String getJson() const { const juce::ScopedLock l (lock); return json; }

    std::unique_ptr<cip::Engine> engine = std::make_unique<cip::Engine>();
    std::atomic<bool> hostPlaying { false }; std::atomic<double> hostBpm { 0 };
    std::atomic<int> stateVersion { 0 };         // goes up whenever the host loads a project or preset
    std::atomic<float> windowScale { 1.0f };

private:
    static BusesProperties makeBuses();
    void apply (const std::vector<float>& numbers, bool withParams);
    std::vector<float> collect() const;

    juce::CriticalSection lock;                  // guards everything below except the event queue
    juce::String json; std::array<std::vector<float>, cip::kPads> pads; std::vector<float> globals, sequence { 0, 4 };
    std::array<juce::AudioParameterFloat*, cip::kParams> params {};
    juce::AbstractFifo fifo { 256 }; std::array<UiEvent, 256> events {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CiperkiProcessor)
};
