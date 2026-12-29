// Le journal du son : chaque accident, à son heure, avec le plugin ou le décrochage en cause. L'utilisateur le copie d'un
// clic quand le son craque. Rien n'est envoyé nulle part. Thread de messages.
#pragma once

#include "core/model/ConsoleState.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <deque>
#include <map>
#include <string>

namespace c1202
{
class ConsoleController;

class SoundLog
{
public:
    static constexpr std::size_t kMost = 300;

    void add (std::string what);
    void watch (ConsoleController&); // à chaque pump()
    std::string report (ConsoleController&) const;

private:
    // Un niveau par seconde : le plus fort de la dernière minute, pour juger un réglage qu'on vient de changer.
    class LastMinute
    {
    public:
        void push (float value) noexcept { seconds[at++ % seconds.size()] = value; }
        float highest() const noexcept { return *std::max_element (seconds.begin(), seconds.end()); }

    private:
        std::array<float, 60> seconds {};
        std::size_t at = 0;
    };
    struct Event { double at; std::string what; };
    struct RackSeen { std::uint32_t lates = 0; int latency = 0; std::string trouble; };
    using Clock = std::chrono::steady_clock;

    double now() const { return std::chrono::duration<double> (Clock::now() - opened).count(); }
    void watchRack (ConsoleController&, std::size_t index, bool look);
    void watchOutputs (ConsoleController&);
    void watchClicks (const std::string& name, std::uint64_t slot, const std::string& place, std::uint32_t born, std::uint32_t skipped);

    const Clock::time_point opened = Clock::now();
    std::deque<Event> events;
    std::map<std::size_t, RackSeen> racks; // par position dans allRacks()
    struct SlotSeen { std::uint32_t born = 0, skipped = 0; double saidAt = -100.0; LastMinute in, out; };
    std::map<std::uint64_t, SlotSeen> slots; // par numéro de slot
    struct OutputSeen { LastMinute peak; float highest = 0.0f, untold = 0.0f; std::uint32_t clipped = 0; double saidAt = -100.0; };
    std::array<OutputSeen, kNumBuses> outputs;
    std::uint32_t xruns = 0;
    float lowestGuard = 1.0f;
    int lead = 0, state = -1, block = 0;
    double rate = 0.0, lastLook = 0.0;
};
} // namespace c1202
