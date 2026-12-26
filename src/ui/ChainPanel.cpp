#include "ChainPanel.h"

#include "RackView.h"

namespace c1202::ui
{
namespace
{
constexpr int kMargin = 16, kHeader = 92, kFooter = 48, kChip = 22, kChoice = 210;

juce::String plural (int count, const char* one, const char* many) { return juce::String (count) + " " + utf8 (count < 2 ? one : many); }
} // namespace

// Une entrée du fichier : son nom, ses effets, et où les envoyer.
class ChainPanel::StripRow final : public juce::Component
{
public:
    StripRow (const reka::Strip& s, const ChainImporter& importer, std::optional<RackId> suggested, bool isBackup) : strip (s)
    {
        for (const auto& e : strip.effects)
            chips.push_back ({ utf8 (e.label()), importer.presenceOf (e), e.enabled, {} });
        title = isBackup ? utf8 (strip.name) : utf8 ("Chaîne d'effets");
        if (! strip.enabled)
            title << utf8 ("   (coupée dans REKA)");
        choice.addItem ("Ne pas charger", 1);
        for (const auto id : allRacks())
        {
            racks.push_back (id);
            choice.addItem (RackView::describe (id), (int) racks.size() + 1);
            if (suggested == id && loadable() > 0)
                choice.setSelectedId ((int) racks.size() + 1, juce::dontSendNotification);
        }
        if (choice.getSelectedId() == 0)
            choice.setSelectedId (1, juce::dontSendNotification);
        choice.setTitle ("Destination de " + title);
        choice.setEnabled (loadable() > 0);
        choice.onChange = [this] { repaint(); if (onChange) onChange(); };
        addAndMakeVisible (choice);
    }

    int loadable() const { return (int) std::ranges::count_if (strip.effects, [] (const auto& e) { return e.isPlugin(); }); }
    std::optional<RackId> destination() const { return choice.getSelectedId() >= 2 ? std::optional (racks[(size_t) choice.getSelectedId() - 2]) : std::nullopt; }

    int heightFor (int width) // les effets passent à la ligne
    {
        int x = 0, y = 0;
        const int room = width - 2 * kPadding - kChoice - 14;
        for (auto& chip : chips)
        {
            const int w = std::min (room, (int) std::ceil (juce::GlyphArrangement::getStringWidth (font (12.5f), chip.name)) + 28);
            if (x > 0 && x + w > room)
            {
                x = 0;
                y += kChip + 4;
            }
            chip.area = { kPadding + x, kPadding + 22 + y, w, kChip };
            x += w + 4;
        }
        return 2 * kPadding + 22 + y + (chips.empty() ? 0 : kChip);
    }
    void resized() override { choice.setBounds (getLocalBounds().reduced (kPadding).removeFromRight (kChoice).withHeight (26)); }

    void paint (juce::Graphics& g) override
    {
        const float alpha = destination() ? 1.0f : 0.55f;
        g.setColour (colour::strip);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.0f);
        g.setColour (colour::silkscreen.withMultipliedAlpha (alpha));
        g.setFont (font (14.0f, true));
        g.drawText (title, kPadding, kPadding - 2, getWidth() - kChoice - 3 * kPadding, 20, juce::Justification::centredLeft, true);
        g.setFont (font (12.5f));
        for (const auto& chip : chips)
        {
            const bool ready = chip.presence == EffectPresence::ready;
            const auto& back = ! ready ? colour::effectFault : chip.on ? colour::effectOn : colour::effectOff;
            g.setColour (back.withMultipliedAlpha (alpha));
            g.fillRoundedRectangle (chip.area.toFloat(), 3.0f);
            g.setColour ((ready ? chip.on ? colour::ledGreen : colour::dim : colour::ledRed).withMultipliedAlpha (alpha));
            g.fillEllipse (chip.area.withWidth (20).toFloat().withSizeKeepingCentre (7.0f, 7.0f));
            g.setColour (colour::silkscreen.withMultipliedAlpha (alpha));
            g.drawText (chip.name, chip.area.withTrimmedLeft (20).withTrimmedRight (4), juce::Justification::centredLeft, true);
        }
    }

    const reka::Strip strip;
    std::function<void()> onChange;

private:
    static constexpr int kPadding = 10;
    struct Chip { juce::String name; EffectPresence presence; bool on; juce::Rectangle<int> area; };
    std::vector<Chip> chips;
    std::vector<RackId> racks;
    juce::String title;
    juce::ComboBox choice;
};

