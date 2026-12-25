#pragma once

#include <juce_core/juce_core.h>

namespace c1202
{
// Le fichier de ce programme, tel qu'il a été lancé : la réponse ne change pas si une mise à jour le renomme.
// À demander une première fois au lancement.
inline juce::File runningProgram()
{
   #if JUCE_LINUX
    // JUCE part du nom tapé dans le terminal : lancé par « RekaAdvanced », il le chercherait dans le dossier courant.
    static const juce::File file = juce::File ("/proc/self/exe").getLinkedTarget();
   #else
    static const juce::File file = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
   #endif
    return file;
}
} // namespace c1202
