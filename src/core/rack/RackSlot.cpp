#include "RackSlot.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace c1202
{
RackSlot::RackSlot (std::shared_ptr<IRackEffect> effectToHost) : hosted (std::move (effectToHost)) {}

void RackSlot::prepare (double sampleRate, int maxBlockSize)
{
    const std::scoped_lock lock (inUse);
    rate     = sampleRate;
    maxBlock = maxBlockSize;
    overloadedSamples = 0;
    replaced = false;
    load.store (0.0f);
    longest.store (0.0f);
    warmUp = (int) sampleRate;
    hosted->prepare (sampleRate, maxBlockSize);
    clicks.prepare (sampleRate);
    wet.prepare (sampleRate);
    wet.snap (bypassed.load() ? 0.0f : wetTarget.load());
    for (int ch = 0; ch < 2; ++ch)
    {
        dryDelay[ch].prepare (kMaxCompensatedLatency);
        dry[ch].assign ((size_t) maxBlockSize, 0.0f);
        join[ch].prepare (sampleRate);
        last[ch] = lastDry[ch] = 0.0f;
    }
}

void RackSlot::setBypass (bool shouldBypass) noexcept
{
    bypassed.store (shouldBypass);
    if (! shouldBypass)
        clearFault(); // réactiver un slot vaut acquittement
}

void RackSlot::setWet (float value) noexcept { wetTarget.store (std::clamp (value, 0.0f, 1.0f)); }

int RackSlot::latencySamples() const noexcept
{
    // Un slot en bypass conserve sa latence : la compensation ne bouge pas quand on compare A/B.
    return std::clamp (hosted->latencySamples(), 0, kMaxCompensatedLatency);
}

void RackSlot::process (float* const* stereo, int numSamples) noexcept
{
    // Occupé : l'autre rack est au creux de son fondu, et celui-ci aussi. Ce bloc passe tel quel.
    const std::unique_lock lock (inUse, std::try_to_lock);
    if (! lock.owns_lock() || numSamples > maxBlock)
        return;

    const int latency = latencySamples();
    for (int ch = 0; ch < 2; ++ch)
    {
        std::copy_n (stereo[ch], numSamples, dry[ch].data());
        dryDelay[ch].process (dry[ch].data(), numSamples, latency);
    }

    const bool active = ! bypassed.load (std::memory_order_relaxed) && faultFlag.load (std::memory_order_relaxed) == SlotFault::none;
    wet.setTarget (active ? wetTarget.load (std::memory_order_relaxed) : 0.0f);

    if (! active && ! wet.isSmoothing())
    {
        // Bypass établi : l'effet n'est plus appelé et ne consomme plus rien.
        for (int ch = 0; ch < 2; ++ch)
            std::copy_n (dry[ch].data(), numSamples, stereo[ch]);
        load.store (0.0f, std::memory_order_relaxed);
        settle (stereo, numSamples, false); // le fondu du dry/wet a déjà fait le passage
        return;
    }

    const auto start = std::chrono::steady_clock::now();
    hosted->process (stereo, numSamples);
    measure (std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count(), numSamples);

    // Un seul NaN contaminerait tous les bus en aval, y compris les filtres récursifs.
    bool finite = true;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < numSamples; ++i)
            finite = finite && std::isfinite (stereo[ch][i]);
    if (! finite)
        faultFlag.store (SlotFault::invalidOutput);
    if (! finite || hosted->skippedLast())
    {
        skips.fetch_add (1, std::memory_order_relaxed);
        for (int ch = 0; ch < 2; ++ch)
            std::copy_n (dry[ch].data(), numSamples, stereo[ch]);
        if (! finite)
            wet.snap (0.0f);
        settle (stereo, numSamples, true);
        return;
    }

    listen (stereo, numSamples);

    for (int i = 0; i < numSamples; ++i)
    {
        const float w = wet.next();
        stereo[0][i] = dry[0][(size_t) i] + (stereo[0][i] - dry[0][(size_t) i]) * w;
        stereo[1][i] = dry[1][(size_t) i] + (stereo[1][i] - dry[1][(size_t) i]) * w;
    }
    settle (stereo, numSamples, false);
}

// `original` : ce bloc est le signal d'origine et non le rendu de l'effet. Au passage de l'un à l'autre, l'écart se résorbe.
void RackSlot::settle (float* const* stereo, int numSamples, bool original) noexcept
{
    const bool passage = std::exchange (replaced, original) != original;
    for (int ch = 0; ch < 2; ++ch)
    {
        if (passage) // vers l'effet, on ne sait pas ce qu'il aurait rendu juste avant : son premier échantillon en tient lieu
            join[ch].start (last[ch], original ? lastDry[ch] : stereo[ch][0]);
        for (int i = 0; i < numSamples; ++i)
            stereo[ch][i] += join[ch].next();
        last[ch]    = stereo[ch][numSamples - 1];
        lastDry[ch] = dry[ch][(size_t) numSamples - 1];
    }
}

void RackSlot::listen (const float* const* stereo, int numSamples) noexcept
{
    const float* const before[2] { dry[0].data(), dry[1].data() };
    const auto found = clicks.process (before, stereo, numSamples);
    if (warmUp > 0)
        return; // un plugin qui démarre part du silence
    if (found.born > 0)
        born.fetch_add ((std::uint32_t) found.born, std::memory_order_relaxed);
    if (found.arriving > 0)
        arriving.fetch_add ((std::uint32_t) found.arriving, std::memory_order_relaxed);
    const auto raise = [numSamples] (std::atomic<float>& peak, std::atomic<float>& recent, const float* const* sides)
    {
        float top = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < numSamples; ++i)
                top = std::max (top, std::abs (sides[ch][i]));
        for (auto* kept : { &peak, &recent })
            if (top > kept->load (std::memory_order_relaxed))
                kept->store (top, std::memory_order_relaxed);
    };
    raise (peakIn, recentIn, before);
    raise (peakOut, recentOut, stereo);
}

void RackSlot::measure (double seconds, int numSamples) noexcept
{
    if (warmUp > 0)
        warmUp -= numSamples;
    else if ((float) seconds > longest.load (std::memory_order_relaxed))
        longest.store ((float) seconds, std::memory_order_relaxed);
    const auto instant  = static_cast<float> (seconds * rate / numSamples);
    const float previous = load.load (std::memory_order_relaxed);
    // Constante de temps d'environ 200 ms, quelle que soit la taille des blocs.
    const float k = std::min (1.0f, static_cast<float> (numSamples / (0.2 * rate)));
    const float smoothed = previous + (instant - previous) * k;
    load.store (smoothed, std::memory_order_relaxed);

    const float limit = cpuLimit.load (std::memory_order_relaxed);
    overloadedSamples = (limit > 0.0f && smoothed > limit) ? overloadedSamples + numSamples : 0;
    if (overloadedSamples > rate) // plus d'une seconde
    {
        overloadedSamples = 0;
        faultFlag.store (SlotFault::cpuOverload);
    }
}
} // namespace c1202
