#include "ChainPanel.h"

#include "MediaUi.h"
#include "RackView.h"
#include "core/util/TextFold.h"

namespace c1202::ui
{
namespace
{
constexpr int kMargin = 16, kHeader = 92, kTools = 34, kFooter = 48, kChip = 22, kChoice = 230;

juce::String plural (int count, const char* one, const char* many) { return juce::String (count) + " " + utf8 (count < 2 ? one : many); }

// Une voie telle qu'on la reconnaît : avec le nom que l'utilisateur lui a donné.
juce::String placeName (const ConsoleState& state, RackId id)
{
    const bool isChannel = id.kind == RackId::Kind::channelPre || id.kind == RackId::Kind::channelPost;
    const auto given = isChannel ? state.channels[(size_t) id.index].name : std::string();
    const bool isDefault = ! isChannel || given.empty() || given == std::string ("CH ") + spec::kChannelNames[(size_t) id.index];
    return RackView::describe (id) + (isDefault ? juce::String() : utf8 ("  « ") + utf8 (given) + utf8 (" »"));
}

// Tous les racks que l'on peut entendre, les inserts post-fader, plus rares, en dernier.
std::vector<RackId> allPlaces (const ConsoleController& console)
{
    auto racks = allRacks();
    std::erase_if (racks, [&console] (RackId id) { return isInternalRack (console, id); });
    std::ranges::stable_partition (racks, [] (RackId id) { return id.kind != RackId::Kind::channelPost; });
    return racks;
}

// La voie proposée d'office ; l'utilisateur la change comme il veut.
std::optional<RackId> suggestion (const ConsoleState& state, const reka::Strip& strip, const reka::Document& document)
{
    if (! document.isBackup)
        return RackId { RackId::Kind::channelPre, 0 };
    if (strip.isMaster)
        return RackId { RackId::Kind::master, 0 };
    if (document.isProject) // rien ne dit où va une piste, sauf si une voie porte le même nom
        for (int c = 0; c < spec::kNumChannels; ++c)
            if (const auto& name = state.channels[(size_t) c].name; ! name.empty() && foldText (name) == foldText (strip.name))
                return RackId { RackId::Kind::channelPre, c };
    return rackOfStrip (state, strip.strip);
}

// Un effet. Il suit son entrée, sauf si on lui a choisi une voie à lui.
class EffectChip final : public juce::Button
{
public:
    EffectChip (const reka::Effect& e, EffectPresence p) : juce::Button (utf8 (e.label())), presence (p), enabledInFile (e.enabled)
    {
        setTooltip (utf8 (presence == EffectPresence::unsupported ? "REKA Advanced n'ouvre pas ce format" : "Cliquez pour donner une autre voie à cet effet, ou l'écarter"));
        setEnabled (presence != EffectPresence::unsupported);
    }

    // Ce que l'effet va devenir : sa voie s'il n'est pas avec son entrée, et s'il sera chargé.
    void show (const juce::String& ownPlace, bool willLoad)
    {
        suffix = ownPlace;
        loads  = willLoad;
        setTitle (getName() + (suffix.isEmpty() ? juce::String() : ", " + suffix));
        repaint();
    }
    int wantedWidth() const { return (int) std::ceil (juce::GlyphArrangement::getStringWidth (font (12.5f), text())) + 28; }

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const float alpha = loads ? 1.0f : 0.5f;
        const bool ready = presence == EffectPresence::ready;
        const auto& back = ! ready ? colour::effectFault : enabledInFile ? colour::effectOn : colour::effectOff;
        const auto area = getLocalBounds().toFloat();
        g.setColour (back.withMultipliedAlpha (over ? std::min (1.0f, alpha + 0.2f) : alpha));
        g.fillRoundedRectangle (area, 3.0f);
        if (hasKeyboardFocus (true))
        {
            g.setColour (colour::accent);
            g.drawRoundedRectangle (area.reduced (0.75f), 3.0f, 1.5f);
        }
        g.setColour ((ready ? enabledInFile ? colour::ledGreen : colour::dim : colour::ledRed).withMultipliedAlpha (alpha));
        g.fillEllipse (area.withWidth (20.0f).withSizeKeepingCentre (7.0f, 7.0f));
        g.setColour (colour::silkscreen.withMultipliedAlpha (alpha));
        g.setFont (font (12.5f));
        g.drawText (text(), getLocalBounds().withTrimmedLeft (20).withTrimmedRight (4), juce::Justification::centredLeft, true);
    }

private:
    juce::String text() const { return getName() + (suffix.isEmpty() ? juce::String() : utf8 ("  →  ") + suffix); }

    const EffectPresence presence;
    const bool enabledInFile;
    juce::String suffix;
    bool loads = false;
};
} // namespace

