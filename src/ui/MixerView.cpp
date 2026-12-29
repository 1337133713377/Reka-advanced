#include "MixerView.h"

namespace c1202::ui
{
namespace
{
constexpr int kMasterWidth = 116, kGroupGap = 8, kGap = 2;
} // namespace

MixerView::MixerView (ConsoleController& c, PluginHost& h, PluginWindows& w, NowPlaying& music) : buses (c)
{
    for (int i = 0; i < spec::kNumChannels; ++i)
        columns.push_back (std::make_unique<ChannelColumn> (c, h, w, i));
    columns.push_back (std::make_unique<UsbColumn> (c, h, w));
    for (int i = 0; i < kNumFxBuses; ++i)
        columns.push_back (std::make_unique<FxColumn> (c, h, w, i));
    master = std::make_unique<MasterColumn> (c, h, w, music);

    const auto connect = [this] (MixerColumn& column)
    {
        column.effects.onOpenRack      = [this] (RackId id) { if (onOpenRack) onOpenRack (id); };
        column.effects.onReloadPlugins = [this] { if (onReloadPlugins) onReloadPlugins(); };
    };
    for (auto& column : columns)
    {
        connect (*column);
        strip.addAndMakeVisible (*column);
    }
    connect (*master);
    buses.onOpenTiming = [this] { if (onOpenTiming) onOpenTiming(); };
    buses.onToggleEq   = [this] (int bus) { if (onToggleEq) onToggleEq (bus); };
    buses.onOpenEq     = [this] (int bus) { if (onOpenEq) onOpenEq (bus); };
    viewport.setViewedComponent (&strip, false);
    viewport.setScrollBarsShown (false, true);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (viewport);
    addAndMakeVisible (*master);
    addAndMakeVisible (buses);
}

void MixerView::showColumns (const ShownColumns& wanted)
{
    if (std::exchange (shown, wanted) == wanted)
        return;
    for (size_t i = 0; i < shown.size(); ++i)
        columns[i]->setVisible (shown[i]);
    resized();
}

void MixerView::refresh()
{
    for (auto& column : columns)
        column->refresh();
    master->refresh();
    buses.refresh();
}

void MixerView::resized()
{
    std::vector<std::pair<MixerColumn*, int>> places; // chaque colonne montrée, et l'espace qui la suit
    for (size_t i = 0; i < columns.size(); ++i)
        if (columns[i]->isVisible())
            places.emplace_back (columns[i].get(), i < (size_t) kUsbDestination ? kGap : kGroupGap);
    for (size_t i = 0; i + 1 < places.size(); ++i) // un espace plus large entre les voies, l'USB et les effets
        if (places[i].second == kGap && places[i + 1].second == kGroupGap)
            places[i].second = kGroupGap;
    int gaps = 0;
    for (const auto& [column, gap] : places)
        gaps += gap;
    const int count = (int) places.size();
    auto area = getLocalBounds();
    const bool scrolls = area.getWidth() - BusPanel::kWidth - kGap - kMasterWidth - kGroupGap < count * MixerColumn::kMinWidth + gaps;
    const auto scrollBar = area.removeFromBottom (scrolls ? viewport.getScrollBarThickness() : 0); // toutes les colonnes gardent la même hauteur
    const int height = area.getHeight();
    buses.setBounds (area.removeFromRight (BusPanel::kWidth));
    area.removeFromRight (kGap);
    master->setBounds (area.removeFromRight (kMasterWidth));
    area.removeFromRight (kGroupGap);
    viewport.setBounds (area.withBottom (area.getBottom() + scrollBar.getHeight()));

    const int width = juce::jlimit (MixerColumn::kMinWidth, MixerColumn::kMaxWidth, (area.getWidth() - gaps) / count);
    const int total = count * width + gaps;
    // Les derniers pixels sont répartis : la console va toujours d'un bord à l'autre.
    int spare = width < MixerColumn::kMaxWidth ? std::max (0, area.getWidth() - total) : 0;
    strip.setSize (total + spare, height);
    int x = 0;
    for (const auto& [column, gap] : places)
    {
        const int w = width + (spare > 0 ? 1 : 0);
        spare -= spare > 0 ? 1 : 0;
        column->setBounds (x, 0, w, height);
        x += w + gap;
    }
}

void MixerView::paint (juce::Graphics& g) { fillBack (g, colour::groove); }
} // namespace c1202::ui
