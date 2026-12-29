#include "Theme.h"

#include <Assets.h>

namespace c1202::ui
{
namespace
{
using Roles = std::array<colour::Role*, kNumThemeRoles>;
Roles& roles()
{
    static Roles all {};
    return all;
}

constexpr const char* kRoleProperty = "theme-"; // suivi du numéro de la couleur de JUCE
const juce::Identifier kPlaceProperty { "colour-place" };

// Les couleurs en service, partout puis dans chaque colonne de la console.
std::array<Palette, (size_t) kNumColourPlaces + 1>& palettes()
{
    static std::array<Palette, (size_t) kNumColourPlaces + 1> all = [] { std::array<Palette, (size_t) kNumColourPlaces + 1> p; p.fill (themePalette (0)); return p; }();
    return all;
}
juce::Colour colourAt (ThemeRole role, int place) { return juce::Colour (0xff000000 | colourOf (palettes()[(size_t) (place + 1)], role)); }

int placeOf (const juce::Component* component)
{
    for (; component != nullptr; component = component->getParentComponent())
        if (const auto* place = component->getProperties().getVarPointer (kPlaceProperty))
            return (int) *place;
    return kWholeApp;
}

void refreshColours (juce::Component& component, int place)
{
    if (const auto* own = component.getProperties().getVarPointer (kPlaceProperty))
        place = (int) *own;
    // Les couleurs à remettre sont lues d'abord : setColour() modifie cette même liste de propriétés.
    std::vector<std::pair<int, int>> bound;
    const auto& properties = component.getProperties();
    for (int i = 0; i < properties.size(); ++i)
        if (const auto name = properties.getName (i).toString(); name.startsWith (kRoleProperty))
            bound.emplace_back (name.fromLastOccurrenceOf ("-", false, false).getIntValue(), (int) properties.getValueAt (i));
    for (const auto& [id, role] : bound)
        component.setColour (id, colourAt ((ThemeRole) role, place));
    if (auto* editor = dynamic_cast<juce::TextEditor*> (&component)) // garde la couleur du moment où le texte a été écrit
    {
        editor->applyColourToAllText (editor->findColour (juce::TextEditor::textColourId));
        editor->setTextToShowWhenEmpty (editor->getTextToShowWhenEmpty(), colour::dim);
    }
    for (auto* child : component.getChildren())
        refreshColours (*child, place);
}
} // namespace

// --- Couleurs --------------------------------------------------------------------------------
colour::Role::Role (ThemeRole r) : role (r), value (0xff000000 | colourOf (themePalette (0), r)) { roles()[(size_t) r] = this; }

const colour::Role& colour::of (ThemeRole role) { return *roles()[(size_t) role]; }

namespace
{
bool inPlace = false; // une colonne est en train de se dessiner

void usePlace (int place)
{
    for (auto* role : roles())
        role->value = colourAt (role->role, place);
    inPlace = place != kWholeApp;
}
} // namespace

void colour::setPlace (juce::Component& component, int place) { component.getProperties().set (kPlaceProperty, place); }
void colour::enterPlace (const juce::Component& component) { usePlace (placeOf (&component)); }
void colour::leavePlace()
{
    if (inPlace)
        usePlace (kWholeApp);
}

juce::Colour colour::readable (juce::Colour background, juce::Colour preferred)
{
    const auto wanted = preferred.getARGB() & 0xffffffu;
    const auto best   = readableOn (background.getARGB() & 0xffffffu, wanted);
    return best == wanted ? preferred : juce::Colour (0xff000000 | best).withAlpha (preferred.getAlpha());
}

void setThemeColour (juce::Component& component, int colourId, Tint tint)
{
    const juce::Identifier property (kRoleProperty + juce::String (colourId));
    if (tint.roleIndex() < 0)
        component.getProperties().remove (property);
    else
        component.getProperties().set (property, tint.roleIndex());
    component.setColour (colourId, tint.roleIndex() < 0 ? tint.get() : colourAt ((ThemeRole) tint.roleIndex(), placeOf (&component)));
}

void setTinted (juce::TextButton& button, const colour::Role& background)
{
    setThemeColour (button, juce::TextButton::buttonColourId, background);
    setThemeColour (button, juce::TextButton::textColourOffId, colour::onTint);
}

// --- Apparence générale ----------------------------------------------------------------------
Theme::Theme (int t, const ColourChoices& choices) : theme (t) { setPalette (t, choices); }

void Theme::apply (int wanted, const ColourChoices& choices, std::initializer_list<juce::Component*> hidden)
{
    setPalette (wanted, choices);
    std::vector<juce::Component*> tops (hidden);
    for (int i = 0; i < juce::Desktop::getInstance().getNumComponents(); ++i)
        tops.push_back (juce::Desktop::getInstance().getComponent (i));
    for (auto* top : tops)
    {
        refreshColours (*top, kWholeApp);
        top->sendLookAndFeelChange(); // redessine tout ce qu'il contient
    }
}

void Theme::setPalette (int wanted, const ColourChoices& choices)
{
    theme = juce::jlimit (0, kNumThemes - 1, wanted);
    for (int place = kWholeApp; place < kNumColourPlaces; ++place)
        palettes()[(size_t) (place + 1)] = resolvePalette (theme, choices, place);
    usePlace (kWholeApp);
    const auto onField = colour::readable (colour::field, colour::silkscreen), onSection = colour::readable (colour::section, colour::silkscreen);

    // Ce que JUCE dessine lui-même : d'abord sa palette, puis ce qui s'en écarte ici.
    setColourScheme ({ colour::chassis, colour::field, colour::section, colour::line, colour::silkscreen, colour::accent, colour::ink, colour::accent, colour::silkscreen });
    setColour (juce::ResizableWindow::backgroundColourId, colour::chassis);
    setColour (juce::DocumentWindow::textColourId, colour::silkscreen);
    setColour (juce::TextButton::buttonColourId, colour::button);
    setColour (juce::TextButton::buttonOnColourId, colour::accent);
    setColour (juce::TextButton::textColourOffId, colour::silkscreen);
    setColour (juce::TextButton::textColourOnId, colour::ink);
    setColour (juce::ToggleButton::textColourId, colour::silkscreen);
    setColour (juce::ToggleButton::tickColourId, colour::accentText);
    setColour (juce::ToggleButton::tickDisabledColourId, colour::dim);
    setColour (juce::HyperlinkButton::textColourId, colour::accentText);
    setColour (juce::ComboBox::backgroundColourId, colour::field);
    setColour (juce::ComboBox::outlineColourId, colour::line);
    setColour (juce::ComboBox::textColourId, onField);
    setColour (juce::ComboBox::arrowColourId, colour::readable (colour::field, colour::dim));
    setColour (juce::PopupMenu::backgroundColourId, colour::section);
    setColour (juce::PopupMenu::textColourId, onSection);
    setColour (juce::PopupMenu::headerTextColourId, colour::readable (colour::section, colour::dim));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colour::accent.withAlpha (0.35f));
    setColour (juce::PopupMenu::highlightedTextColourId, onSection);
    setColour (juce::Label::textColourId, colour::silkscreen);
    setColour (juce::TextEditor::backgroundColourId, colour::field);
    setColour (juce::TextEditor::textColourId, onField);
    setColour (juce::TextEditor::outlineColourId, colour::line);
    setColour (juce::TextEditor::focusedOutlineColourId, colour::accent);
    setColour (juce::TextEditor::highlightColourId, colour::accent.withAlpha (0.4f));
    setColour (juce::TextEditor::highlightedTextColourId, onField);
    setColour (juce::CaretComponent::caretColourId, onField);
    setColour (juce::TooltipWindow::backgroundColourId, colour::section);
    setColour (juce::TooltipWindow::textColourId, onSection);
    setColour (juce::TooltipWindow::outlineColourId, colour::line);
    setColour (juce::BubbleComponent::backgroundColourId, colour::section);
    setColour (juce::BubbleComponent::outlineColourId, colour::line);
    setColour (juce::ScrollBar::thumbColourId, colour::line);
    setColour (juce::ListBox::backgroundColourId, colour::field);
    setColour (juce::ListBox::textColourId, onField);
    setColour (juce::TableHeaderComponent::backgroundColourId, colour::section);
    setColour (juce::TableHeaderComponent::textColourId, colour::dim);
    setColour (juce::TableHeaderComponent::outlineColourId, colour::line);
    setColour (juce::TableHeaderComponent::highlightColourId, colour::stripSelected);
    setColour (juce::ProgressBar::foregroundColourId, colour::accent);
    setColour (juce::ProgressBar::backgroundColourId, colour::field);
    setColour (juce::AlertWindow::backgroundColourId, colour::section);
    setColour (juce::AlertWindow::textColourId, onSection);
    setColour (juce::AlertWindow::outlineColourId, colour::line);
}

