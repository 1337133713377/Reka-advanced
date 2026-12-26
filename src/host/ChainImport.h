// D'un effet lu dans un fichier de REKA à un effet du rack : retrouver le plugin sur cet ordinateur, et mettre ses
// réglages au format qu'attend JUCE.
#pragma once

#include "PluginCatalog.h"
#include "core/model/RekaFile.h"

#include <unordered_map>

namespace c1202
{
enum class EffectPresence
{
    ready,
    missing,    // pas installé, ou pas encore trouvé
    unsupported // VST2 dans une version compilée sans lui, effet propre à REAPER, instrument
};

struct ImportedEffect
{
    EffectPresence presence = EffectPresence::unsupported;
    SlotState slot; // vide si `unsupported` et sans plugin ; un plugin absent garde ses réglages, pour le jour où il sera là
};

class ChainImporter
{
public:
    // Garde des repères vers le catalogue : ne survit pas à un changement de celui-ci.
    explicit ChainImporter (const PluginCatalog&);

    EffectPresence presenceOf (const reka::Effect&) const; // sans convertir les réglages
    ImportedEffect effect (const reka::Effect&) const;
    // Toute la chaîne d'une entrée, dans l'ordre. Les effets que cette application ne sait pas héberger sont laissés de côté.
    RackState rack (const reka::Strip&) const;

private:
    struct Known { const juce::PluginDescription* plugin; std::string file, name, longName, maker; };
    const juce::PluginDescription* findInstalled (const reka::Effect&) const;

    std::vector<Known> plugins;
    std::unordered_multimap<std::string, size_t> byKey; // identifiant, nom de fichier ou nom, précédés du format
};
} // namespace c1202
