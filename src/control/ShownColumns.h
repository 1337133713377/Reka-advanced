// Ce que le Voicemeeter ouvert n'a pas. Banana a trois entrées de moins que Potato : 4, 5 et VAIO 3. Leurs voies sont
// cachées ; elles existent toujours dans la scène, et les platines comme le studio peuvent y jouer.
#pragma once

#include "ConsoleController.h"
#include "DjController.h"
#include "StudioController.h"

namespace c1202
{
bool isInternalStrip (const ConsoleController&, int strip); // entrée absente de ce moteur
bool isInternalRack (const ConsoleController&, RackId);     // rack d'une voie qui n'a que cette entrée-là

// Les colonnes à montrer : les voies, puis le retour USB. Une colonne absente du moteur revient tant qu'elle agit sur le
// son : une platine ou une piste du studio y joue, ou elle est en solo ou en écoute.
using ShownColumns = std::array<bool, (size_t) kNumDestinations>;
inline constexpr ShownColumns kAllColumns = [] { ShownColumns all {}; for (auto& shown : all) shown = true; return all; }();
ShownColumns columnsToShow (const ConsoleController&, const StudioController&, const DjController&);
} // namespace c1202
