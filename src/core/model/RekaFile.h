// Fichiers .reka et .rekafx. Ce sont des archives zip, de trois sortes, que leur manifest.json distingue :
//
//   sauvegarde de REKA (.reka)          toute sa configuration
//   chaîne de REKA (.rekafx)            les effets d'une seule entrée
//   scène de REKA Advanced (.reka)      toute la console : ce qu'enregistre Ctrl+S
//
// Des fichiers de REKA, seules les chaînes d'effets sont lues : l'ordre des plugins, leur bypass et leurs réglages,
// quel que soit le moteur qui les a enregistrés (REKA, REAPER ou Equalizer APO). Mêmes règles que REKA à la lecture
// (core/backup.py et core/chain_file.py) : tailles limitées, types vérifiés, une valeur fausse est ignorée.
//
// Un projet REAPER (.rpp), qui est un texte, donne le même document : les VST de chaque piste, et rien d'autre.
#pragma once

#include "SceneSerializer.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace c1202::reka
{
inline constexpr int kFormatVersion = 1;
inline constexpr std::size_t kMaxEffects = 32, kMaxStrips = 16, kMaxTracks = 256;

struct Effect
{
    std::string kind;          // « VST3 », « VST2 », ou ce que seul REAPER sait charger : « JS », « CLAP »...
    std::string name, vendor;
    std::string file;          // nom de fichier du plugin, sans dossier
    std::string uid;           // VST3 : classe en hexadécimal ; VST2 : nombre décimal
    std::string state;         // réglages au format du moteur de REKA, en base64 ; vide : réglages d'origine
    std::string alias;         // surnom donné dans REKA
    bool enabled = true;
    bool instrument = false;

    bool isPlugin() const { return ! instrument && (kind == "VST3" || kind == "VST2"); }
    const std::string& label() const { return alias.empty() ? name : alias; }
    bool operator== (const Effect&) const = default;
};

struct Strip
{
    std::string name;
    int strip = kUnassigned;   // entrée de Voicemeeter, numérotée comme dans la console ; aucune pour un .rekafx
    bool enabled = true;
    std::vector<Effect> effects;
    bool isMaster = false;     // piste master d'un projet REAPER

    bool operator== (const Strip&) const = default;
};

struct Document
{
    bool isBackup = false;     // plusieurs entrées (.reka, .rpp), sinon une seule chaîne (.rekafx)
    bool isProject = false;    // .rpp de REAPER
    bool isScene = false;      // .reka de REKA Advanced : s'ouvre d'un bloc, avec readScene()
    std::string name;
    std::string version;       // de REKA, ou de REKA Advanced pour une scène
    std::string created;       // « 2026-12-22T18:04:11+01:00 »
    std::string host;          // moteur d'effets d'origine : reka, reaper, flstudio, apo
    std::vector<Strip> strips;
    std::vector<std::string> notes; // ce qui n'a pas pu être repris

    int numEffects() const;
};

struct LoadResult
{
    std::optional<Document> document;
    std::string error; // vide si le chargement a réussi

    explicit operator bool() const noexcept { return document.has_value(); }
};

// Lit un fichier de l'archive, sans dépasser `limit` octets une fois décompressé.
struct Member
{
    enum class Status { ok, missing, tooLarge, damaged };
    Status status = Status::missing;
    std::string data;
};
using ArchiveReader = std::function<Member (const char* name, std::size_t limit)>;

// `fileName` sans extension : le nom à donner si l'archive n'en porte pas.
LoadResult read (const ArchiveReader&, const std::string& fileName);

// Un projet REAPER : une entrée par piste qui porte des VST. Les effets d'autres formats et les instruments n'y sont pas.
LoadResult readProject (std::string_view text, const std::string& fileName);

// Une scène, telle que writeScene() l'a rangée. Refuse les fichiers de REKA, qui n'en contiennent pas.
scene::LoadResult readScene (const ArchiveReader&);
struct NamedData { std::string name, data; };
std::vector<NamedData> writeScene (const ConsoleState&, const std::string& version, const std::string& created); // les fichiers à mettre dans l'archive

// Texte venu d'un fichier, sur une ligne : sans caractère de contrôle ni d'inversion de sens, 200 caractères au plus.
std::string cleanText (std::string_view, std::size_t limit = 200);
// Dernier élément d'un chemin Windows ou Linux. Vide pour « .. ».
std::string fileNameOf (std::string_view path);
} // namespace c1202::reka
