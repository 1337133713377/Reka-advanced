// Briques DSP élémentaires : lissage, biquad, ligne à retard, crête-mètre.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <utility>
#include <vector>

namespace c1202::dsp
{
inline constexpr float kPi = 3.14159265358979323846f;

// Rampe linéaire de durée fixe : évite les « zips » lors des mouvements de commandes.
class Smoothed
{
public:
    void prepare (double sampleRate, double seconds = 0.01) noexcept
    {
        rampLength = std::max (1, static_cast<int> (sampleRate * seconds));
        snap (target);
    }

    void snap (float value) noexcept { current = target = value; remaining = 0; }

    void setTarget (float value) noexcept
    {
        if (value == target)
            return;
        target    = value;
        remaining = rampLength;
        step      = (target - current) / static_cast<float> (rampLength);
    }

    float next() noexcept
    {
        if (remaining > 0)
        {
            current = (--remaining == 0) ? target : current + step;
        }
        return current;
    }

    bool isSmoothing() const noexcept { return remaining > 0; }
    float value() const noexcept { return current; }

private:
    float current = 0.0f, target = 0.0f, step = 0.0f;
    int remaining = 0, rampLength = 480;
};

// Biquad en forme directe II transposée, coefficients « RBJ cookbook ». En double pour les filtres étroits
// et graves, où la simple précision ajoute du souffle.
template <typename T>
class BasicBiquad
{
public:
    static constexpr T kButterworth = static_cast<T> (0.7071);

    void reset() noexcept { z1 = z2 = 0; }

    void setLowShelf (double sr, T hz, T gainDb, T q = kButterworth) noexcept
    {
        const auto s = design (sr, hz, q);
        const T a = std::pow (T (10), gainDb / 40), r = 2 * std::sqrt (a) * s.alpha;
        set (a * ((a + 1) - (a - 1) * s.cos + r), 2 * a * ((a - 1) - (a + 1) * s.cos),
             a * ((a + 1) - (a - 1) * s.cos - r), (a + 1) + (a - 1) * s.cos + r,
             -2 * ((a - 1) + (a + 1) * s.cos), (a + 1) + (a - 1) * s.cos - r);
    }

    void setHighShelf (double sr, T hz, T gainDb, T q = kButterworth) noexcept
    {
        const auto s = design (sr, hz, q);
        const T a = std::pow (T (10), gainDb / 40), r = 2 * std::sqrt (a) * s.alpha;
        set (a * ((a + 1) + (a - 1) * s.cos + r), -2 * a * ((a - 1) + (a + 1) * s.cos),
             a * ((a + 1) + (a - 1) * s.cos - r), (a + 1) - (a - 1) * s.cos + r,
             2 * ((a - 1) - (a + 1) * s.cos), (a + 1) - (a - 1) * s.cos - r);
    }

    void setPeak (double sr, T hz, T gainDb, T q) noexcept
    {
        const auto s = design (sr, hz, q);
        const T a = std::pow (T (10), gainDb / 40);
        set (1 + s.alpha * a, -2 * s.cos, 1 - s.alpha * a, 1 + s.alpha / a, -2 * s.cos, 1 - s.alpha / a);
    }

    void setHighPass (double sr, T hz, T q = kButterworth) noexcept
    {
        const auto s = design (sr, hz, q);
        set ((1 + s.cos) / 2, -(1 + s.cos), (1 + s.cos) / 2, 1 + s.alpha, -2 * s.cos, 1 - s.alpha);
    }

    void setLowPass (double sr, T hz, T q = kButterworth) noexcept
    {
        const auto s = design (sr, hz, q);
        set ((1 - s.cos) / 2, 1 - s.cos, (1 - s.cos) / 2, 1 + s.alpha, -2 * s.cos, 1 - s.alpha);
    }

    void setNotch (double sr, T hz, T q) noexcept
    {
        const auto s = design (sr, hz, q);
        set (1, -2 * s.cos, 1, 1 + s.alpha, -2 * s.cos, 1 - s.alpha);
    }

    void setAllPass (double sr, T hz) noexcept
    {
        const auto s = design (sr, hz, kButterworth);
        set (1 - s.alpha, -2 * s.cos, 1 + s.alpha, 1 + s.alpha, -2 * s.cos, 1 - s.alpha);
    }

