// Chaîne de slots en série et/ou en parallèle, modifiable pendant que l'audio tourne.
//
// Un slot marqué « parallel » rejoint l'étage du slot précédent. Exemple :
//     [A] [B] [C parallel] [D]   =>   A ─► (B + C) / 2 ─► D
//
// Un rack qui contient un plugin travaille sur son propre thread (RackWorker), avec une marge : son résultat n'est
// attendu qu'un peu plus tard. Un plugin en retard ne retient donc jamais le son. S'il dépasse la marge, on prolonge ce
// qu'il jouait (GapFiller). La marge est celle que donne la console (EffectLead) ; le rack ne la change jamais de lui-même.
// Elle compte dans latencySamples() : les autres voies restent alignées.
#pragma once

#include "EffectLead.h"
#include "GapFiller.h"
#include "RackSlot.h"
#include "RackWorker.h"
#include "core/util/RealtimeSwap.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <chrono>
#include <memory>
#include <utility>
#include <vector>

namespace c1202
{
class Rack
{
public:

    Rack() = default;
    ~Rack() { worker.reset(); } // avant les chaînes qu'il utilise

    struct Entry
    {
        std::shared_ptr<RackSlot> slot;
        bool parallel = false;
    };

    // --- Thread de messages ---
    void setEntries (std::vector<Entry> entries); // remplace la chaîne sans interrompre l'audio
    void prepare (double sampleRate, int maxBlockSize, int leastMargin = 0); // traitement suspendu
    void setBypass (bool b) noexcept { bypassed.store (b); }
    // Faux : les plugins sont calculés dans le moteur audio, sans marge ni protection.
    void setProtected (bool);
    // Faux pour un bus d'effets : pendant un retard, on se tait, le signal d'origine doublerait le son direct.
    void setDryWhenLate (bool b) noexcept { dryWhenLate = b; } // avant le démarrage
    // À appeler périodiquement : libère les anciennes chaînes et suit les changements de latence.
    void service();
    // Attend que les plugins aient rendu tous les blocs confiés. Le moteur audio ne doit plus rien envoyer.
    void waitUntilIdle() const { if (worker != nullptr) worker->waitUntilIdle(); }

    // --- Tout thread ---
    int latencySamples() const noexcept { return std::min (latency.load (std::memory_order_relaxed) + marginSamples(), kMaxCompensatedLatency); }
    int marginSamples() const noexcept { return offloaded.load (std::memory_order_relaxed) ? margin.load (std::memory_order_relaxed) : 0; }
    std::uint32_t lateCount() const noexcept { return lates.load (std::memory_order_relaxed); } // retards rattrapés
    int lastMissed() const noexcept { return lastGap.load (std::memory_order_relaxed); }         // ce qui a manqué au dernier
    // Pour le journal du son : raccords faits par le rack lui-même, et plus petite avance qu'il restait (négative : jamais mesurée).
    std::uint32_t joinCount() const noexcept { return joins.load (std::memory_order_relaxed); }
    int leastSpare() const noexcept { return spare.load (std::memory_order_relaxed); }
    float cpuLoad() const noexcept { return load.load (std::memory_order_relaxed); }

    bool isEmpty() const noexcept { return empty.load (std::memory_order_relaxed); }

