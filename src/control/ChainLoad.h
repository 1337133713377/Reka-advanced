// Charger des chaînes d'effets entières dans la console, et savoir revenir en arrière.
#pragma once

#include "ConsoleController.h"

namespace c1202
{
using RackChain = std::pair<RackId, RackState>;

// `replace` : la chaîne prend la place des effets de la voie, avant et après son fader. Sinon elle s'ajoute à la suite.
// Deux chaînes destinées au même rack se suivent. Rend les racks tels qu'ils étaient, pour restoreRacks().
std::vector<RackChain> loadChains (ConsoleController&, std::vector<RackChain>, bool replace);
void restoreRacks (ConsoleController&, std::vector<RackChain>);

// Le rack de la voie que nourrit cette entrée du moteur audio.
std::optional<RackId> rackOfStrip (const ConsoleState&, int strip);
} // namespace c1202
