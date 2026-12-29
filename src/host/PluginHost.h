// Façade de l'hébergement VST : catalogues, analyse et chargement.
#pragma once

#include "ChainCatalog.h"
#include "PluginCatalog.h"
#include "PluginScanner.h"
#include "control/ConsoleController.h"
#include "control/LibraryIndex.h"

namespace c1202
{
class PluginHost final : public IPluginLoader
{
public:
    // dataFolder : caches des catalogues et témoin de chargement.
    explicit PluginHost (const juce::File& dataFolder);

    std::shared_ptr<IRackEffect> loadPlugin (SlotState&, std::string& error) override;

    PluginCatalog& catalog() noexcept { return knownPlugins; }
    ChainCatalog& chains() noexcept { return knownChains; }
    PluginScanner& scanner() noexcept { return folderScanner; }

    // Tout ce qui est connu de cette machine, dans une seule liste.
    std::vector<LibraryItem> library() const;
    std::uint32_t libraryRevision() const noexcept { return knownPlugins.revision() + knownChains.revision(); } // change avec elle

    // Un dossier retiré de l'analyse : oublie ce qui s'y trouve, sauf ce qu'un autre dossier couvre encore.
    void forgetFolder (const juce::String& folder, const juce::StringArray& remaining);

    static SlotState slotFor (const juce::PluginDescription&);

    // Après un arrêt brutal, la session peut être rouverte sans charger aucun plugin.
    void setLoadingEnabled (bool shouldLoad) { loadingEnabled = shouldLoad; }
    // Sous Windows, les plugins chargés ensuite passent par l'hôte de REKA, ou par JUCE pour ceux dont il ne veut pas.
    void setRekaHost (bool wanted) { rekaHost = wanted; }

private:
    void blockPluginThatCrashedWhileLoading();
    std::shared_ptr<IRackEffect> loadWithReka (const juce::PluginDescription&, const std::string& state) const;

    juce::AudioPluginFormatManager formats;
    PluginCatalog knownPlugins;
    ChainCatalog knownChains;
    PluginScanner folderScanner;
    juce::File loadingMarker;
    bool loadingEnabled = true, rekaHost = true;
};
} // namespace c1202