void Theme::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float position, float start, float end, juce::Slider& slider)
{
    const auto area   = juce::Rectangle<int> (x, y, w, h).toFloat();
    const auto size   = std::min (area.getWidth(), area.getHeight());
    const auto centre = area.getCentre();
    const auto cap    = slider.findColour (juce::Slider::rotarySliderFillColourId);
    const float alpha = slider.isEnabled() ? 1.0f : 0.35f;

    // Graduations sérigraphiées, puis repère de la valeur par défaut.
    g.setColour (colour::dim.withAlpha (0.7f * alpha));
    for (int i = 0; i <= 10; ++i)
    {
        const float angle = start + (end - start) * (float) i / 10.0f;
        const auto outer = centre.getPointOnCircumference (size * 0.49f, angle), inner = centre.getPointOnCircumference (size * (i % 5 == 0 ? 0.41f : 0.44f), angle);
        g.drawLine ({ inner, outer }, i % 5 == 0 ? 1.4f : 0.8f);
    }

    const float r = size * 0.36f;
    const auto body = juce::Rectangle<float> (r * 2, r * 2).withCentre (centre);
    g.setColour (colour::shadow.withAlpha (0.45f * alpha));
    g.fillEllipse (body.translated (0, r * 0.12f).expanded (r * 0.06f));
    g.setGradientFill ({ colour::knobTop.withAlpha (alpha), centre.x, body.getY(), colour::knobBottom.withAlpha (alpha), centre.x, body.getBottom(), false });
    g.fillEllipse (body);

    const auto top = body.reduced (r * 0.26f);
    g.setGradientFill ({ cap.brighter (0.25f).withMultipliedAlpha (alpha), top.getX(), top.getY(), cap.darker (0.35f).withMultipliedAlpha (alpha), top.getRight(), top.getBottom(), false });
    g.fillEllipse (top);

    const float angle = start + (end - start) * position;
    const juce::Line<float> pointer { centre.getPointOnCircumference (r * 0.35f, angle), centre.getPointOnCircumference (r * 0.95f, angle) };
    const float thickness = std::max (1.6f, size * 0.05f);
    g.setColour (colour::ink.withAlpha (0.55f * alpha)); // un liseré : le repère se voit aussi sur un capuchon clair
    g.drawLine (pointer, thickness + 1.6f);
    g.setColour (juce::Colours::white.withAlpha (alpha));
    g.drawLine (pointer, thickness);

    if (slider.hasKeyboardFocus (false))
    {
        g.setColour (colour::accent);
        g.drawEllipse (body.expanded (1.5f), 1.2f);
    }
}

