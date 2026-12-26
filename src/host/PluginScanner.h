// Recherche des plugins et des chaînes d'effets, en deux temps, sans jamais occuper le thread de messages :
//   1. le parcours du disque (core/scan/DiskWalker), sur plusieurs threads ;
//   2. l'ouverture des seuls fichiers nouveaux ou modifiés. Chaque plugin est ouvert dans un processus séparé, quelques-uns
//      à la fois : celui qui plante ou se fige n'emporte pas l'application, il est mis en liste noire.
// Ce qui est trouvé paraît aussitôt dans les catalogues, avant même d'être vérifié.
#pragma once

#include "ChainCatalog.h"
#include "PluginCatalog.h"
#include "core/scan/DiskWalker.h"

#include <functional>
#include <mutex>
#include <optional>
#include <stop_token>

namespace c1202
{
class PluginScanner final : private juce::Thread, private juce::AsyncUpdater
{
public:
    struct Progress
    {
        bool running = false;       // jusqu'à ce que tous les résultats soient dans les catalogues
        bool cancelled = false;
        bool exploring = false;     // parcours du disque ; ensuite, vérification des plugins
        bool wholeComputer = false;
        scan::WalkProgress walk;    // ce que le parcours a lu et trouvé
        int done = 0, total = 0;    // plugins à vérifier
        int added = 0, failed = 0;  // nouveaux venus ; fichiers inutilisables parmi ceux qui viennent d'être vérifiés
        juce::String current;       // chemin exact en cours de lecture
        double fraction = 0.0;      // de l'ensemble, 0..1
        double seconds = 0.0;       // depuis le début ; figé à la fin
    };

    PluginScanner (PluginCatalog&, ChainCatalog&, juce::AudioPluginFormatManager&, juce::File cacheFile);
    ~PluginScanner() override;

    // `folders` s'ajoute aux dossiers habituels des plugins ; `wholeComputer`, tous les disques en plus.
    // Une analyse en cours est remplacée.
    void scan (const juce::StringArray& folders, bool wholeComputer = false);
    void cancel();
    Progress progress() const;

    juce::StringArray standardFolders() const; // là où les plugins s'installent d'ordinaire

    std::function<void()> onProgress; // thread de messages
    int timeoutMs = 30000;            // par fichier
    bool systemFolders = true;        // chercher aussi dans les dossiers habituels

    // À appeler au tout début du programme : si ce processus est un analyseur, il fait son travail et
    // renvoie son code de sortie.
    static std::optional<int> runChildIfRequested (const juce::StringArray& arguments);
    static constexpr const char* kChildFlag = "--scan-plugin";

private:
    struct Request { juce::StringArray folders; bool wholeComputer = false; };
    struct Candidate { juce::String format, path; juce::int64 stamp = 0, modified = 0; };
    struct Outcome { PluginCatalog::ScannedFile file; bool retryAlone = false; };

    void start (Request);
    void run() override;
    void handleAsyncUpdate() override;
    bool explore (std::vector<scan::FoundFile>&);
    void readChains (const std::vector<scan::FoundFile>&);
    void openPlugins (const std::vector<Candidate>&);
    Outcome openInChild (const Candidate&);
    void publish (PluginCatalog::ScannedFile);
    void loadCache();
    void saveCache() const;

    PluginCatalog& plugins;
    ChainCatalog& chains;
    juce::AudioPluginFormatManager& formats;
    juce::File cache;

    Request request;
    std::optional<Request> queued; // demandée pendant une autre analyse
    std::map<juce::String, juce::int64> knownPlugins, knownChains;
    std::stop_source stop;
    scan::DiskWalker walker;
    bool cacheLoaded = false;

    mutable std::mutex mutex;
    Progress state;
    bool ended = false; // le thread a fini ; ses derniers résultats attendent peut-être d'être remis
    juce::int64 startedAt = 0;
    juce::StringArray opened; // plugins ouverts en ce moment, dans leurs processus
    std::vector<PluginCatalog::ScannedFile> foundPlugins;
    std::vector<ChainCatalog::Entry> foundChains;
    juce::StringArray gone;
    juce::int64 lastSave = 0; // thread de messages
};
} // namespace c1202
