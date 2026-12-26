// Parcours du disque à la recherche des plugins et des chaînes d'effets, sur plusieurs threads.
//
// Chaque thread garde sa propre pile de dossiers et n'en cède une part que si un autre n'a plus rien à lire : presque
// aucune attente entre eux. Aucun fichier n'est ouvert, sauf les .dll (ou .so) encore inconnus, dont l'en-tête dit
// en quelques lectures s'il s'agit d'un VST2.
#pragma once

#include "ScanFilter.h"

#include <atomic>
#include <functional>
#include <mutex>
#include <stop_token>
#include <string>
#include <unordered_set>
#include <vector>

namespace c1202::scan
{
struct FoundFile
{
    FileKind kind;
    std::filesystem::path path;
    std::int64_t modified = 0; // millisecondes depuis 1970
};

struct WalkRequest
{
    std::vector<std::filesystem::path> folders;
    bool wholeComputer = false;                 // plus tous les disques de la machine, sans les dossiers du système
    int threads = 0;                            // 0 : selon le processeur
};

struct WalkProgress
{
    std::size_t folders = 0, files = 0; // lus jusqu'ici
    std::size_t found = 0;
    std::size_t denied = 0;             // dossiers interdits d'accès, passés
    std::size_t brokenLinks = 0;        // raccourcis qui ne mènent plus nulle part
    double fraction = 0.0;              // 0..1, ne recule jamais
    std::string current;                // dossier en cours
};

// Bibliothèques déjà lues qui ne sont pas des plugins : une empreinte de leur chemin, taille et date. Tant que le
// fichier ne change pas, il n'est pas rouvert.
using RejectedBinaries = std::unordered_set<std::uint64_t>;

class DiskWalker
{
public:
    // Bloque jusqu'à la fin, ou jusqu'à l'arrêt demandé. `onFound` est appelé depuis les threads du parcours, un appel
    // à la fois. Rend faux si le parcours a été interrompu.
    bool run (const WalkRequest&, const std::function<void (FoundFile)>& onFound, std::stop_token);
    WalkProgress progress() const; // de n'importe quel thread

    RejectedBinaries rejected; // à fournir avant et à reprendre après

private:
    struct Job { std::filesystem::path folder; double weight; int depth; };
    struct Crew;

    void work (Crew&, std::stop_token);
    void readFolder (Crew&, const Job&, std::vector<Job>& next, std::stop_token);
    void announce (const std::filesystem::path&);

    std::atomic<std::size_t> folders { 0 }, files { 0 }, found { 0 }, denied { 0 }, brokenLinks { 0 };
    std::atomic<double> fraction { 0.0 };
    std::atomic<std::int64_t> lastAnnounce { 0 };
    mutable std::mutex currentMutex;
    std::filesystem::path current;
};

// Un dossier tel que le parcours le nomme dans ses résultats : liens suivis, noms courts de Windows (« PROGRA~1 ») développés.
std::filesystem::path realFolder (const std::filesystem::path&);

// Racines à parcourir pour tout l'ordinateur : disques internes et externes, sans lecteurs réseau ni disques optiques.
std::vector<std::filesystem::path> computerRoots();

// Linux : points de montage qui ne sont pas des disques de la machine (réseau, téléphone, système). Le parcours de tout
// l'ordinateur n'y descend pas. `mounts` : contenu de /proc/self/mounts.
std::unordered_set<std::string> foreignMounts (std::string_view mounts);
} // namespace c1202::scan
