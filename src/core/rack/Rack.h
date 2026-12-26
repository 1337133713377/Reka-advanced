// Chaîne de slots en série et/ou en parallèle, modifiable pendant que l'audio tourne.
//
// Un slot marqué « parallel » rejoint l'étage du slot précédent. Exemple :
//     [A] [B] [C parallel] [D]   =>   A ─► (B + C) / 2 ─► D
#pragma once

#include "RackSlot.h"
#include "core/util/RealtimeSwap.h"

#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace c1202
{
class Rack
{
public:
    struct Entry
    {
        std::shared_ptr<RackSlot> slot;
        bool parallel = false;
    };

    // --- Thread de messages ---
    void setEntries (std::vector<Entry> entries); // remplace la chaîne sans interrompre l'audio
    void prepare (double sampleRate, int maxBlockSize); // traitement suspendu
    void setBypass (bool b) noexcept { bypassed.store (b); }
    // À appeler périodiquement : libère les anciennes chaînes et suit les changements de latence.
    void service();

    // --- Tout thread ---
    int latencySamples() const noexcept { return latency.load (std::memory_order_relaxed); }
    float cpuLoad() const noexcept { return load.load (std::memory_order_relaxed); }

    bool isEmpty() const noexcept { return empty.load (std::memory_order_relaxed); }

    // --- Thread audio ---
    // Une chaîne modifiée remplace l'ancienne au creux d'un fondu de quelques millisecondes : sans lui, ajouter ou
    // retirer un effet claquerait. À appeler en début de bloc quand on a besoin de liveLatency() avant process().
    void beginBlock (int numSamples) noexcept;
    // Latence de la chaîne qui traite vraiment ce bloc : latencySamples() annonce déjà la suivante.
    int liveLatency() const noexcept;
    bool isIdle() const noexcept; // rien à traiter : ni effet, ni changement en cours
    // Renvoie false si la chaîne est vide (aucune latence ; signal inchangé, sauf fondu en cours).
    bool process (float* const* stereo, int numSamples) noexcept;

private:
    struct Branch
    {
        std::shared_ptr<RackSlot> slot;
        int alignment = 0; // retard ajouté pour égaler la branche la plus lente de l'étage
        std::array<dsp::DelayLine, 2> delay;
        std::array<std::vector<float>, 2> buffer;
    };
    struct Stage { std::vector<Branch> branches; };
    struct Plan
    {
        std::vector<Stage> stages;
        int latency = 0;
        // Bypass du rack : signal d'origine retardé d'autant, pour garder l'alignement.
        std::array<dsp::DelayLine, 2> dryDelay;
        std::array<std::vector<float>, 2> dry;
        std::array<std::vector<float>, 2> input;
        std::vector<float> fade;
    };

    std::unique_ptr<Plan> buildPlan() const;
    int computeLatency() const noexcept;
    void processPlan (Plan&, float* const* stereo, int numSamples) noexcept;

    std::vector<Entry> chain; // thread de messages
    double rate = 0.0;
    int maxBlock = 0;

    RealtimeSwap<Plan> plan;
    std::atomic<bool> bypassed { false }, empty { true };
    std::atomic<int> latency { 0 };
    std::atomic<float> load { 0.0f };
    dsp::Smoothed active, change; // change : 1 en temps normal, 0 à l'instant où la chaîne est remplacée
    bool begun = false, swapNow = false;
};
} // namespace c1202
