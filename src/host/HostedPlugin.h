// Un plugin VST2/VST3 dans un slot du rack.
#pragma once

#include "core/rack/IRackEffect.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

namespace c1202
{
class HostedPlugin final : public IRackEffect, private juce::AudioProcessorListener, private juce::AudioPlayHead
{
public:
    HostedPlugin (std::unique_ptr<juce::AudioPluginInstance>, const juce::String& name);
    ~HostedPlugin() override;

    std::string name() const override { return displayName; }
    void prepare (double sampleRate, int maxBlockSize) override;
    void process (float* const* stereo, int numSamples) noexcept override;
    bool mayStall() const noexcept override { return true; }
    int latencySamples() const noexcept override { return latency.load (std::memory_order_relaxed); }
    std::string saveState() override;
    bool restoreState (const std::string& base64);
    bool skippedLast() const noexcept override { return skipped; }
    bool stateMayHaveChanged() const noexcept override { return changed.load(); }
    void editorClosed() noexcept { changed.store (true); } // tous les plugins ne signalent pas ce qu'on y a réglé

    juce::AudioPluginInstance& instance() noexcept { return *plugin; }

private:
    void audioProcessorParameterChanged (juce::AudioProcessor*, int index, float) override;
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override;
    juce::Optional<PositionInfo> getPosition() const override;

    std::unique_ptr<juce::AudioPluginInstance> plugin;
    const std::string displayName;
    juce::AudioBuffer<float> buffer;
    juce::MidiBuffer midi;
    std::atomic<int> latency { 0 };
    std::atomic<bool> changed { true }; // depuis le dernier saveState()
    juce::int64 samplePosition = 0;
    bool skipped = false; // le dernier process() n'a rien pu faire
    double rate = 48000.0;
};
} // namespace c1202
