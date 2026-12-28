// Décide quand il faut agir : le son décroche plusieurs fois de suite, ou revient sans cesse, et pas seulement au démarrage.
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
    static constexpr int kManyMore = 8;              // … ou moins serrés, mais qui ne s'arrêtent pas
    static constexpr double kLongSeconds = 300.0;
    static constexpr double kWarmUpSeconds = 10.0;   // le moteur démarre, les plugins se chargent : c'est normal
    static constexpr double kQuietSeconds  = 600.0;  // après une proposition, on n'insiste pas

    // À appeler régulièrement, avec le compteur du moteur et l'heure. Rend vrai quand il faut agir ; `quiet` : temps
    // laissé ensuite avant de le redemander.
    bool update (bool running, std::uint32_t dropouts, double now, double quiet = kQuietSeconds)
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
        while (! recent.empty() && now - recent.front().when > kLongSeconds)
            recent.pop_front();
        std::uint32_t total = 0, close = 0;
        for (const auto& r : recent)
        {
            total += r.count;
            close += now - r.when <= kWithinSeconds ? r.count : 0;
        }
        if (close < (std::uint32_t) kMany && total < (std::uint32_t) kManyMore)
            return false;
        recent.clear();
        quietUntil = now + quiet;
        return true;
    }

private:
    struct Burst { double when; std::uint32_t count; };
    std::deque<Burst> recent;
    std::uint32_t last = 0;
    double started = -1.0, quietUntil = 0.0;
};
} // namespace c1202
