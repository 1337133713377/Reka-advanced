// Fichiers .reka, .rekafx et .rpp trouvés sur cet ordinateur, avec la liste de leurs effets. Les réglages n'y
// sont pas : ils sont relus dans le fichier au moment de le charger. Sur le thread de messages uniquement.
#pragma once

#include "core/model/RekaFile.h"
#include "core/scan/ScanFilter.h"

#include <juce_core/juce_core.h>

#include <map>
#include <vector>

namespace c1202
{
class ChainCatalog
{
public:
    struct Entry
    {
        juce::String path;
        juce::int64 stamp = 0; // date du fichier quand il a été lu
        juce::String problem;  // illisible : pourquoi
        reka::Document document;
    };

    explicit ChainCatalog (juce::File storageFile);
    ~ChainCatalog() { save(); }

    const std::map<juce::String, Entry>& entries() const noexcept { return files; }
    void store (std::vector<Entry>);
    void forget (const juce::StringArray& paths);
    std::map<juce::String, juce::int64> stamps() const;
    std::uint32_t revision() const noexcept { return changes; }
    void save(); // sans effet si rien n'a changé

    static scan::FileKind kindOf (const juce::String& path); // d'après son extension
    static Entry read (const juce::File&); // ouvre le fichier ; de n'importe quel thread

private:
    void load();

    juce::File storage;
    std::map<juce::String, Entry> files; // par chemin
    std::uint32_t changes = 0, saved = 0;
};
} // namespace c1202
