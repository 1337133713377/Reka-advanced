#include "ChainLoad.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace c1202
{
namespace
{
// Le bypass d'une chaîne passe à chacun de ses effets quand elle en rejoint une autre.
void append (RackState& rack, RackState chain)
{
    if (rack.slots.empty())
        rack.bypass = chain.bypass;
    else if (chain.bypass)
        for (auto& slot : chain.slots)
            slot.bypass = true;
    std::move (chain.slots.begin(), chain.slots.end(), std::back_inserter (rack.slots));
}
} // namespace

std::vector<RackChain> loadChains (ConsoleController& console, std::vector<RackChain> chains, bool replace)
{
    std::vector<RackChain> grouped, before;
    for (auto& [rack, chain] : chains)
    {
        auto place = std::find_if (grouped.begin(), grouped.end(), [r = rack] (const RackChain& g) { return g.first == r; });
        if (place == grouped.end())
            place = grouped.insert (grouped.end(), { rack, {} });
        append (place->second, std::move (chain));
    }
    for (auto& [rack, chain] : grouped)
    {
        before.emplace_back (rack, console.captureRack (rack));
        if (! replace)
        {
            for (auto& slot : chain.slots)
            {
                slot.bypass = slot.bypass || chain.bypass;
                console.addSlot (rack, std::move (slot));
            }
            continue;
        }
        if (const RackId after { RackId::Kind::channelPost, rack.index }; rack.kind == RackId::Kind::channelPre && ! console.rackState (after).slots.empty())
        {
            before.emplace_back (after, console.captureRack (after));
            console.replaceRack (after, {});
        }
        console.replaceRack (rack, std::move (chain));
    }
    return before;
}

void restoreRacks (ConsoleController& console, std::vector<RackChain> racks)
{
    for (auto& [rack, state] : racks)
        console.replaceRack (rack, std::move (state));
}

std::optional<RackId> rackOfStrip (const ConsoleState& state, int strip)
{
    if (strip == kUnassigned)
        return std::nullopt;
    for (int c = 0; c < spec::kNumChannels; ++c)
        if (state.channels[(size_t) c].strip == strip)
            return RackId { RackId::Kind::channelPre, c };
    if (state.usbReturn.strip == strip)
        return RackId { RackId::Kind::usbReturn, 0 };
    return std::nullopt;
}
} // namespace c1202
