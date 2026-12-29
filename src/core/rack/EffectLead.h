// L'avance donnée aux plugins, la même pour toute la console.
//
// La changer déplace toutes les voies dans le temps, même celles sans plugin : pendant que le son joue, cela s'entend. Elle
// ne bouge donc qu'au démarrage, pendant un silence, ou d'un seul coup si les retards s'enchaînent : un raccord vaut alors
// mieux que dix. Thread audio, sauf wanted().
#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <utility>

namespace c1202
{
class EffectLead
{
public:
    static constexpr int kLongest       = 4096; // 85 ms à 48 kHz ; au-delà, c'est l'effet qui est trop lourd
    static constexpr int kLongestPeriod = 8192; // plus grosse livraison d'un coup que l'on sait couvrir

    void prepare (double sampleRate, int samples) noexcept // traitement suspendu
    {
        rate = sampleRate;
        now  = samples;
        target.store (samples, std::memory_order_relaxed);
        lacking.store (0, std::memory_order_relaxed);
        clock = lastLate = burstStart = 0;
        lates   = 0;
        pressed = false;
    }

    // Au début de chaque bloc. `period` : ce que la carte livre d'un coup. `calm` : rien ne joue. Rend l'avance à suivre.
    int update (int numSamples, int period, bool calm) noexcept
    {
        clock += numSamples;
        want (std::min (period, kLongestPeriod));
        if (const int next = wanted(); next > now && (calm || pressed || clock < seconds (kSettling)))
        {
            now   = next;
            lates = 0;
        }
        pressed = false;
        return now;
    }

    // Un plugin vient de rattraper un retard : `samples` ont manqué malgré l'avance.
    void missed (int samples) noexcept
    {
        if (clock < seconds (1.0))
            return; // un plugin qui démarre est souvent lent une fois, et une seule
        const auto before = std::exchange (lastLate, clock);
        if (clock - burstStart > seconds (10.0))
        {
            burstStart = clock;
            lates      = 0;
        }
        ++lates;
        if (before == 0 || clock - before > seconds (600.0))
            return; // isolé : rattrapé sans rien changer
        const int needed = std::min (now + samples + (int) seconds (kSpare), kLongest);
        want (needed);
        lacking.store (std::max (needed, lacked()), std::memory_order_relaxed);
        pressed = lates >= kPressing;
    }

    int current() const noexcept { return now; }
    // Ce que des retards ont fait demander. Zéro s'il n'y en a pas eu : ce que livre la carte dépend de ses tampons du moment.
    int lacked() const noexcept { return lacking.load (std::memory_order_relaxed); }
    int wanted() const noexcept { return target.load (std::memory_order_relaxed); } // tout thread

private:
    static constexpr double kSettling = 2.0; // de quoi voir ce que la carte livre d'un coup
    static constexpr double kSpare    = 0.010; // en plus de ce qui a manqué : le prochain retard sera peut-être plus long
    static constexpr int kPressing    = 3; // retards en dix secondes

    std::int64_t seconds (double s) const noexcept { return (std::int64_t) (s * rate); }
    void want (int samples) noexcept
    {
        if (samples > wanted())
            target.store (samples, std::memory_order_relaxed);
    }

    double rate = 48000.0;
    int now = 0, lates = 0;
    std::atomic<int> target { 0 }, lacking { 0 };
    std::int64_t clock = 0, lastLate = 0, burstStart = 0;
    bool pressed = false;
};
} // namespace c1202
