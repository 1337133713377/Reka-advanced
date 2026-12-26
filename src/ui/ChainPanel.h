// Un fichier .reka ou .rekafx, prêt à être chargé : ses effets, ceux qui manquent sur cet ordinateur, et la voie que
// chaque chaîne va rejoindre. Rien ne change dans la console avant le bouton CHARGER.
#pragma once

#include "Theme.h"
#include "control/ChainLoad.h"
#include "host/ChainImport.h"
#include "host/PluginHost.h"

namespace c1202::ui
{
class ChainPanel final : public juce::Component
{
public:
    ChainPanel (ConsoleController&, PluginHost&, const juce::File&, reka::Document);
    ~ChainPanel() override;

    std::function<void (std::vector<RackChain>, bool replace)> onLoad;
    std::function<void()> onCancel;

    void resized() override;
    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    class StripRow;
    void updateButton();
    void load();

    PluginHost& host;
    const reka::Document document;
    juce::String name, origin, summary;
    std::vector<std::unique_ptr<StripRow>> rows;
    juce::Component list;
    juce::Viewport viewport;
    juce::ToggleButton replace { utf8 ("Remplacer les effets déjà en place") };
    juce::TextButton cancel { "Annuler" }, confirm { "CHARGER" };
};
} // namespace c1202::ui
