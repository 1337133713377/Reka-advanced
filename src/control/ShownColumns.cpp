#include "ShownColumns.h"

namespace c1202
{
bool isInternalStrip (const ConsoleController& console, int strip) { return strip != kUnassigned && ! console.status().layout.strips[(size_t) strip]; }

bool isInternalRack (const ConsoleController& console, RackId id)
{
    const auto& s = console.state();
    switch (id.kind)
    {
        case RackId::Kind::channelPre:
        case RackId::Kind::channelPost: return isInternalStrip (console, s.channels[(size_t) id.index].strip);
        case RackId::Kind::usbReturn:   return isInternalStrip (console, s.usbReturn.strip);
        case RackId::Kind::fx:
        case RackId::Kind::master:      break;
    }
    return false;
}

ShownColumns columnsToShow (const ConsoleController& console, const StudioController& studio, const DjController& dj)
{
    const auto& s = console.state();
    auto shown = kAllColumns;
    for (int d = 0; d < kNumDestinations; ++d)
    {
        const bool usb = d == kUsbDestination;
        if (! isInternalStrip (console, usb ? s.usbReturn.strip : s.channels[(size_t) d].strip))
            continue;
        bool used = ! usb && (s.channels[(size_t) d].solo || s.channels[(size_t) d].pfl);
        for (int deck = 0; deck < kNumDecks; ++deck)
            used = used || (dj.deck (deck).isLoaded() && dj.deck (deck).destination == d);
        for (const auto& track : studio.project().tracks)
            used = used || (track.output == d && ! track.clips.empty());
        shown[(size_t) d] = used;
    }
    return shown;
}
} // namespace c1202