    // --- Thread audio ---
    // Une chaîne modifiée remplace l'ancienne au creux d'un fondu de quelques millisecondes : sans lui, ajouter ou
    // retirer un effet claquerait. À appeler en début de bloc quand on a besoin de liveLatency() avant process().
    // `lead` : marge à suivre, ou zéro pour garder la sienne. `patience` : jusqu'à quand attendre un résultat presque prêt.
    using Clock = std::chrono::steady_clock;
    void beginBlock (int numSamples, int lead = 0, Clock::time_point patience = {}) noexcept;
    // Latence de la chaîne qui traite vraiment ce bloc : latencySamples() annonce déjà la suivante.
    int liveLatency() const noexcept;
    bool isIdle() const noexcept; // rien à traiter : ni effet, ni changement en cours
    // Renvoie false si la chaîne est vide (aucune latence ; signal inchangé, sauf fondu en cours).
    bool process (float* const* stereo, int numSamples) noexcept;
    // Échantillons qui ont manqué, si un retard vient d'être rattrapé. Zéro sinon.
    int takeMissed() noexcept { return std::exchange (justMissed, 0); }

private:
    struct Branch
    {
        std::shared_ptr<RackSlot> slot;
        int alignment = 0; // retard ajouté pour égaler la branche la plus lente de l'étage
        std::array<dsp::DelayLine, 2> delay;
        std::array<std::vector<float>, 2> buffer;
    };
    struct Stage { std::vector<Branch> branches; };
    // Échanges avec le thread du rack. Les positions sont comptées en échantillons depuis le début.
    struct Exchange
    {
        std::array<std::vector<float>, 2> in, out, work;
        std::size_t mask = 0;
        double rate = 48000.0;
        std::atomic<std::int64_t> done { 0 };  // traités par le thread du rack
        std::atomic<int> jobs { 0 };           // blocs confiés et pas encore rendus
        // Thread audio.
        std::int64_t pushed = 0, validFrom = 0; // avant validFrom, `out` date d'avant une interruption
        std::int64_t nextFrom = 0;              // suite attendue de ce qui vient d'être joué
        bool stalled = false;                   // file pleine : on attend que le thread se soit remis à jour
        int margin = 0, missed = 0;             // missed : échantillons remplacés pendant le retard en cours
        dsp::Smoothed trust;                    // 1 : le rendu des effets ; 0 : le signal de remplacement
        GapFiller filler;
        std::array<float, 2> last {}, lastFill {};
        std::array<float, 2> step {};           // écart à résorber quand un retard en interrompt un autre
        float wetPower = 0.0f, dryPower = 0.0f;
    };
    struct Plan
    {
        std::vector<Stage> stages;
        std::unique_ptr<Exchange> exchange; // nul : traité dans le moteur audio
        int chainLatency = 0;
        bool busy() const noexcept { return exchange != nullptr && exchange->jobs.load (std::memory_order_acquire) != 0; }
        int latency() const noexcept { return std::min (chainLatency + (exchange != nullptr ? exchange->margin : 0), kMaxCompensatedLatency); }
        // Bypass du rack : signal d'origine retardé d'autant, pour garder l'alignement.
        std::array<dsp::DelayLine, 2> dryDelay;
        std::array<std::vector<float>, 2> dry;
        std::array<std::vector<float>, 2> input;
        std::vector<float> fade;
    };

    std::unique_ptr<Plan> buildPlan() const;
    void publishPlan();
    int computeLatency() const noexcept;
    void processPlan (Plan&, float* const* stereo, int numSamples) noexcept;
    void processStages (Plan&, float* const* stereo, int numSamples) noexcept;
    void processExchange (Plan&, float* const* stereo, int numSamples) noexcept;
    void coverGap (Plan&, float* const* stereo, int numSamples, bool ready, std::int64_t from, std::int64_t done) noexcept;
    void noteMissed (Exchange&) noexcept;
    std::int64_t awaitResult (Exchange&, std::int64_t needed) const noexcept;
    void noteHopeless() noexcept;
    void processJob (Plan&, int numSamples) noexcept;
    static void runJob (void* rack, const RackWorker::Job&) noexcept;

    std::vector<Entry> chain; // thread de messages
    double rate = 0.0;
    int maxBlock = 0;
    bool protect = true, dryWhenLate = true;
    std::unique_ptr<RackWorker> worker; // créé avec le premier plugin

    RealtimeSwap<Plan> plan;
    std::atomic<bool> bypassed { false }, empty { true };
    std::atomic<int> latency { 0 }; // des effets seuls, sans la marge
    std::atomic<bool> offloaded { false };
    std::atomic<int> margin { 0 }, lastGap { 0 };
    std::atomic<std::uint32_t> lates { 0 }, joins { 0 };
    std::atomic<int> spare { -1 };
    std::atomic<float> load { 0.0f };
    dsp::Smoothed active, change; // change : 1 en temps normal, 0 à l'instant où la chaîne est remplacée
    bool begun = false, swapNow = false;
    Clock::time_point patienceEnd {}; // thread audio, comme la suite
    int justMissed = 0;
    std::int64_t played = 0;    // horloge en échantillons
    std::int64_t vainSince = 0; // retards que la marge, au plus long, ne couvre toujours pas
    int vain = 0;
    std::atomic<bool> tooHeavy { false };
    float decay = 0.0f;
    float workerLoad = 0.0f, overloaded = 0.0f; // thread du rack
};
} // namespace c1202
