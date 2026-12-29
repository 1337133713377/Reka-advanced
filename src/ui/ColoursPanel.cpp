#include "ColoursPanel.h"

#include "MediaUi.h"

#include <juce_gui_extra/juce_gui_extra.h>

namespace c1202::ui
{
namespace
{
constexpr int kRow = 30, kHeader = 30, kColumnGap = 24, kTop = 104, kBottom = 40;

std::uint32_t rgb (juce::Colour colour) { return colour.getARGB() & 0xffffffu; }

juce::String placeName (const ConsoleController& console, int place)
{
    if (place == kWholeApp)
        return "Toute l'application";
    if (place == kMasterColumn)
        return "L MIX R";
    if (place >= kFirstFxColumn)
        return "FX " + juce::String (place - kFirstFxColumn + 1);
    return destinationName (place) + (place < kUsbColumn ? customName (console, place) : juce::String());
}

// La bulle où l'on choisit : le nuancier, le code de la couleur, et celles du thème en un clic.
class Chooser final : public juce::Component, private juce::ChangeListener
{
public:
    Chooser (juce::Colour current, std::function<void (juce::Colour)> onPick) : pick (std::move (onPick))
    {
        selector.setCurrentColour (current, juce::dontSendNotification);
        selector.addChangeListener (this);
        setThemeColour (selector, juce::ColourSelector::backgroundColourId, colour::section);
        addAndMakeVisible (selector);
        for (const auto role : { ThemeRole::accent, ThemeRole::ledGreen, ThemeRole::ledYellow, ThemeRole::ledRed, ThemeRole::ledBlue, ThemeRole::tintUsb, ThemeRole::deckA, ThemeRole::deckB,
                                 ThemeRole::knobFx, ThemeRole::text, ThemeRole::button, ThemeRole::chassis })
            ready.push_back (colour::of (role));
        setSize (280, 316);
    }
    ~Chooser() override { selector.removeChangeListener (this); }

    void resized() override { selector.setBounds (getLocalBounds().withTrimmedBottom (28)); }
    void paint (juce::Graphics& g) override
    {
        for (size_t i = 0; i < ready.size(); ++i)
        {
            const auto box = place (i).toFloat().reduced (2.0f);
            g.setColour (ready[i]);
            g.fillRoundedRectangle (box, 3.0f);
            g.setColour (colour::line);
            g.drawRoundedRectangle (box, 3.0f, 1.0f);
        }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        for (size_t i = 0; i < ready.size(); ++i)
            if (place (i).contains (e.getPosition()))
                selector.setCurrentColour (ready[i]); // prévient, comme un choix dans le nuancier
    }

private:
    juce::Rectangle<int> place (size_t i) const
    {
        const auto row = getLocalBounds().removeFromBottom (26).reduced (4, 0);
        const int w = row.getWidth() / (int) ready.size();
        return row.withWidth (w).translated ((int) i * w, 0);
    }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { pick (selector.getCurrentColour().withAlpha (1.0f)); }

    juce::ColourSelector selector { juce::ColourSelector::showColourAtTop | juce::ColourSelector::editableColour | juce::ColourSelector::showColourspace };
    std::vector<juce::Colour> ready; // figées : elles ne bougent pas pendant qu'on choisit
    std::function<void (juce::Colour)> pick;
};
} // namespace

// Un carré de couleur et son code. Un point : couleur choisie, et non celle du thème.
class ColoursPanel::Swatch final : public juce::Button
{
public:
    Swatch (const juce::String& what, std::function<void (juce::Colour)> onPick) : juce::Button (what), pick (std::move (onPick))
    {
        setTooltip (what + utf8 (" : cliquez pour choisir la couleur"));
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        onClick = [this] { juce::CallOutBox::launchAsynchronously (std::make_unique<Chooser> (colour, pick), getScreenBounds(), nullptr); };
    }
    void show (juce::Colour c, bool isOwn)
    {
        if (c == colour && isOwn == own)
            return;
        colour = c;
        own    = isOwn;
        setTitle (getName() + " : " + utf8 (toHexColour (rgb (c))));
        repaint();
    }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto area = getLocalBounds().toFloat().reduced (1.5f);
        g.setColour (colour);
        g.fillRoundedRectangle (area, 4.0f);
        g.setColour (hasKeyboardFocus (false) || over ? ui::colour::accent : ui::colour::line);
        g.drawRoundedRectangle (area, 4.0f, hasKeyboardFocus (false) || over ? 2.0f : 1.0f);
        g.setColour (ui::colour::readable (colour, colour));
        g.setFont (font (11.5f, own));
        g.drawText (utf8 (toHexColour (rgb (colour))), area, juce::Justification::centred);
    }

private:
    juce::Colour colour;
    bool own = false;
    std::function<void (juce::Colour)> pick;
};