    T process (T x) noexcept
    {
        const T y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    // Gain du filtre à cette fréquence, pour tracer sa courbe.
    double magnitude (double sr, double hz) const noexcept
    {
        const auto z   = std::polar (1.0, -2.0 * kPiExact * hz / sr);
        const auto top = (double) b0 + z * ((double) b1 + z * (double) b2), bottom = 1.0 + z * ((double) a1 + z * (double) a2);
        return std::abs (top) / std::abs (bottom);
    }

private:
    static constexpr double kPiExact = 3.14159265358979323846;
    struct Design { T cos, alpha; };

    static Design design (double sr, T hz, T q) noexcept
    {
        const T f = std::min (hz, static_cast<T> (sr * 0.49));
        const T w = 2 * static_cast<T> (kPiExact) * f / static_cast<T> (sr);
        return { std::cos (w), std::sin (w) / (2 * q) };
    }

    void set (T nb0, T nb1, T nb2, T na0, T na1, T na2) noexcept
    {
        const T inv = 1 / na0;
        b0 = nb0 * inv; b1 = nb1 * inv; b2 = nb2 * inv;
        a1 = na1 * inv; a2 = na2 * inv;
    }

    T b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
};
using Biquad = BasicBiquad<float>;

// Isolateur 3 bandes des tables de DJ : chaque bande peut être coupée net. Coupures Linkwitz-Riley
// 24 dB/octave ; tous les gains à 1, la somme est plate.
class Isolator
{
public:
    static constexpr float kLowHz = 250.0f, kHighHz = 2500.0f;

    void prepare (double sr) noexcept
    {
        for (auto& f : bassPass) f.setLowPass (sr, kLowHz);
        for (auto& f : bassCut) f.setHighPass (sr, kLowHz);
        for (auto& f : treblePass) f.setHighPass (sr, kHighHz);
        for (auto& f : trebleCut) f.setLowPass (sr, kHighHz);
        align.setAllPass (sr, kHighHz);
        reset();
    }
    void reset() noexcept
    {
        for (auto* pair : { &bassPass, &bassCut, &treblePass, &trebleCut })
            for (auto& f : *pair)
                f.reset();
        align.reset();
    }
    float process (float x, float lowGain, float midGain, float highGain) noexcept
    {
        const float bass = align.process (bassPass[1].process (bassPass[0].process (x)));
        const float rest = bassCut[1].process (bassCut[0].process (x));
        return bass * lowGain + trebleCut[1].process (trebleCut[0].process (rest)) * midGain + treblePass[1].process (treblePass[0].process (rest)) * highGain;
    }

private:
    std::array<Biquad, 2> bassPass, bassCut, treblePass, trebleCut;
    Biquad align;
};

// Filtre à variable d'état (forme TPT) : sa fréquence peut bouger à chaque échantillon sans claquer.
class SweepFilter
{
public:
    void reset() noexcept { s1 = s2 = 0.0f; }
    static float coefficient (double sr, float hz) noexcept { return std::tan (kPi * std::min (hz, (float) sr * 0.45f) / (float) sr); }

    float process (float x, float g, bool highPass) noexcept
    {
        constexpr float k = 1.1f; // légère résonance, pour que le balayage s'entende
        const float a = 1.0f / (1.0f + g * (g + k));
        const float band = a * (s1 + g * (x - s2)), low = s2 + g * band;
        s1 = 2.0f * band - s1;
        s2 = 2.0f * low - s2;
        return highPass ? x - k * band - low : low;
    }

private:
    float s1 = 0.0f, s2 = 0.0f;
};

// Retard entier, taille fixée dans prepare(). Sert à la compensation de latence (PDC). Quand le retard change en
// cours de route, l'ancien et le nouveau se fondent l'un dans l'autre : sauter d'un coup claquerait sur toutes les voies.
class DelayLine
{
public:
    void prepare (int maxDelaySamples)
    {
        std::size_t size = 1;
        while (size < static_cast<std::size_t> (maxDelaySamples) + 1)
            size <<= 1;
        buffer.assign (size, 0.0f);
        mask = size - 1;
        writePos = 0;
        started  = false;
        fadeLeft = 0;
    }

    void reset() noexcept { std::fill (buffer.begin(), buffer.end(), 0.0f); }
    int maxDelay() const noexcept { return static_cast<int> (mask); }

    void process (float* data, int numSamples, int delay) noexcept
    {
        if (buffer.empty())
            return;
        const auto wanted = static_cast<std::size_t> (std::clamp (delay, 0, maxDelay()));
        if (! std::exchange (started, true))
            now = wanted;
        if (fadeLeft == 0 && now == wanted) // presque toujours
        {
            for (int i = 0; i < numSamples; ++i)
            {
                buffer[writePos & mask] = data[i];
                data[i] = buffer[(writePos - now) & mask];
                ++writePos;
            }
            return;
        }
        for (int i = 0; i < numSamples; ++i)
        {
            buffer[writePos & mask] = data[i];
            data[i] = buffer[(writePos - now) & mask];
            if (fadeLeft == 0 && now != wanted)
            {
                next     = wanted;
                fadeLeft = kFade;
            }
            if (fadeLeft > 0)
            {
                const float mix = 1.0f - static_cast<float> (--fadeLeft) / kFade;
                data[i] += (buffer[(writePos - next) & mask] - data[i]) * mix;
                if (fadeLeft == 0)
                    now = next;
            }
            ++writePos;
        }
    }

private:
    static constexpr int kFade = 512; // 11 ms à 48 kHz

