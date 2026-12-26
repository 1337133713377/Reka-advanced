// Ouvre les .reka, les .rekafx (des archives zip) et les .rpp de REAPER (du texte), et écrit les scènes. Leur contenu est
// l'affaire de core/model/RekaFile.h.
#pragma once

#include "core/model/RekaFile.h"

#include <juce_core/juce_core.h>

namespace c1202
{
// De n'importe quel thread.
reka::LoadResult loadRekaFile (const juce::File&);

// Une scène : .reka, ou le JSON des premières versions.
scene::LoadResult loadSceneFile (const juce::File&);
// Remplace le fichier d'un coup, une fois complet. `version` : celle de l'application. Vide si tout s'est bien passé.
juce::String saveSceneFile (const juce::File&, const ConsoleState&, const std::string& version);
} // namespace c1202
