#include "AppearancePanel.h"

namespace c1202::ui
{
namespace
{
constexpr int kColumns = 3, kGap = 14, kTop = 46;
}

// Une petite console dessinée avec les couleurs du thème, pas avec celles du thème en service.
class AppearancePanel::Card final : public juce::Button
{
public:
    explicit Card (int t) : juce::Button (utf8 (themes()[(size_t) t].name)), theme (t)
    {
        setClickingTogglesState (true);
        setRadioGroupId (1);
        setTooltip (utf8 (themes()[(size_t) t].description));
        setDescription (utf8 (themes()[(size_t) t].description));
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        using R = ThemeRole;
        const auto& info = themes()[(size_t) theme];
        const auto c = [this] (R role) { return juce::Colour (0xff000000 | colourOf (themePalette (theme), role)); };
        const auto area = getLocalBounds().toFloat().reduced (3.0f);
        juce::Path outline;
        outline.addRoundedRectangle (area, 7.0f);
        juce::DropShadow (colour::shadow.withAlpha (over ? 0.55f : 0.35f), over ? 8 : 5, { 0, 2 }).drawForPath (g, outline);
        {
            const juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (outline);
            g.fillAll (c (R::chassis));
            auto preview = area;
            auto caption = preview.removeFromBottom (54.0f);

            auto bar = preview.removeFromTop (16.0f).reduced (6.0f, 3.0f); // barre d'outils
            for (const auto role : { R::button, R::accent, R::danger })
            {
                g.setColour (c (role));
                g.fillRoundedRectangle (bar.removeFromLeft (26.0f), 2.0f);
                bar.removeFromLeft (4.0f);
            }
            preview.reduce (6.0f, 0.0f);
            const float w = preview.getWidth() / 4.0f;
            for (int i = 0; i < 4; ++i) // quatre tranches
            {
                const auto strip = preview.withX (preview.getX() + (float) i * w).withWidth (w - 3.0f).withTrimmedBottom (6.0f);
                g.setColour (c (i == 1 ? R::stripSelected : i % 2 == 0 ? R::strip : R::stripAlt));
                g.fillRect (strip);
                g.setColour (c (i == 3 ? R::tintMaster : i == 2 ? R::tintFx : R::deckA));
                g.fillRect (strip.withHeight (3.0f));
                const auto knob = juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ strip.getCentreX(), strip.getY() + 15.0f });
                g.setColour (c (R::knobBottom));
                g.fillEllipse (knob);
                g.setColour (c (i == 2 ? R::knobFx : R::knobEq));
                g.fillEllipse (knob.reduced (3.5f));
                const auto effect = juce::Rectangle<float> (strip.getX() + 3.0f, strip.getY() + 26.0f, strip.getWidth() - 6.0f, 7.0f);
                g.setColour (c (R::effectOn));
                g.fillRect (effect);
                const float bottom = strip.getBottom() - 4.0f, height = std::max (0.0f, bottom - effect.getBottom() - 5.0f), x = strip.getCentreX();
                g.setColour (c (R::faderSlot));
                g.fillRect (x - 6.0f, bottom - height, 2.5f, height);
                g.setColour (c (i == 3 ? R::masterCap : R::faderCap));
                g.fillRoundedRectangle (juce::Rectangle<float> (11.0f, 8.0f).withCentre ({ x - 4.7f, bottom - height * (0.35f + 0.13f * (float) i) }), 1.5f);
                const float level = height * (0.8f - 0.12f * (float) i);
                g.setColour (c (R::screen));
                g.fillRect (x + 5.0f, bottom - height, 4.0f, height);
                g.setColour (c (R::ledGreen));
                g.fillRect (x + 5.0f, bottom - level, 4.0f, level);
                g.setColour (c (R::ledYellow));
                g.fillRect (x + 5.0f, bottom - level, 4.0f, height * 0.12f);
            }

            g.setColour (c (R::section));
            g.fillRect (caption);
            g.setColour (c (R::line));
            g.fillRect (caption.withHeight (1.0f));
            caption = caption.reduced (10.0f, 5.0f);
            if (getToggleState())
            {
                g.setColour (c (R::accentText));
                g.setFont (font (16.0f, true));
                g.drawText (utf8 ("✓"), caption.withLeft (caption.getRight() - 20.0f).withHeight (18.0f), juce::Justification::centredRight);
            }
            g.setColour (c (R::text));
            g.setFont (font (14.0f, true));
            g.drawText (utf8 (info.name), caption.removeFromTop (17.0f), juce::Justification::centredLeft);
            g.setColour (c (R::dim));
            g.setFont (font (11.5f));
            g.drawFittedText (utf8 (info.description), caption.toNearestInt(), juce::Justification::topLeft, 2, 0.9f);
        }
        const bool chosen = getToggleState(), focused = hasKeyboardFocus (false);
        g.setColour (chosen || focused ? colour::accent : colour::line);
        g.strokePath (outline, juce::PathStrokeType (chosen ? 3.0f : focused || over ? 2.0f : 1.0f));
    }

    const int theme;
};

AppearancePanel::AppearancePanel (int current, std::function<void (int)> onChoose)
{
    for (int t = 0; t < kNumThemes; ++t)
    {
        cards.push_back (std::make_unique<Card> (t));
        auto& card = *cards.back();
        card.setToggleState (t == current, juce::dontSendNotification);
        card.onClick = [t, onChoose] { onChoose (t); };
        addAndMakeVisible (card);
    }
}

AppearancePanel::~AppearancePanel() = default;

void AppearancePanel::resized()
{
    auto area = getLocalBounds().withTrimmedTop (kTop);
    const int rows = (kNumThemes + kColumns - 1) / kColumns;
    const int w = (area.getWidth() - (kColumns - 1) * kGap) / kColumns, h = std::min (230, (area.getHeight() - (rows - 1) * kGap) / rows);
    for (size_t i = 0; i < cards.size(); ++i)
        cards[i]->setBounds (area.getX() + (int) i % kColumns * (w + kGap), area.getY() + (int) i / kColumns * (h + kGap), w, h);
}

void AppearancePanel::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().removeFromTop (kTop);
    g.setColour (colour::silkscreen);
    g.setFont (font (15.0f, true));
    g.drawText (utf8 ("Thème"), area.removeFromTop (20), juce::Justification::centredLeft);
    g.setColour (colour::dim);
    g.setFont (font (12.5f));
    g.drawText (utf8 ("Un clic l'applique à toute l'application. Votre choix est enregistré et revient à chaque ouverture."), area.removeFromTop (18), juce::Justification::centredLeft);
}
} // namespace c1202::ui
