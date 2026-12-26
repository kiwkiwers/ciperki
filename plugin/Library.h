#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

// Where kits, drums, hits and grooves are kept: plain files in Documents/ciperki. Settings live with the app data.
namespace Library
{
    juce::File folder (const juce::String& name);                       // made if needed
    juce::var answer (const juce::String& question, const juce::Array<juce::var>& args); // what the window asks (see ui/host.js, H.lib)
    bool startKit (juce::String& json, std::vector<float>& numbers);     // the kit new instances open with, if one was chosen
}
