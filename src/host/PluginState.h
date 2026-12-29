// Les réglages d'un plugin, d'un hôte à l'autre. La scène garde ceux de JUCE, lisibles sur tous les systèmes et par toutes
// les versions ; l'hôte de REKA et les fichiers .reka ont les leurs :
//   RK31 : VST3, l'état du composant puis celui du contrôleur, chacun précédé de sa taille ;
//   RKC2 : VST2, le bloc de données du plugin ;
//   RKP2 : VST2, le numéro du programme puis la valeur de chaque paramètre.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace c1202
{
// Vide si `state` n'est d'aucun de ces formats.
std::string sceneStateOf (std::string_view state, int vst2Uid);
// Rien si la scène garde autre chose que ce que JUCE écrit.
std::optional<std::vector<std::uint8_t>> rekaStateOf (const std::string& sceneState);
} // namespace c1202