// Le capuchon du fader reste entier aux deux bouts de sa course.
int Theme::getSliderThumbRadius (juce::Slider& slider)
{
    return slider.getSliderStyle() == juce::Slider::LinearVertical ? std::min (23, slider.getHeight() / 4) : LookAndFeel_V4::getSliderThumbRadius (slider);
}

void Theme::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float position, float, float, juce::Slider::SliderStyle style, juce::Slider& slider)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
    if (style != juce::Slider::LinearVertical) // réglages dry/wet et PARAMETER du rack
    {
        const auto track = area.withSizeKeepingCentre (area.getWidth(), 4.0f);
        g.setColour (colour::line);
        g.fillRoundedRectangle (track, 2.0f);
        g.setColour (slider.findColour (juce::Slider::trackColourId).withMultipliedAlpha (slider.isEnabled() ? 1.0f : 0.4f));
        g.fillRoundedRectangle (track.withRight (position), 2.0f);
        g.setColour (colour::silkscreen);
        g.fillEllipse (juce::Rectangle<float> (11.0f, 11.0f).withCentre ({ position, area.getCentreY() }));
        return;
    }

    const auto slot = area.withSizeKeepingCentre (5.0f, area.getHeight() + 28.0f);
    g.setColour (colour::faderSlot);
    g.fillRoundedRectangle (slot, 2.5f);
    g.setColour (colour::line);
    g.drawRoundedRectangle (slot, 2.5f, 0.8f);

    const auto cap = juce::Rectangle<float> (std::min (26.0f, area.getWidth()), 40.0f).withCentre ({ area.getCentreX(), position });
    g.setColour (colour::shadow.withAlpha (0.5f));
    g.fillRoundedRectangle (cap.translated (0, 3.0f), 3.0f);
    const auto tint = slider.findColour (juce::Slider::thumbColourId);
    juce::ColourGradient shade (tint.brighter (0.15f), cap.getX(), cap.getY(), tint.darker (0.55f), cap.getX(), cap.getBottom(), false);
    shade.addColour (0.42, tint.darker (0.25f));
    shade.addColour (0.5, tint.darker (0.75f));
    shade.addColour (0.58, tint.brighter (0.05f));
    g.setGradientFill (shade);
    g.fillRoundedRectangle (cap, 3.0f);
    g.setColour (juce::Colours::white);
    g.fillRect (cap.withSizeKeepingCentre (cap.getWidth(), 2.0f));
    if (slider.hasKeyboardFocus (false))
    {
        g.setColour (colour::accent);
        g.drawRoundedRectangle (cap.expanded (1.0f), 3.0f, 1.2f);
    }
}

