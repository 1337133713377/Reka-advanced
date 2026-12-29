#pragma once

#include "BoundPanel.h"
#include "Theme.h"
#include "control/AppSettings.h"
#include "host/PluginHost.h"

namespace c1202::ui
{
class Backdrop;

// La fenêtre des réglages propres à la machine, une page par sujet.
class SettingsPanel final : public juce::Component
{
public:
    enum class Page { devices, plugins, appearance, colours, about };

    // `version` : telle qu'affichée dans À propos.
    SettingsPanel (ConsoleController&, PluginHost&, AppSettings&, Backdrop&, const juce::String& version, std::function<void (int)> applyTheme, std::function<void()> applyColours);
    ~SettingsPanel() override;

    void show (Page);
    void backdropChanged(); // l'image de fond, ou son état
    std::function<void()> onChange;      // réglages à enregistrer
    std::function<void()> onOpenLibrary, onScanStarted;

    void resized() override;
    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    class DevicesPage;
    class PluginsPage;
    void changed() { if (onChange) onChange(); }

    std::array<juce::TextButton, 5> tabs;
    std::array<std::unique_ptr<juce::Component>, 5> pages; // même ordre que Page
    int current = 0;
};
} // namespace c1202::ui
