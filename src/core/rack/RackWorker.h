// Thread qui fait travailler les plugins d'un rack à l'écart du moteur audio.
//
// Un plugin peut prendre du retard à tout moment : calcul lourd, disque, verrou tenu par sa propre fenêtre. Appelé
// depuis le moteur audio, il retarderait tout le son, et ça craquerait. Ici, il a de l'avance (la « marge » du rack),
// et s'il la dépasse, le moteur continue sans lui.
#pragma once

#include "core/util/SpscQueue.h"

#include <atomic>
#include <semaphore>
#include <thread>

namespace c1202
{
class RackWorker
{
public:
    // Un bloc à traiter. L'objet doit exister tant que run() n'a pas fini.
    struct Job
    {
        void* target = nullptr;
        int numSamples = 0;
    };
    using Run = void (*) (void* rack, const Job&) noexcept;

    // --- Thread de messages ---
    RackWorker (void* rack, Run run);
    ~RackWorker(); // termine ce qui est commencé
    static bool isCurrentThread() noexcept; // sur l'un de ces threads, on peut attendre un peu : le son a de l'avance
    void waitUntilIdle() const; // le moteur audio est suspendu : plus rien n'arrive

    // --- Thread audio ---
    bool submit (const Job&) noexcept; // faux si la file est pleine

private:
    void loop() noexcept;

    void* const owner;
    const Run work;
    SpscQueue<Job> jobs { 64 };
    std::atomic<int> unfinished { 0 };
    std::atomic<bool> stopping { false };
    std::counting_semaphore<> wake { 0 };
    std::jthread thread; // en dernier : utilise tout ce qui précède
};
} // namespace c1202