void Theme::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& base, bool over, bool down)
{
    const auto area = button.getLocalBounds().toFloat().reduced (0.8f);
    auto fill = base.withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.4f);
    if (down) fill = fill.darker (0.2f);
    else if (over) fill = fill.interpolatedWith (colour::silkscreen, 0.1f); // visible sur fond clair comme sur fond sombre
    g.setGradientFill ({ fill.brighter (0.08f), 0, area.getY(), fill.darker (0.12f), 0, area.getBottom(), false });
    g.fillRoundedRectangle (area, 3.0f);
    g.setColour (button.hasKeyboardFocus (false) ? colour::accent : colour::groove);
    g.drawRoundedRectangle (area, 3.0f, 1.0f);
}

void Theme::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    // Sans les marges de JUCE, trop larges pour les petits boutons d'une tranche.
    g.setFont (getTextButtonFont (button, button.getHeight()));
    const bool on = button.getToggleState();
    const auto text = colour::readable (button.findColour (on ? juce::TextButton::buttonOnColourId : juce::TextButton::buttonColourId), button.findColour (on ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId));
    g.setColour (text.withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.4f));
    g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (3, 1), juce::Justification::centred, 1, 0.8f);
}

void Theme::drawLabel (juce::Graphics& g, juce::Label& label)
{
    const auto back = label.findColour (juce::Label::backgroundColourId);
    g.fillAll (back);
    if (label.isBeingEdited())
        return;
    const auto text = label.findColour (juce::Label::textColourId);
    g.setColour ((back.isOpaque() ? colour::readable (back, text) : text).withMultipliedAlpha (label.isEnabled() ? 1.0f : 0.5f));
    g.setFont (label.getFont());
    const auto area = label.getBorderSize().subtractedFrom (label.getLocalBounds());
    g.drawFittedText (label.getText(), area, label.getJustificationType(), std::max (1, (int) ((float) area.getHeight() / label.getFont().getHeight())), label.getMinimumHorizontalScale());
}

void Theme::drawTableHeaderColumn (juce::Graphics& g, juce::TableHeaderComponent&, const juce::String& name, int, int w, int h, bool over, bool down, int flags)
{
    if (over || down)
        g.fillAll (colour::stripSelected.withAlpha (down ? 1.0f : 0.6f));
    auto area = juce::Rectangle<int> (w, h).reduced (5, 0);
    const bool forwards = (flags & juce::TableHeaderComponent::sortedForwards) != 0;
    if (forwards || (flags & juce::TableHeaderComponent::sortedBackwards) != 0)
    {
        const auto box = area.removeFromRight (12).toFloat().withSizeKeepingCentre (8.0f, 5.0f);
        juce::Path arrow;
        arrow.addTriangle ({ box.getX(), forwards ? box.getBottom() : box.getY() }, { box.getRight(), forwards ? box.getBottom() : box.getY() }, { box.getCentreX(), forwards ? box.getY() : box.getBottom() });
        g.setColour (colour::accentText);
        g.fillPath (arrow);
    }
    g.setColour (colour::dim);
    g.setFont (font (12.0f, true));
    g.drawFittedText (name, area, juce::Justification::centredLeft, 1);
}

// --- Marque ----------------------------------------------------------------------------------
Brand::Brand() : logo (juce::ImageFileFormat::loadFrom (assets::rekamark_png, assets::rekamark_pngSize)) {}

void Brand::drawLogo (juce::Graphics& g, juce::Rectangle<float> area) const
{
    g.setOpacity (1.0f);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (logo, area, juce::RectanglePlacement::centred);
}

void Brand::draw (juce::Graphics& g, juce::Rectangle<int> area) const
{
    const auto text = area.removeFromBottom (area.getHeight() / 4).toFloat();
    drawLogo (g, area.toFloat());

    juce::AttributedString name;
    const auto bold = font (std::min (17.0f, text.getHeight() * 0.85f), true);
    name.append ("REKA ", bold, colour::brandGreen);
    name.append ("ADVANCED", bold, colour::silkscreen);
    name.setJustification (juce::Justification::centred);
    name.setWordWrap (juce::AttributedString::none);
    name.draw (g, text);
}
} // namespace c1202::ui
