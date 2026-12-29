// Un emplacement du rack : l'effet, son bypass, son dry/wet compensé en latence et la mesure CPU.
#pragma once

#include "IRackEffect.h"
#include "core/dsp/ClickWatch.h"
#include "core/dsp/DspPrimitives.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

namespace c1202
{
// Au-delà, la latence n'est plus compensée (0,34 s à 48 kHz).
inline constexpr int kMaxCompensatedLatency = 16384;

enum class SlotFault
{
    none,
    invalidOutput, // le plugin a produit des NaN ou des infinis : sortie coupée
    cpuOverload    // charge durablement au-dessus de la limite : slot mis en bypass
};

class RackSlot
{
public:
    explicit RackSlot (std::shared_ptr<IRackEffect> effectToHost);

    // --- Thread de messages ---
    void prepare (double sampleRate, int maxBlockSize); // traitement suspendu
    bool isPreparedFor (double sampleRate, int maxBlockSize) const noexcept { return sampleRate == rate && maxBlockSize == maxBlock; }
    void setBypass (bool) noexcept;
    void setWet (float) noexcept;
    void setCpuLimit (float fractionOfBlock) noexcept { cpuLimit.store (fractionOfBlock); } // 0 = sans limite
    void clearFault() noexcept { faultFlag.store (SlotFault::none); }
    bool mayStall() const noexcept { return hosted->mayStall(); }

    // --- Tout thread ---
    float cpuLoad() const noexcept { return load.load (std::memory_order_relaxed); } // part de la durée du bloc
    float longestSeconds() const noexcept { return longest.load (std::memory_order_relaxed); } // plus long calcul d'un bloc
    // Pour le journal du son : craquements nés dans l'effet, ou déjà là à l'entrée ; plus fortes pointes, 1 étant le maximum.
    struct Heard { std::uint32_t born = 0, arriving = 0, skipped = 0; float peakIn = 0.0f, peakOut = 0.0f; };
    Heard heard() const noexcept { return { born.load (std::memory_order_relaxed), arriving.load (std::memory_order_relaxed), skips.load (std::memory_order_relaxed), peakIn.load (std::memory_order_relaxed), peakOut.load (std::memory_order_relaxed) }; }
    // Plus fortes pointes, à l'entrée et à la sortie, depuis l'appel précédent.
    std::pair<float, float> takePeaks() noexcept { return { recentIn.exchange (0.0f), recentOut.exchange (0.0f) }; }
    SlotFault fault() const noexcept { return faultFlag.load(); }
    bool isBypassed() const noexcept { return bypassed.load(); }
    int latencySamples() const noexcept;
    IRackEffect& effect() noexcept { return *hosted; }

    // --- Thread audio, ou celui du rack ---
    void process (float* const* stereo, int numSamples) noexcept;
    void tripOverload() noexcept { faultFlag.store (SlotFault::cpuOverload); }

private:
    void measure (double seconds, int numSamples) noexcept;
    void listen (const float* const* stereo, int numSamples) noexcept;
    void settle (float* const* stereo, int numSamples, bool original) noexcept;

    std::shared_ptr<IRackEffect> hosted;
    std::atomic<bool> bypassed { false };
    std::atomic<float> wetTarget { 1.0f }, cpuLimit { 0.0f }, load { 0.0f }, longest { 0.0f };
    int warmUp = 0; // un plugin qui démarre est souvent lent une fois, et une seule : pas de quoi l'accuser
    std::atomic<SlotFault> faultFlag { SlotFault::none };

    // Un slot déplacé d'un rack à l'autre est encore, un instant, dans les deux. Pris sans attendre par le son.
    std::mutex inUse;
    double rate = 48000.0;
    int maxBlock = 0;
    int overloadedSamples = 0;
    dsp::Smoothed wet;
    dsp::ClickWatch clicks;
    std::atomic<std::uint32_t> born { 0 }, arriving { 0 }, skips { 0 };
    std::atomic<float> peakIn { 0.0f }, peakOut { 0.0f }, recentIn { 0.0f }, recentOut { 0.0f };
    dsp::DelayLine dryDelay[2];
    std::vector<float> dry[2];
    dsp::Join join[2];                 // passage d'une source à l'autre
    float last[2] {}, lastDry[2] {};
    bool replaced = false;             // le bloc précédent était le signal d'origine, à la place de l'effet
};
} // namespace c1202
