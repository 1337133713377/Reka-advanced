// Raccourci Windows (.lnk) : le fichier ou le dossier qu'il désigne. Lu directement, sans le résoudre par le système,
// qui pourrait chercher longtemps un réseau absent ou afficher une fenêtre.
#pragma once

#include <filesystem>
#include <optional>

namespace c1202::scan
{
// Vide si le raccourci est abîmé ou désigne autre chose qu'un fichier (imprimante, page web...).
std::optional<std::filesystem::path> readShortcut (const std::filesystem::path&);
} // namespace c1202::scan
