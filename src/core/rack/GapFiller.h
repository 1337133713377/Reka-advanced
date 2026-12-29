// Bouche le trou quand un plugin est en retard : on prolonge ce qu'il jouait, comme le fait un appel téléphonique quand
// un paquet se perd. Le signal d'origine n'a ni le timbre ni le niveau de l'effet (pensez à un gate ou à un correcteur de
// voix) : y passer un instant s'entend comme un clic. La répétition, elle, ne s'entend pas si elle tombe sur la même
// phase de l'onde, ce que cherche start(). Au-delà de quelques dizaines de millisecondes elle bourdonnerait : elle
// cède alors la place, en fondu, au signal de remplacement donné par l'appelant.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace c1202
{
class GapFiller
{
public:
    using Ring = std::array<std::vector<float>, 2>; // taille : une puissance de deux

    void prepare (double sampleRate)
    {
        const auto samples = [sampleRate] (double ms) { return std::max (1, (int) std::lround (sampleRate * ms / 1000.0)); };
        shortest = samples (10.0);
        longest  = samples (25.0);
        compared = samples (6.0);
        seam     = samples (4.0);
        holdFor  = samples (45.0);
        fadeFor  = samples (35.0);
        stride   = std::max (1, (int) std::lround (sampleRate / 12000.0));
        for (auto& side : loop)
            side.assign ((size_t) longest, 0.0f);
        clear();
    }

    static int reach (double sampleRate) noexcept { return (int) std::ceil (sampleRate * 0.032) + 8; } // ce que start() relit au plus

    void clear() noexcept { length = 0; }

    // `edge` : position qui suit le dernier échantillon joué. `oldest` : rien à lire avant.
    void start (const Ring& ring, std::int64_t edge, std::int64_t oldest) noexcept
    {
        position = age = 0;
        length = 0;
        const int most = (int) std::min<std::int64_t> (longest, edge - oldest - compared);
        if (most < shortest)
            return; // trop peu de matière : l'appelant fournit tout
        length = bestPeriod (ring, edge, most);

        const std::size_t mask = ring[0].size() - 1;
        const auto at = [&] (std::size_t ch, std::int64_t p) { return ring[ch][(std::size_t) p & mask]; };
        for (std::size_t ch = 0; ch < 2; ++ch)
        {
            for (int i = 0; i < length; ++i)
                loop[ch][(std::size_t) i] = at (ch, edge - length + i);
            // La fin de la boucle glisse vers ce qui précédait son début : les tours suivants s'enchaînent sans raccord.
            for (int i = 0; i < seam; ++i)
            {
                const float mix = (float) (i + 1) / (float) seam;
                auto& x = loop[ch][(std::size_t) (length - seam + i)];
                x += (at (ch, edge - length - seam + i) - x) * mix;
            }
            offset[ch] = at (ch, edge - 1) - at (ch, edge - length - 1); // premier raccord : l'écart se résorbe
            loudest[ch] = std::abs (at (ch, edge - 1));
            for (int i = 0; i < length; ++i)
                loudest[ch] = std::max (loudest[ch], std::abs (loop[ch][(std::size_t) i]));
            loudest[ch] *= 1.02f; // un peu de jeu, pour ne pas raboter une onde bien raccordée
        }
    }

    // L'échantillon suivant. `instead` : le signal de remplacement au même instant.
    std::array<float, 2> next (const std::array<float, 2>& instead) noexcept
    {
        if (length == 0)
            return instead;
        const float away = std::clamp ((float) (age - holdFor) / (float) fadeFor, 0.0f, 1.0f);
        const float fall = age < seam ? 1.0f - (float) (age + 1) / (float) seam : 0.0f;
        std::array<float, 2> out;
        for (std::size_t ch = 0; ch < 2; ++ch)
        {
            // Pris en plein fondu, le raccord s'ajouterait à une onde qui monte : jamais plus fort que ce qu'on répète.
            const float again = std::clamp (loop[ch][(std::size_t) position] + offset[ch] * fall, -loudest[ch], loudest[ch]);
            out[ch] = again + (instead[ch] - again) * away;
        }
        position = position + 1 == length ? 0 : position + 1;
        age = std::min (age + 1, holdFor + fadeFor);
        return out;
    }

private:
    // La longueur qui fait se superposer au mieux la fin de l'onde avec son passé. Dégrossie, puis affinée.
    int bestPeriod (const Ring& ring, std::int64_t edge, int most) const noexcept
    {
        const std::size_t mask = ring[0].size() - 1;
        const auto likeness = [&] (int lag, int step)
        {
            float product = 0.0f, energy = 1.0e-9f;
            for (const auto& side : ring)
                for (int i = 1; i <= compared; i += step)
                {
                    const float now = side[(std::size_t) (edge - i) & mask], past = side[(std::size_t) (edge - lag - i) & mask];
                    product += now * past;
                    energy  += past * past;
                }
            return product / std::sqrt (energy);
        };
        const auto search = [&] (int from, int to, int step, int fallback)
        {
            int best = fallback;
            float highest = -1.0e30f;
            for (int lag = from; lag <= to; lag += step)
                if (const float l = likeness (lag, step); l > highest)
                {
                    highest = l;
                    best  = lag;
                }
            return best;
        };
        const int rough = search (shortest, most, stride, shortest);
        return search (std::max (shortest, rough - stride), std::min (most, rough + stride), 1, rough);
    }

    Ring loop;
    std::array<float, 2> offset {}, loudest {};
    int shortest = 1, longest = 1, compared = 1, seam = 1, holdFor = 1, fadeFor = 1, stride = 1;
    int length = 0, position = 0, age = 0; // length nul : rien à répéter
};
} // namespace c1202
