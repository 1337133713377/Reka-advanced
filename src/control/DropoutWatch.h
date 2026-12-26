// Décide quand proposer de l'aide : le son décroche plusieurs fois de suite, et pas seulement au démarrage.
#pragma once

#include <cstdint>
#include <deque>

namespace c1202
{
class DropoutWatch
{
public:
    static constexpr int kMany = 4;                  // décrochages…
    static constexpr double kWithinSeconds = 30.0;   // …en si peu de temps
    static constexpr double kWarmUpSeconds = 20.0;   // le moteur démarre, les plugins se chargent : c'est normal
    static constexpr double kQuietSeconds  = 600.0;  // après une proposition, on n'insiste pas

    // À appeler régulièrement, avec le compteur du moteur et l'heure. Rend vrai quand il faut proposer.
    bool update (bool running, std::uint32_t dropouts, double now)
    {
        if (! running || dropouts < last) // moteur relancé
        {
            started = -1.0;
            recent.clear();
        }
        if (running && started < 0.0)
        {
            started = now;
            last    = dropouts;
        }
        if (! running)
            return false;
        const auto fresh = dropouts - last;
        last = dropouts;
        if (now - started < kWarmUpSeconds || now < quietUntil)
            return false;
        if (fresh > 0)
            recent.push_back ({ now, fresh });
        while (! recent.empty() && now - recent.front().when > kWithinSeconds)
            recent.pop_front();
        std::uint32_t total = 0;
        for (const auto& r : recent)
            total += r.count;
        if (total < (std::uint32_t) kMany)
            return false;
        recent.clear();
        quietUntil = now + kQuietSeconds;
        return true;
    }

private:
    struct Burst { double when; std::uint32_t count; };
    std::deque<Burst> recent;
    std::uint32_t last = 0;
    double started = -1.0, quietUntil = 0.0;
};
} // namespace c1202