class ColoursPanel::Row final : public juce::Component
{
public:
    Row (ColoursPanel& o, const ColourElement& e)
        : element (e), owner (o), swatch (utf8 (e.name), [safe = SafePointer (this)] (juce::Colour c) { if (safe != nullptr) safe->choose (c); })
    {
        label.setFont (font (13.0f));
        label.setMinimumHorizontalScale (0.8f);
        label.setInterceptsMouseClicks (false, false);
        reset.onClick = [this] { owner.edit ([this] { owner.settings.colours.chosen.erase (key()); }); };
        for (auto* child : std::initializer_list<juce::Component*> { &label, &swatch, &reset })
            addAndMakeVisible (child);
    }
    void refresh()
    {
        const auto& chosen = owner.settings.colours.chosen;
        const bool own     = chosen.contains (key());
        swatch.show (juce::Colour (0xff000000 | colourOf (owner.palette, element.roleIn (owner.place))), own);
        reset.setVisible (own);
        reset.setTooltip (utf8 (owner.place == kWholeApp ? "Reprendre la couleur du thème" : "Comme dans toute l'application"));
        const bool hard = own && isHardToRead (owner.palette, element.role, owner.place);
        label.setText (utf8 (element.name) + (hard ? utf8 ("  — peu lisible") : juce::String()), juce::dontSendNotification);
        setThemeColour (label, juce::Label::textColourId, hard ? colour::warnText : colour::silkscreen);
    }
    void resized() override
    {
        auto area = getLocalBounds().reduced (0, 2);
        reset.setBounds (area.removeFromRight (62));
        area.removeFromRight (4);
        swatch.setBounds (area.removeFromRight (84));
        label.setBounds (area);
    }
    const ColourElement& element;

private:
    std::string key() const { return ColourChoices::key (element, owner.place); }
    void choose (juce::Colour c) { owner.edit ([&] { owner.settings.colours.chosen[key()] = rgb (c); }); }

    ColoursPanel& owner;
    juce::Label label;
    Swatch swatch;
    juce::TextButton reset { utf8 ("Défaut") };
};

ColoursPanel::ColoursPanel (ConsoleController& c, AppSettings& s, std::function<void()> onApply, std::function<void()> onSave)
    : console (c), settings (s), apply (std::move (onApply)), save (std::move (onSave))
{
    tintLabel.setText (utf8 ("Teinte de toute l'application"), juce::dontSendNotification);
    placeLabel.setText (utf8 ("Couleur de chaque élément dans"), juce::dontSendNotification);
    for (auto* label : { &tintLabel, &placeLabel })
        label->setFont (font (14.0f, true));
    hint.setFont (font (12.5f));
    hint.setMinimumHorizontalScale (0.85f);
    setThemeColour (hint, juce::Label::textColourId, colour::dim);
    hint.setText (utf8 ("Ce que vous ne choisissez pas suit le thème. La couleur d'une colonne passe avant celle de toute l'application."), juce::dontSendNotification);

    tint = std::make_unique<Swatch> (utf8 ("Teinte de toute l'application"), [safe = SafePointer (this)] (juce::Colour colour)
    {
        if (safe != nullptr)
            safe->edit ([&] { safe->settings.colours.tint = rgb (colour); });
    });
    noTint.setTooltip (utf8 ("Revenir aux couleurs du thème"));
    noTint.onClick = [this] { edit ([this] { settings.colours.tint.reset(); }); };
    resetAll.setTooltip (utf8 ("Retirer la teinte et toutes les couleurs choisies, dans toutes les colonnes"));
    resetAll.onClick = [this]
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon).withTitle (utf8 ("Reprendre les couleurs du thème ?"))
                                          .withMessage (utf8 ("La teinte et toutes les couleurs que vous avez choisies seront oubliées.")).withButton ("Tout remettre", 1).withButton ("Annuler", 0).withAssociatedComponent (this),
                                      [safe = SafePointer (this)] (int answer) { if (safe != nullptr && answer == 1) safe->edit ([&] { safe->settings.colours = {}; }); });
    };
    places.setTitle (utf8 ("Où appliquer les couleurs"));
    places.onChange = [this] { choosePlace (places.getSelectedId() - 2); };
    viewport.setViewedComponent (&list, false);
    viewport.setScrollBarsShown (true, false);
    for (size_t group = 0; group < headers.size(); ++group)
    {
        headers[group].setText (utf8 (colourGroupName ((ColourGroup) group)), juce::dontSendNotification);
        headers[group].setFont (font (13.5f, true));
        headers[group].setBorderSize ({ 1, 0, 1, 0 });
        setThemeColour (headers[group], juce::Label::textColourId, colour::accentText);
        list.addChildComponent (headers[group]);
    }
    for (auto* child : std::initializer_list<juce::Component*> { &tintLabel, tint.get(), &noTint, &placeLabel, &places, &hint, &viewport, &resetAll })
        addAndMakeVisible (child);
    choosePlace (kWholeApp);
}

