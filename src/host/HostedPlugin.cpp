#include "HostedPlugin.h"

#include "core/rack/RackWorker.h"

#include <cstring>

namespace c1202
{
namespace
{
// Un VST2 sans bloc de réglages : REAPER note à la place la valeur de chaque paramètre, ce qu'on ne peut savoir qu'une
// fois le plugin ouvert. `state` est un FXB, où ces valeurs se présentent comme un bloc. Rend faux si ce n'est pas le cas.
bool restoreParameters (juce::AudioPluginInstance& plugin, const juce::MemoryBlock& state)
{
    constexpr size_t kHeader = 160, kValue = sizeof (float);
    const auto& parameters = plugin.getParameters();
    const auto* data = static_cast<const char*> (state.getData());
    if (parameters.isEmpty() || state.getSize() != kHeader + (size_t) parameters.size() * kValue || std::memcmp (data + 8, "FBCh", 4) != 0)
        return false;

    const auto* client = plugin.getVSTClient();
    if (juce::MemoryBlock block; client == nullptr || client->getChunkData (block, false))
        return false;
    for (int i = 0; i < parameters.size(); ++i)
    {
        float value = 0.0f;
        std::memcpy (&value, data + kHeader + (size_t) i * kValue, kValue);
        if (value >= 0.0f && value <= 1.0f)
            parameters.getUnchecked (i)->setValue (value);
    }
    return true;
}

thread_local bool processing = false; // ce thread est en train de faire calculer un plugin
} // namespace

HostedPlugin::HostedPlugin (std::unique_ptr<juce::AudioPluginInstance> p, const juce::String& name) : plugin (std::move (p)), displayName (name.toStdString())
{
    plugin->addListener (this);
    plugin->setPlayHead (this);
    plugin->enableAllBuses();

    // Stéréo en entrée et en sortie principales ; les autres bus (sidechain, sorties séparées) sont
    // coupés si le plugin l'accepte. Sinon on garde sa disposition, et process() s'y adapte.
    auto wanted = plugin->getBusesLayout();
    for (auto* buses : { &wanted.inputBuses, &wanted.outputBuses })
        for (int i = 0; i < buses->size(); ++i)
            buses->set (i, i == 0 ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::disabled());
    if (! plugin->setBusesLayout (wanted))
        plugin->disableNonMainBuses();
}

HostedPlugin::~HostedPlugin()
{
    plugin->removeListener (this);
    plugin->setPlayHead (nullptr);
    plugin->releaseResources();
}

void HostedPlugin::prepare (double sampleRate, int maxBlockSize)
{
    rate = sampleRate;
    plugin->releaseResources();
    plugin->setNonRealtime (false);
    plugin->setRateAndBufferSizeDetails (sampleRate, maxBlockSize);
    plugin->prepareToPlay (sampleRate, maxBlockSize);
    buffer.setSize (std::max ({ 2, plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels() }), maxBlockSize);
    midi.ensureSize (2048);
    latency.store (plugin->getLatencySamples(), std::memory_order_relaxed);
}

void HostedPlugin::process (float* const* stereo, int numSamples) noexcept
{
    // Le moteur audio n'attend jamais un plugin en train d'être reconfiguré. Le thread d'un rack, lui, a de l'avance.
    skipped = true;
    const auto& callback = plugin->getCallbackLock();
    if (RackWorker::isCurrentThread())
        callback.enter();
    else if (! callback.tryEnter())
        return;
    const std::unique_ptr<const juce::CriticalSection, void (*) (const juce::CriticalSection*)> leave (&callback, [] (const juce::CriticalSection* c) { c->exit(); });
    if (plugin->isSuspended() || numSamples > buffer.getNumSamples())
        return;

    const int inputs = plugin->getMainBusNumInputChannels(), outputs = plugin->getMainBusNumOutputChannels();
    juce::AudioBuffer<float> block (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), numSamples);
    block.clear();
    if (inputs == 1)
    {
        block.addFrom (0, 0, stereo[0], numSamples, 0.5f);
        block.addFrom (0, 0, stereo[1], numSamples, 0.5f);
    }
    else if (inputs >= 2)
        for (int ch = 0; ch < 2; ++ch)
            block.copyFrom (ch, 0, stereo[ch], numSamples);

    midi.clear();
    processing = true;
    try
    {
        plugin->processBlock (block, midi);
        processing = false;
    }
    catch (...)
    {
        processing = false;
        return; // une exception C++ ne doit pas remonter jusqu'au pilote audio
    }
    samplePosition += numSamples;
    skipped = false;

    if (outputs > 0)
        for (int ch = 0; ch < 2; ++ch)
            juce::FloatVectorOperations::copy (stereo[ch], block.getReadPointer (std::min (ch, outputs - 1)), numSamples);
}

std::string HostedPlugin::saveState()
{
    changed.store (false); // avant de lire : ce qui change pendant la lecture sera relu
    juce::MemoryBlock state;
    plugin->getStateInformation (state);
    return juce::Base64::toBase64 (state.getData(), state.getSize()).toStdString();
}

bool HostedPlugin::restoreState (const std::string& base64)
{
    juce::MemoryBlock state;
    {
        juce::MemoryOutputStream out (state, false);
        if (! juce::Base64::convertFromBase64 (out, juce::String (base64)))
            return false;
    }
    if (! restoreParameters (*plugin, state))
        plugin->setStateInformation (state.getData(), (int) state.getSize());
    return true;
}

void HostedPlugin::audioProcessorChanged (juce::AudioProcessor* p, const ChangeDetails& details)
{
    if (details.latencyChanged)
        latency.store (p->getLatencySamples(), std::memory_order_relaxed);
    if (details.nonParameterStateChanged || details.programChanged)
        changed.store (true);
}

// Appelable depuis le thread audio. Les vumètres que certains plugins publient comme des paramètres bougent sans
// arrêt, mais ne sont pas des réglages. Les prendre pour tels ferait relire l'état du plugin à chaque sauvegarde
// automatique : pendant ce temps, certains ne calculent plus. Ce qu'un plugin change en calculant n'est jamais un réglage.
void HostedPlugin::audioProcessorParameterChanged (juce::AudioProcessor* p, int index, float)
{
    if (processing)
        return;
    const auto& parameters = p->getParameters();
    if (! juce::isPositiveAndBelow (index, parameters.size()) || parameters.getUnchecked (index)->isAutomatable())
        changed.store (true);
}

// Pas de transport dans une console : on annonce une lecture continue à 120 BPM, pour que les effets
// calés sur le tempo fonctionnent.
juce::Optional<juce::AudioPlayHead::PositionInfo> HostedPlugin::getPosition() const
{
    constexpr double bpm = 120.0;
    const double seconds = (double) samplePosition / rate;
    PositionInfo info;
    info.setIsPlaying (true);
    info.setBpm (bpm);
    info.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
    info.setTimeInSamples (samplePosition);
    info.setTimeInSeconds (seconds);
    info.setPpqPosition (seconds * bpm / 60.0);
    return info;
}
} // namespace c1202