    std::vector<float> buffer;
    std::size_t mask = 0, writePos = 0, now = 0, next = 0;
    int fadeLeft = 0;
    bool started = false;
};

// Garde-fou contre la saturation : au-delà du plafond, une carte son coupe le haut des ondes, et ça craque. Le son est
// retenu 1,5 ms, le temps de voir venir les pointes : le gain descend en douceur avant elles, puis remonte. Baissé d'un
// coup, il déformerait l'onde presque autant que la saturation. Rien n'est touché sous le plafond.
class PeakGuard
{
public:
    static int lookahead (double sampleRate) noexcept { return std::max (1, static_cast<int> (0.0015 * sampleRate)); }

    void prepare (double sampleRate)
    {
        ahead = static_cast<std::size_t> (lookahead (sampleRate));
        for (auto& d : delayed)
            d.resize (ahead);
        needs.resize (ahead + 1);
        envelope.resize (ahead);
        hold    = std::max (1, static_cast<int> (0.02 * sampleRate)); // couvre une demi-période de 25 Hz
        release = 1.0f - static_cast<float> (std::exp (-1.0 / (0.15 * sampleRate)));
        ceiling.prepare (sampleRate);
        reset();
    }

    void reset() noexcept
    {
        for (auto& d : delayed)
            std::fill (d.begin(), d.end(), 0.0f);
        std::fill (needs.begin(), needs.end(), 1.0f);
        std::fill (envelope.begin(), envelope.end(), 1.0f);
        ceiling.snap (1.0f);
        level = applied = 1.0f;
        held = calm = 0;
        at = needAt = 0;
        settled = false;
    }

    void process (float* left, float* right, int numSamples, float highest) noexcept
    {
        if (! std::exchange (settled, true))
            ceiling.snap (highest);
        ceiling.setTarget (highest);
        float* const sides[2] { left, right };
        for (int i = 0; i < numSamples; ++i)
        {
            const float top = ceiling.next();
            for (int ch = 0; ch < 2; ++ch)
                if (! std::isfinite (sides[ch][i])) // une seule valeur impossible ferait taire ou hurler la suite
                    sides[ch][i] = 0.0f;
            const float peak = std::max (std::abs (left[i]), std::abs (right[i])), need = peak > top ? top / peak : 1.0f;

            // `needs` et `envelope` valent 1 partout après assez de calme : il ne reste qu'à retarder.
            calm = need < 1.0f || level < 1.0f ? 0 : std::min (calm + 1, 1 << 20);
            if (calm <= 2 * static_cast<int> (ahead) + 1)
                follow (need);
            else
                applied = 1.0f;

            for (int ch = 0; ch < 2; ++ch)
                sides[ch][i] = std::exchange (delayed[ch][at], sides[ch][i]) * applied;
            at = at + 1 == ahead ? 0 : at + 1;
        }
    }

    float currentGain() const noexcept { return applied; }

private:
    void follow (float need) noexcept
    {
        needs[needAt] = need;
        needAt = needAt + 1 == needs.size() ? 0 : needAt + 1;
        const float lowest = *std::min_element (needs.begin(), needs.end());
        if (lowest <= level)
        {
            if (lowest < 1.0f)
                held = hold;
            level = lowest;
        }
        else if (held > 0)
            --held;
        else
        {
            level += (1.0f - level) * release;
            level = std::min (level > 0.9995f ? 1.0f : level, lowest);
        }
        // La moyenne adoucit la descente, et arrive au bon gain à l'instant où la pointe sort.
        envelope[at] = level;
        float sum = 0.0f;
        for (const float e : envelope)
            sum += e;
        applied = std::min (1.0f, sum / static_cast<float> (ahead));
    }

    std::array<std::vector<float>, 2> delayed;
    std::vector<float> needs, envelope;
    Smoothed ceiling;
    std::size_t ahead = 1, at = 0, needAt = 0;
    float level = 1.0f, applied = 1.0f, release = 0.0f;
    int hold = 1, held = 0, calm = 0;
    bool settled = false;
};

// Raccord entre deux sources : l'écart au moment du passage se résorbe en 2 ms au lieu de claquer.
class Join
{
public:
    void prepare (double sampleRate) noexcept { decay = static_cast<float> (std::exp (-1.0 / (0.002 * sampleRate))); step = 0.0f; }
    void start (float played, float instead) noexcept { step = (played - instead) * decay; }
    float next() noexcept
    {
        const float now = step;
        step = std::abs (step) < 1.0e-6f ? 0.0f : step * decay;
        return now;
    }

private:
    float step = 0.0f, decay = 0.0f;
};

// Crête maximale depuis la dernière lecture par l'UI.
class PeakMeter
{
public:
    void push (const float* data, int numSamples) noexcept
    {
        float peak = 0.0f;
        for (int i = 0; i < numSamples; ++i)
            peak = std::max (peak, std::abs (data[i]));
        push (peak);
    }

    void push (float peak) noexcept
    {
        auto previous = value.load (std::memory_order_relaxed);
        while (peak > previous && ! value.compare_exchange_weak (previous, peak, std::memory_order_relaxed)) {}
    }

    float read() noexcept { return value.exchange (0.0f, std::memory_order_relaxed); }

private:
    std::atomic<float> value { 0.0f };
};
} // namespace c1202::dsp
