// Ce que l'analyse du disque cherche, et ce qu'elle ne va pas lire. Noms comparés sans tenir compte de la casse.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>

namespace c1202::scan
{
enum class FileKind { vst3, vst2, reka, rekafx, rpp }; // .rpp : projet REAPER
inline constexpr int kNumKinds = 5;

using NameView = std::basic_string_view<std::filesystem::path::value_type>;

// D'après le nom seul. Un .vst3 peut être un dossier ; un .dll (ou .so) n'est un VST2 que si son contenu le confirme.
std::optional<FileKind> kindOf (NameView fileName, bool isFolder);

// Dossiers où l'on ne trouve jamais ni plugin ni chaîne d'effets, mais des centaines de milliers de fichiers.
// Certains (.git, node_modules, corbeille) sont écartés même dans un dossier choisi par l'utilisateur ; les autres
// seulement en parcourant tout l'ordinateur.
bool isSkippedName (NameView folderName, bool wholeComputer);

// Dossiers du système, désignés par leur place : « Windows », « Users/*/AppData/Local/Temp », « usr/share/man »...
// `relativeToDrive` part de la racine du disque, sans barre au début.
inline constexpr int kDeepestSkippedPath = 5;
bool isSkippedPath (const std::filesystem::path& relativeToDrive);

// Le parcours de tout l'ordinateur n'arriverait jamais à ce dossier : lui ou l'un de ses parents est écarté.
bool isLeftAside (const std::filesystem::path& folder);
} // namespace c1202::scan