// Une entrée ou une piste du fichier : son nom, ses effets, et où les envoyer.
class ChainPanel::StripRow final : public juce::Component
{
public:
    StripRow (const reka::Strip& s, const ChainImporter& importer, const ConsoleController& console, const reka::Document& document) : strip (s), racks (allPlaces (console)), places (strip.effects.size())
    {
        title = document.isBackup ? utf8 (strip.name) : utf8 ("Chaîne d'effets");
        if (! strip.enabled)
            title << utf8 (document.isProject ? "   (effets coupés dans REAPER)" : "   (coupée dans REKA)");
        choice.addItem ("Ne pas charger", 1);
        for (const auto id : racks)
        {
            names.add (placeName (console.state(), id));
            choice.addItem (names[names.size() - 1], names.size() + 1);
        }
        choice.setTitle ("Destination de " + title);
        choice.setEnabled (std::ranges::any_of (strip.effects, &reka::Effect::isPlugin));
        choice.onChange = [this] { changed(); };
        addAndMakeVisible (choice);
        for (size_t i = 0; i < strip.effects.size(); ++i)
        {
            chips.push_back (std::make_unique<EffectChip> (strip.effects[i], importer.presenceOf (strip.effects[i])));
            chips.back()->onClick = [this, i] { chooseFor (i); };
            addAndMakeVisible (*chips.back());
        }
        sendTo (std::nullopt);
    }

    // Toute l'entrée au même endroit.
    void sendTo (std::optional<RackId> rack)
    {
        const auto at = rack && choice.isEnabled() ? std::ranges::find (racks, *rack) : racks.end();
        choice.setSelectedId (at == racks.end() ? 1 : (int) (at - racks.begin()) + 2, juce::dontSendNotification);
        std::ranges::fill (places, Place {});
        changed();
    }

    std::vector<RackChain> chains (const ChainImporter& importer) const
    {
        std::vector<RackChain> result;
        for (const auto id : racks)
        {
            auto part = strip;
            part.effects.clear();
            for (size_t i = 0; i < places.size(); ++i)
                if (strip.effects[i].isPlugin() && destination (i) == id)
                    part.effects.push_back (strip.effects[i]);
            if (! part.effects.empty())
                result.emplace_back (id, importer.rack (part));
        }
        return result;
    }
    bool loadsSomething() const
    {
        for (size_t i = 0; i < places.size(); ++i)
            if (strip.effects[i].isPlugin() && destination (i))
                return true;
        return false;
    }

    int heightFor (int width) // les effets passent à la ligne
    {
        int x = 0, y = 0;
        const int room = width - 2 * kPadding - kChoice - 14;
        for (auto& chip : chips)
        {
            const int w = std::min (room, chip->wantedWidth());
            if (x > 0 && x + w > room)
            {
                x = 0;
                y += kChip + 4;
            }
            chip->setBounds (kPadding + x, kPadding + 22 + y, w, kChip);
            x += w + 4;
        }
        return 2 * kPadding + 22 + y + (chips.empty() ? 0 : kChip);
    }
    void resized() override { choice.setBounds (getLocalBounds().reduced (kPadding).removeFromRight (kChoice).withHeight (26)); }

    void paint (juce::Graphics& g) override
    {
        g.setColour (colour::strip);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.0f);
        g.setColour (colour::silkscreen.withMultipliedAlpha (loadsSomething() ? 1.0f : 0.55f));
        g.setFont (font (14.0f, true));
        g.drawText (title, kPadding, kPadding - 2, getWidth() - kChoice - 3 * kPadding, 20, juce::Justification::centredLeft, true);
    }

    const reka::Strip strip;
    std::function<void()> onChange;

private:
    struct Place // d'un effet
    {
        bool own = false;           // sinon, il suit son entrée
        std::optional<RackId> rack; // vide : écarté
    };

    std::optional<RackId> chosen() const { return choice.getSelectedId() >= 2 ? std::optional (racks[(size_t) choice.getSelectedId() - 2]) : std::nullopt; }
    std::optional<RackId> destination (size_t effect) const { return places[effect].own ? places[effect].rack : chosen(); }

    void chooseFor (size_t effect)
    {
        const auto& place = places[effect];
        juce::PopupMenu menu;
        const auto offer = [&] (const juce::String& text, Place p, bool current)
        {
            menu.addItem (text, true, current, [safe = SafePointer (this), effect, p]
            {
                if (safe == nullptr)
                    return;
                safe->places[effect] = p;
                safe->changed();
            });
        };
        menu.addSectionHeader (utf8 (strip.effects[effect].label()));
        offer (utf8 ("Avec le reste de « ") + title + utf8 (" »"), {}, ! place.own);
        offer ("Ne pas charger", { true, std::nullopt }, place.own && ! place.rack);
        menu.addSeparator();
        for (size_t r = 0; r < racks.size(); ++r)
            offer (names[(int) r], { true, racks[r] }, place.own && place.rack == racks[r]);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (*chips[effect]));
    }

    void changed()
    {
        for (size_t i = 0; i < chips.size(); ++i)
        {
            const auto& place = places[i];
            chips[i]->show (! place.own ? juce::String() : place.rack ? RackView::describe (*place.rack) : utf8 ("écarté"), destination (i).has_value());
        }
        repaint();
        if (onChange)
            onChange();
    }

    static constexpr int kPadding = 10;
    const std::vector<RackId> racks;
    juce::StringArray names; // même ordre
    std::vector<Place> places;
    std::vector<std::unique_ptr<EffectChip>> chips;
    juce::String title;
    juce::ComboBox choice;
};

