// Les effets d'un projet REAPER (.rpp), ouvert seul ou joint à une sauvegarde de REKA : ordre, bypass et réglages.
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
    bool isMaster = false;     // la piste master, toujours la dernière, présente si elle a des effets
    std::vector<Effect> effects;
    int unreadableStates = 0;  // plugins repris avec leurs réglages d'origine
};

bool isReaperProject (std::string_view text);
std::vector<ReaperTrack> readReaperProject (std::string_view text);
} // namespace c1202::reka
