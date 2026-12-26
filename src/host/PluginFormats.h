#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace c1202
{
inline void addHostedFormats (juce::AudioPluginFormatManager& manager)
{
    manager.addFormat (std::make_unique<juce::VST3PluginFormat>());
    manager.addFormat (std::make_unique<juce::VSTPluginFormat>()); // VST2
}
} // namespace c1202
