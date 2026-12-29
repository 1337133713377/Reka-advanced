// Dit si un craquement naît dans un effet, ou s'il arrivait déjà avec le son. Sert au journal du son, et ne touche à rien.
//
// Un craquement est une cassure de l'onde : sa courbure saute d'un coup bien au-delà de ce qu'elle était juste avant. Une
// consonne ou une batterie le font aussi : on ne retient donc que les cassures absentes de l'entrée au même instant.
#pragma once

#include <algorithm>
#include <cmath>
#include <utility>

namespace c1202::dsp
{
class ClickDetector
{
public:
    // `floor` : courbure en dessous de laquelle rien ne s'entend.
    void prepare (double sampleRate, float quietest) noexcept
    {
        floor = quietest;
        slow  = 1.0f - (float) std::exp (-1.0 / (0.004 * sampleRate));
        quiet = (int) (0.020 * sampleRate);
        x1 = x2 = energy = 0.0f;
        rest = quiet; // les premiers échantillons sortent du silence
    }

    bool next (float x) noexcept
    {
        const float bend = std::abs (x - 2.0f * x1 + x2);
        x2 = std::exchange (x1, x);
        const bool click = rest == 0 && bend > floor && bend * bend > kSudden * energy;
        energy += (bend * bend - energy) * slow;
        rest = click ? quiet : std::max (0, rest - 1);
        return click;
    }

private:
    static constexpr float kSudden = 100.0f; // dix fois la courbure habituelle
    float floor = 0.0f, slow = 0.0f, x1 = 0.0f, x2 = 0.0f, energy = 0.0f;
    int quiet = 0, rest = 0;
};

class ClickWatch
{
public:
    void prepare (double sampleRate) noexcept
    {
        for (auto& d : before)
            d.prepare (sampleRate, 0.0005f); // plus sensible à l'entrée : dans le doute, l'effet n'y est pour rien
        for (auto& d : after)
            d.prepare (sampleRate, 0.01f);
        window  = (int) (0.010 * sampleRate);
        memory  = (int) (0.060 * sampleRate); // un effet Haas ou un court délai rend plus tard, sans l'annoncer, ce qui est entré
        sinceIn = memory;
        waiting = 0;
    }

    struct Found { int arriving = 0, born = 0; };

    // `in` et `out` alignés l'un sur l'autre.
    Found process (const float* const* in, const float* const* out, int numSamples) noexcept
    {
        Found found;
        for (int i = 0; i < numSamples; ++i)
        {
            const bool came = before[0].next (in[0][i]) | before[1].next (in[1][i]);
            const bool left = after[0].next (out[0][i]) | after[1].next (out[1][i]);
            sinceIn = came ? 0 : std::min (sinceIn + 1, memory);
            if (came)
                waiting = 0;
            if (left && sinceIn < memory)
                ++found.arriving;
            else if (left && waiting == 0)
                waiting = window;
            else if (waiting > 0 && --waiting == 0)
                ++found.born;
        }
        return found;
    }

private:
    ClickDetector before[2], after[2];
    int window = 480, memory = 2880, sinceIn = 0, waiting = 0; // waiting : cassure sortie, dont l'entrée peut encore donner la cause
};
} // namespace c1202::dsp
