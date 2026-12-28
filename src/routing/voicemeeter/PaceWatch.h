// Suit l'arrivée des blocs. L'API de Voicemeeter n'annonce ni les décrochages, ni la façon dont la carte son les livre.
//
// Un décrochage se trahit par trois signes :
//  - la console a mis plus de temps que le bloc n'en dure ;
//  - un bloc s'est fait attendre bien au-delà de l'habitude de cette carte ;
//  - des échantillons manquent : l'heure avance, pas le son. Un seul bloc perdu se voit ainsi, sans confondre avec un
//    bloc en retard, puisque celui-ci est suivi d'un bloc en avance.
//
// Certaines cartes livrent plusieurs blocs d'affilée, puis plus rien. Ce n'est pas un décrochage, mais les plugins ont
// besoin d'autant d'avance : burst() dit combien.
#pragma once

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <utility>

namespace c1202
{
class PaceWatch
{
public:
    using Clock   = std::chrono::steady_clock;
    using Seconds = std::chrono::duration<double>;

    // Le moteur a été relancé : l'écart avec le bloc précédent ne veut rien dire.
    void restart() noexcept
    {
        started = false;
        arrival = previousSpread = 0.0;
    }

    // Ce qui arrive d'un coup, en échantillons : un bloc, ou plusieurs. Ne diminue pas tant que le moteur tourne.
    int burst (int numSamples) const noexcept
    {
        const int extra = (int) std::ceil (std::max (0.0, arrival - kUsualJitter) * rate / std::max (1, numSamples));
        return numSamples * (1 + std::min (extra, 64));
    }

    // Au début de chaque bloc. `work` : temps passé sur le bloc précédent. Rend vrai si le son a décroché.
    bool blockStarts (Clock::time_point now, int numSamples, double sampleRate, Clock::duration work) noexcept
    {
        const double length = numSamples / std::max (1.0, sampleRate), before = std::exchange (previousLength, length);
        const double gap    = Seconds (now - std::exchange (previousStart, now)).count();
        if (! started || gap > kPause || sampleRate != rate)
        {
            started = true;
            rate    = sampleRate;
            origin  = now;
            played  = length;
            openWindow (0.0);
            known  = false;
            latest = highest = 0.0;
            return false;
        }
        // Retard du son sur l'heure. Son minimum, sur une demi-seconde, efface l'irrégularité des blocs ; son maximum dit
        // jusqu'où cette carte fait attendre d'ordinaire.
        const double at = Seconds (now - origin).count(), behind = at - played;
        const bool stalled = Seconds (work).count() > before || behind > std::max (latest, highest) + before + kDriverJitter;
        played += length;
        if (stalled) // déjà compté : le retard qui en résulte ne doit pas l'être une seconde fois
        {
            known = windowIsWhole = false;
            highest = behind;
        }
        if (at >= windowEnd)
        {
            const bool lost = known && lowest - reference > std::max (0.75 * length, kSmallestLoss);
            reference = lowest;
            known     = windowIsWhole;
            // Deux fois de suite : une habitude, et non un accident.
            const double spread = windowIsWhole ? highest - lowest : 0.0;
            arrival = std::max (arrival, std::min (spread, std::exchange (previousSpread, spread)));
            latest  = highest;
            openWindow (at);
            windowIsWhole = ! stalled;
            lowest = highest = behind;
            return stalled || lost;
        }
        windowIsWhole = windowIsWhole && ! stalled;
        lowest  = std::min (lowest, behind);
        highest = std::max (highest, behind);
        return stalled;
    }

private:
    static constexpr double kWindow = 0.5, kPause = 2.0, kDriverJitter = 0.010, kSmallestLoss = 0.002, kUsualJitter = 0.002;

    void openWindow (double at) noexcept
    {
        windowEnd     = at + kWindow;
        windowIsWhole = true;
        lowest        = 1.0e9;
    }

    bool started = false, known = false, windowIsWhole = true; // known : `reference` vient d'une fenêtre sans incident
    Clock::time_point previousStart {}, origin {};
    double previousLength = 0.0, rate = 0.0, played = 0.0, windowEnd = 0.0, lowest = 0.0, reference = 0.0;
    double highest = 0.0, latest = 0.0;         // plus long retard habituel, dans cette fenêtre et dans la précédente
    double arrival = 0.0, previousSpread = 0.0; // écart entre le bloc le plus attendu et le plus en avance
};
} // namespace c1202
