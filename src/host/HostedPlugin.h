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
    explicit HostedPlugin (std::unique_ptr<juce::AudioPluginInstance>);
    ~HostedPlugin() override;

    std::string name() const override { return plugin->getName().toStdString(); }
    void prepare (double sampleRate, int maxBlockSize) override;
    void process (float* const* stereo, int numSamples) noexcept override;
    int latencySamples() const noexcept override { return latency.load (std::memory_order_relaxed); }
    std::string saveState() override;
    bool restoreState (const std::string& base64);
    bool stateMayHaveChanged() const noexcept override { return changed.load(); }
    void editorClosed() noexcept { changed.store (true); } // tous les plugins ne signalent pas ce qu'on y a réglé

    juce::AudioPluginInstance& instance() noexcept { return *plugin; }

private:
    void audioProcessorParameterChanged (juce::AudioProcessor*, int index, float) override;
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override;
    juce::Optional<PositionInfo> getPosition() const override;

    std::unique_ptr<juce::AudioPluginInstance> plugin;
    juce::AudioBuffer<float> buffer;
    juce::MidiBuffer midi;
    std::atomic<int> latency { 0 };
    std::atomic<bool> changed { true }; // depuis le dernier saveState()
    juce::int64 samplePosition = 0;
    double rate = 48000.0;
};
} // namespace c1202
