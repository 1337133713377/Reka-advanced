// Ce que dit l'en-tête d'un .dll, d'un .so ou d'un .vst3, sans jamais l'exécuter. Quelques lectures suffisent pour
// écarter les milliers de bibliothèques qui ne sont pas des plugins, et pour expliquer celles qui ne se chargeront pas.
#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace c1202::scan
{
struct PluginBinary
{
    enum class System { windows, linux };
    enum class Machine { x64, x86, arm64, other };

    System system = System::windows;
    Machine machine = Machine::other;
    bool vst2 = false, vst3 = false; // points d'entrée exportés

    bool runsHere() const noexcept; // système et processeur de ce programme
};

// Vide si ce n'est pas un programme lisible : autre chose, tronqué, abîmé, ou interdit d'accès.
std::optional<PluginBinary> readPluginBinary (const std::filesystem::path&);

// Pourquoi ce .vst3, fichier ou dossier, ne peut pas marcher ici. Vide s'il mérite d'être essayé.
std::string vst3Problem (const std::filesystem::path&);
std::string vst2Problem (const std::filesystem::path&); // de même pour un .dll ou un .so
} // namespace c1202::scan
