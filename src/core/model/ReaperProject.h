// Les effets d'un projet REAPER (.rpp), que REKA joint à ses sauvegardes : leur ordre, leur bypass et leurs réglages.
// Reprend la conversion de REKA (core/rpp_import.py).
#pragma once

#include "RekaFile.h"

#include <string_view>

namespace c1202::reka
{
struct ReaperTrack
{
    std::string name;
    int channel = -1;          // premier canal d'entrée écouté, -1 si la piste n'écoute rien de précis
    bool enabled = true;       // bouton FX de la piste
    std::vector<Effect> effects;
    int unreadableStates = 0;  // plugins repris avec leurs réglages d'origine
};

bool isReaperProject (std::string_view text);
std::vector<ReaperTrack> readReaperProject (std::string_view text);
} // namespace c1202::reka