ColoursPanel::~ColoursPanel()
{
    if (isTimerRunning()) // fermée avant l'enregistrement
        save();
}

void ColoursPanel::visibilityChanged()
{
    if (! isVisible())
        return;
    places.clear (juce::dontSendNotification); // les voies ont pu changer de nom
    const auto& state = console.state();
    for (int p = kWholeApp; p < kNumColourPlaces; ++p)
        if (p == place || p > kUsbColumn || p == kWholeApp || ! isInternalStrip (console, p == kUsbColumn ? state.usbReturn.strip : state.channels[(size_t) p].strip))
            places.addItem (placeName (console, p), p + 2);
    places.setSelectedId (place + 2, juce::dontSendNotification);
}

void ColoursPanel::choosePlace (int wanted)
{
    place = wanted;
    rows.clear();
    for (const auto& element : colourElements())
        if (element.isIn (place))
        {
            rows.push_back (std::make_unique<Row> (*this, element));
            list.addAndMakeVisible (*rows.back());
        }
    layOutRows();
    refresh();
    viewport.setViewPosition (0, 0);
}

void ColoursPanel::edit (std::function<void()> change)
{
    change();
    refresh();
    waiting = true;
    if (! isTimerRunning())
        startTimer (60);
}

void ColoursPanel::timerCallback()
{
    if (! std::exchange (waiting, false))
    {
        stopTimer();
        return save(); // une fois le geste fini
    }
    apply();
}

void ColoursPanel::refresh()
{
    palette = resolvePalette (themeFromId (settings.theme), settings.colours, place);
    tint->show (juce::Colour (0xff000000 | settings.colours.tint.value_or (colourOf (palette, ThemeRole::accent))), settings.colours.tint.has_value());
    noTint.setVisible (settings.colours.tint.has_value());
    resetAll.setEnabled (! settings.colours.empty());
    for (auto& row : rows)
        row->refresh();
}

void ColoursPanel::layOutRows()
{
    const int width = viewport.getWidth() - viewport.getScrollBarThickness() - 6, w = (width - kColumnGap) / 2;
    if (w <= 0)
        return;
    int y = 0;
    for (int group = 0; group < kNumColourGroups; ++group)
    {
        std::vector<Row*> members;
        for (auto& row : rows)
            if (row->element.group == (ColourGroup) group)
                members.push_back (row.get());
        headers[(size_t) group].setVisible (! members.empty());
        if (members.empty())
            continue;
        headers[(size_t) group].setBounds (0, y, width, kHeader);
        y += kHeader;
        const int half = ((int) members.size() + 1) / 2;
        for (int i = 0; i < (int) members.size(); ++i) // de haut en bas, puis la seconde colonne
            members[(size_t) i]->setBounds (i < half ? 0 : w + kColumnGap, y + (i < half ? i : i - half) * kRow, w, kRow);
        y += half * kRow + 8;
    }
    list.setSize (width, y);
}

void ColoursPanel::resized()
{
    auto area = getLocalBounds();
    auto top  = area.removeFromTop (kTop);
    auto line = top.removeFromTop (30);
    tintLabel.setBounds (line.removeFromLeft (230));
    tint->setBounds (line.removeFromLeft (110).reduced (0, 1));
    line.removeFromLeft (8);
    noTint.setBounds (line.removeFromLeft (80).reduced (0, 1));
    top.removeFromTop (8);
    line = top.removeFromTop (30);
    placeLabel.setBounds (line.removeFromLeft (230));
    places.setBounds (line.removeFromLeft (260).reduced (0, 1));
    hint.setBounds (top.removeFromTop (26));
    auto bottom = area.removeFromBottom (kBottom);
    resetAll.setBounds (bottom.removeFromRight (140).withSizeKeepingCentre (140, 28));
    viewport.setBounds (area);
    layOutRows();
}
} // namespace c1202::ui
