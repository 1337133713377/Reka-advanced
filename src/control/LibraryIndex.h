// La bibliothèque montrée à l'utilisateur : plugins VST2 et VST3, scènes et sauvegardes .reka, chaînes .rekafx, dans une seule
// liste. La recherche porte sur le nom, l'éditeur, le dossier et les effets contenus, sans accents ni majuscules ; les
// textes sont préparés une fois pour toutes, une frappe ne coûte donc qu'un parcours.
#pragma once

#include "core/scan/ScanFilter.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace c1202
{
struct LibraryItem
{
    enum class Status
    {
        ready,
        pending,     // trouvé, pas encore vérifié
        unsupported, // VST2, dans une version compilée sans lui
        blocked      // abîmé, incomplet, ou qui a planté pendant l'analyse
    };

    scan::FileKind kind = scan::FileKind::vst3;
    Status status = Status::ready;
    std::string name, maker, version;
    std::string path;                  // du fichier, en UTF-8
    std::int64_t modified = 0;         // millisecondes depuis 1970, 0 si inconnue
    std::string note;                  // ce qu'il faut savoir : pourquoi il est bloqué, ce qui manque
    std::vector<std::string> contents; // effets d'une chaîne, dans l'ordre
    std::string id;                    // du plugin, quand un fichier en contient plusieurs
    bool scene = false;                // .reka enregistré par REKA Advanced : toute la console

    bool isChain() const noexcept { return kind == scan::FileKind::reka || kind == scan::FileKind::rekafx; }
};

const char* kindName (scan::FileKind); // « VST3 », « .rekafx »...

struct LibraryQuery
{
    enum class Sort { name, kind, maker, folder, modified };

    std::string text;   // tous les mots doivent s'y trouver
    std::string folder; // vide : partout ; sinon ce dossier et ses sous-dossiers
    std::array<bool, scan::kNumKinds> kinds { true, true, true, true };
    Sort sort = Sort::name;
    bool descending = false;

    bool operator== (const LibraryQuery&) const = default;
};

class LibraryIndex
{
public:
    void assign (std::vector<LibraryItem>);
    const std::vector<LibraryItem>& items() const noexcept { return list; }

    std::vector<int> find (const LibraryQuery&) const;                        // positions dans items()
    std::array<int, scan::kNumKinds> counts (const LibraryQuery&) const;      // par type, sans tenir compte des types choisis
    std::vector<std::string> folders() const;                                 // qui contiennent quelque chose, triés

private:
    struct Prepared { std::string name, maker, folder, all; };
    bool matches (std::size_t item, const std::vector<std::string>& words, const std::string& folder) const;

    std::vector<LibraryItem> list;
    std::vector<Prepared> prepared; // même ordre
};

std::string folderOf (const std::string& path); // tout ce qui précède le dernier séparateur
// Ordre naturel : « Piste 2 » avant « Piste 10 ». Textes déjà passés par foldText.
int compareNatural (const std::string& a, const std::string& b);
} // namespace c1202
