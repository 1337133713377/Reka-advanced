// Un plugin dans un slot du rack, tenu par l'hôte de REKA au lieu de celui de JUCE. Windows seulement, sans JUCE.
#pragma once

#include "Plugin.h"
#include "core/rack/IRackEffect.h"

#include <functional>
#include <memory>

namespace c1202
{
class NativeEffect final : public IRackEffect
{
public:
    // Réglages du plugin, au format de REKA, vers celui qu'on enregistre dans la scène.
    using Encoder = std::function<std::string (const std::vector<std::uint8_t>& state, int vst2Uid)>;

    // Nul si le plugin ne se charge pas ou refuse ses réglages. `state` vide : ceux d'origine.
    static std::shared_ptr<NativeEffect> load (const native::PluginDesc&, const std::vector<std::uint8_t>& state, Encoder, std::string& error);
    ~NativeEffect() override;

    std::string name() const override { return displayName; }
    const char* host() const noexcept override { return "REKA"; }
    void prepare (double sampleRate, int maxBlockSize) override;
    void process (float* const* stereo, int numSamples) noexcept override;
    bool mayStall() const noexcept override { return true; }
    bool skippedLast() const noexcept override { return skipped; }
    int latencySamples() const noexcept override { return latency.load (std::memory_order_relaxed); }
    std::string saveState() override;
    // Comme HostedPlugin : ses réglages ne changent que par sa fenêtre, et on ne lui demande rien tant qu'elle est ouverte.
    bool stateMayHaveChanged() const noexcept override { return changed && window == nullptr; }

    // Fenêtre du plugin, gardée par Windows devant `inFrontOf`. `onClosed` : l'utilisateur l'a fermée ; peut tout détruire.
    bool openWindow (HWND inFrontOf, const std::string& title, std::function<void()> onClosed);
    void closeWindow();
    void bringToFront();
    void setTitle (const std::string&);
    HWND handle() const noexcept { return window; }

private:
    NativeEffect (std::unique_ptr<native::Plugin>, std::string name, Encoder);

    static LRESULT CALLBACK windowProc (HWND, UINT, WPARAM, LPARAM);
    LRESULT message (UINT, WPARAM, LPARAM);
    void fitWindow (int width, int height);
    void refreshLatency() noexcept { latency.store (plugin->latency(), std::memory_order_relaxed); }

    const std::unique_ptr<native::Plugin> plugin;
    const std::string displayName;
    const Encoder encode;
    const DWORD thread = GetCurrentThreadId(); // celui des fenêtres
    std::string saved; // au cas où le plugin ne rendrait plus ses réglages
    std::atomic<int> latency { 0 };
    std::atomic<bool> latencyAsked { false }; // annoncée depuis un autre thread : relue à la prochaine occasion
    bool changed = false, skipped = false, fitting = false;
    HWND window = nullptr;
    std::function<void()> whenClosed;
};
} // namespace c1202
