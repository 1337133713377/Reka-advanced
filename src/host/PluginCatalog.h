// Catalogue des plugins connus de cette machine : métadonnées en cache et liste noire.
// Sur le thread de messages uniquement ; l'analyseur lui remet ses résultats.
#pragma once

#include "core/model/ConsoleState.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <map>
#include <vector>

namespace c1202
{
class PluginCatalog
{
public:
    // Un fichier trouvé sur cette machine. S'il a été bloqué ou ne contient aucun plugin, `problem` dit pourquoi.
    // Ni plugin, ni problème : il attend d'être analysé.
    struct ScannedFile
    {
        juce::String format, path;
        juce::int64 stamp = 0; // date du fichier lors de l'analyse : s'il change, on réessaie
        juce::String problem;
        std::vector<juce::PluginDescription> plugins;
        juce::int64 modified = 0; // date à montrer, 0 si inconnue
    };

    explicit PluginCatalog (juce::File storageFile);
    ~PluginCatalog() { save(); }

    std::vector<juce::PluginDescription> plugins() const; // triés par nom
    template <typename Visit> void forEachPlugin (Visit&& visit) const
    {
        for (const auto& [path, file] : files)
            for (const auto& p : file.plugins)
                visit (p);
    }
    const std::map<juce::String, ScannedFile>& entries() const noexcept { return files; }
    std::vector<ScannedFile> blocked() const;

    // Retrouve un plugin d'une scène, même créée sur l'autre OS : identifiant, sinon nom et fabricant.
    const juce::PluginDescription* find (const PluginReference&) const;

    static PluginReference referenceTo (const juce::PluginDescription&);

    void store (std::vector<ScannedFile>);
    void forget (const juce::StringArray& paths);
    void unblockAll(); // seront réessayés à la prochaine analyse
    std::uint32_t revision() const noexcept { return changes; }
    void save(); // sans effet si rien n'a changé. L'analyse regroupe ses écritures ; à appeler à la fin.

    std::map<juce::String, juce::int64> stamps() const; // chemin -> date connue
    static juce::int64 stampOf (const juce::File&);

private:
    void load();

    juce::File storage;
    std::map<juce::String, ScannedFile> files; // par chemin
    std::uint32_t changes = 0, saved = 0;
};
} // namespace c1202