ChainPanel::ChainPanel (ConsoleController& console, PluginHost& h, const juce::File& file, reka::Document d)
    : host (h), document (std::move (d)), name (file.getFileName())
{
    if (! document.name.empty() && utf8 (document.name) != file.getFileNameWithoutExtension())
        name << utf8 ("  —  ") << utf8 (document.name);
    origin = document.isBackup ? utf8 ("Sauvegarde de REKA") : utf8 ("Chaîne partagée par REKA");
    if (! document.version.empty())
        origin << " " << utf8 (document.version);
    if (const auto date = juce::Time::fromISO8601 (utf8 (document.created)); date.toMilliseconds() > 0)
        origin << utf8 ("  ·  ") << date.formatted (utf8 ("%d/%m/%Y à %H:%M"));

    const ChainImporter importer (host.catalog());
    int missing = 0, unsupported = 0;
    for (const auto& strip : document.strips)
        for (const auto& e : strip.effects)
        {
            const auto presence = importer.presenceOf (e);
            missing     += presence == EffectPresence::missing ? 1 : 0;
            unsupported += presence == EffectPresence::unsupported ? 1 : 0;
        }
    summary = plural (document.numEffects(), "effet", "effets");
    if (missing > 0)
        summary << utf8 ("  ·  ") << plural (missing, "absent de cet ordinateur : il garde sa place et ses réglages, et se chargera une fois installé", "absents de cet ordinateur : ils gardent leur place et leurs réglages, et se chargeront une fois installés");
    if (unsupported > 0)
        summary << utf8 ("  ·  ") << plural (unsupported, "dans un format que REKA Advanced n'ouvre pas", "dans des formats que REKA Advanced n'ouvre pas");
    for (const auto& note : document.notes)
        summary << utf8 ("  ·  ") << utf8 (note);

    for (const auto& strip : document.strips)
    {
        if (strip.effects.empty()) // rien à charger : ce serait une ligne pour rien
            continue;
        auto suggested = rackOfStrip (console.state(), strip.strip);
        if (! document.isBackup)
            suggested = RackId { RackId::Kind::channelPre, 0 };
        rows.push_back (std::make_unique<StripRow> (strip, importer, suggested, document.isBackup));
        rows.back()->onChange = [this] { updateButton(); };
        list.addAndMakeVisible (*rows.back());
    }

    viewport.setViewedComponent (&list, false);
    viewport.setScrollBarsShown (true, false);
    replace.setToggleState (true, juce::dontSendNotification);
    replace.setTooltip (utf8 ("Coché : la chaîne prend la place des effets de la voie, avant et après son fader. Décoché : elle s'ajoute à la suite."));
    setTinted (confirm, colour::confirm);
    confirm.onClick = [this] { load(); };
    cancel.onClick  = [this] { if (onCancel) onCancel(); };
    for (auto* child : std::initializer_list<juce::Component*> { &viewport, &replace, &cancel, &confirm })
        addAndMakeVisible (child);
    setWantsKeyboardFocus (true);

    constexpr int width = 700;
    int height = kHeader + kFooter + kMargin;
    for (auto& row : rows)
        height += row->heightFor (width - 2 * kMargin) + 8;
    setSize (width, juce::jlimit (240, 620, height));
    updateButton();
}

ChainPanel::~ChainPanel() = default;

void ChainPanel::updateButton()
{
    confirm.setEnabled (std::ranges::any_of (rows, [] (const auto& row) { return row->destination().has_value(); }));
    list.repaint();
}

void ChainPanel::load()
{
    if (! confirm.isEnabled())
        return;
    const ChainImporter importer (host.catalog());
    std::vector<RackChain> chains;
    for (const auto& row : rows)
        if (const auto rack = row->destination())
            chains.emplace_back (*rack, importer.rack (row->strip));
    if (onLoad)
        onLoad (std::move (chains), replace.getToggleState());
}

bool ChainPanel::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress (juce::KeyPress::escapeKey))
        cancel.onClick();
    else if (key == juce::KeyPress (juce::KeyPress::returnKey))
        load();
    else
        return false;
    return true;
}

void ChainPanel::resized()
{
    auto area = getLocalBounds().reduced (kMargin, 0);
    area.removeFromTop (kHeader);
    auto buttons = area.removeFromBottom (kFooter).withSizeKeepingCentre (area.getWidth(), 30);
    confirm.setBounds (buttons.removeFromRight (130));
    buttons.removeFromRight (8);
    cancel.setBounds (buttons.removeFromRight (100));
    replace.setBounds (buttons);
    viewport.setBounds (area);

    int y = 0;
    const auto width = [&] { return area.getWidth() - (y > area.getHeight() ? viewport.getScrollBarThickness() : 0); };
    for (int pass = 0; pass < 2; ++pass) // la barre de défilement, s'il en faut une, prend sa part de la largeur
    {
        const int w = width();
        y = 0;
        for (auto& row : rows)
        {
            row->setBounds (0, y, w, row->heightFor (w));
            y = row->getBottom() + 8;
        }
        list.setSize (w, std::max (1, y));
    }
}

void ChainPanel::paint (juce::Graphics& g)
{
    g.fillAll (colour::chassis);
    auto area = getLocalBounds().reduced (kMargin, 12).removeFromTop (kHeader - 20);
    g.setColour (colour::silkscreen);
    g.setFont (font (18.0f, true));
    g.drawText (name, area.removeFromTop (24), juce::Justification::centredLeft, true);
    g.setColour (colour::dim);
    g.setFont (font (12.5f));
    g.drawText (origin, area.removeFromTop (18), juce::Justification::centredLeft, true);
    g.drawFittedText (summary, area, juce::Justification::topLeft, 2, 0.85f);
}
} // namespace c1202::ui