ChainPanel::ChainPanel (ConsoleController& console, PluginHost& h, const juce::File& file, reka::Document d)
    : host (h), channels (allPlaces (console)), document (std::move (d)), name (file.getFileName())
{
    if (! document.name.empty() && utf8 (document.name) != file.getFileNameWithoutExtension())
        name << utf8 ("  —  ") << utf8 (document.name);
    origin = utf8 (document.isProject ? "Projet REAPER : choisissez la voie de chaque piste. Un clic sur un VST lui donne une autre voie." : document.isBackup ? "Sauvegarde de REKA" : "Chaîne partagée par REKA");
    if (! document.version.empty())
        origin << " " << utf8 (document.version);
    if (const auto date = juce::Time::fromISO8601 (utf8 (document.created)); date.toMilliseconds() > 0)
        origin << utf8 ("  ·  ") << date.formatted (utf8 ("%d/%m/%Y à %H:%M"));

    std::erase_if (channels, [] (RackId id) { return id.kind != RackId::Kind::channelPre; });
    const ChainImporter importer (host.catalog());
    int missing = 0, unsupported = 0;
    for (const auto& strip : document.strips)
        for (const auto& e : strip.effects)
        {
            const auto presence = importer.presenceOf (e);
            missing     += presence == EffectPresence::missing ? 1 : 0;
            unsupported += presence == EffectPresence::unsupported ? 1 : 0;
        }
    summary = document.isProject ? plural (document.numEffects(), "VST", "VST") + " sur " + plural ((int) document.strips.size(), "piste", "pistes") : plural (document.numEffects(), "effet", "effets");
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
        rows.push_back (std::make_unique<StripRow> (strip, importer, console, document));
        rows.back()->sendTo (suggestion (console.state(), strip, document));
        rows.back()->onChange = [this] { updateButton(); resized(); };
        list.addAndMakeVisible (*rows.back());
    }

    viewport.setViewedComponent (&list, false);
    viewport.setScrollBarsShown (true, false);
    replace.setToggleState (true, juce::dontSendNotification);
    replace.setTooltip (utf8 ("Coché : la chaîne prend la place des effets de la voie, avant et après son fader. Décoché : elle s'ajoute à la suite."));
    inOrder.setTooltip (utf8 ("La première piste sur la première voie, la deuxième sur la deuxième... Vous pouvez ensuite tout changer."));
    inOrder.onClick = [this] { spread(); };
    nowhere.onClick = [this] { for (auto& row : rows) row->sendTo (std::nullopt); };
    setTinted (confirm, colour::confirm);
    confirm.onClick = [this] { load(); };
    cancel.onClick  = [this] { if (onCancel) onCancel(); };
    for (auto* child : std::initializer_list<juce::Component*> { &viewport, &replace, &cancel, &confirm })
        addAndMakeVisible (child);
    for (auto* child : { &inOrder, &nowhere })
        document.isProject ? addAndMakeVisible (child) : addChildComponent (child);
    setWantsKeyboardFocus (true);

    constexpr int width = 700;
    int height = kHeader + (document.isProject ? kTools : 0) + kFooter + kMargin;
    for (auto& row : rows)
        height += row->heightFor (width - 2 * kMargin) + 8;
    setSize (width, juce::jlimit (240, 620, height));
    updateButton();
}

ChainPanel::~ChainPanel() = default;

void ChainPanel::updateButton()
{
    confirm.setEnabled (std::ranges::any_of (rows, [] (const auto& row) { return row->loadsSomething(); }));
}

void ChainPanel::spread()
{
    size_t next = 0;
    for (auto& row : rows)
    {
        std::optional<RackId> rack;
        if (row->strip.isMaster)
            rack = { RackId::Kind::master, 0 };
        else if (next < channels.size())
            rack = channels[next++];
        row->sendTo (rack);
    }
}

void ChainPanel::load()
{
    if (! confirm.isEnabled())
        return;
    const ChainImporter importer (host.catalog());
    std::vector<RackChain> chains;
    for (const auto& row : rows)
        for (auto& chain : row->chains (importer))
            chains.push_back (std::move (chain));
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
    if (document.isProject)
    {
        auto tools = area.removeFromTop (kTools).withHeight (26);
        inOrder.setBounds (tools.removeFromLeft (170));
        tools.removeFromLeft (8);
        nowhere.setBounds (tools.removeFromLeft (110));
    }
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
