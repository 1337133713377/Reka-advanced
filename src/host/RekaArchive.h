// Ouvre un fichier .reka ou .rekafx : une archive zip, dont core/model/RekaFile.h lit le contenu.
#pragma once

#include "core/model/RekaFile.h"

#include <juce_core/juce_core.h>

namespace c1202
{
reka::LoadResult loadRekaFile (const juce::File&); // de n'importe quel thread
} // namespace c1202
