#include "AppearancePanel.h"

#include "Backdrop.h"

namespace c1202::ui
{
namespace
{
constexpr int kColumns = 3, kGap = 14, kTop = 46, kImage = 172;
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

// L'image de fond : un aperçu, le choix du fichier et ses trois curseurs.
class AppearancePanel::ImageSection final : public juce::Component
{
public:
    ImageSection (Backdrop& b, std::function<void()> save) : backdrop (b), onSave (std::move (save))
    {
        choose.onClick = [this] { chooseFile(); };
        choose.setTooltip (utf8 ("PNG, JPG, WebP ou GIF. L'image est copiée : vous pouvez ensuite déplacer l'original."));
        clear.onClick = [this] { backdrop.clear(); };
        clear.setTooltip (utf8 ("Revient au fond du thème"));
        status.setFont (font (12.5f));
        status.setJustificationType (juce::Justification::centredLeft);
        status.setMinimumHorizontalScale (0.9f);
        for (auto* child : std::initializer_list<juce::Component*> { &choose, &clear, &status })
            addAndMakeVisible (child);

        const std::array<std::tuple<const char*, const char*, float, float>, 3> looks { {
            { "Flou", "À 0 %, l'image est nette. Plus il est fort, moins elle attire l'œil.", 0.0f, 1.0f },
            { "Assombrir l'image", "Plus elle est sombre, plus les textes se lisent facilement. Avec un thème clair, elle s'éclaircit.", 0.0f, Wallpaper::kMaxDarkness },
            { "Opacité des panneaux", "Baissez-la pour voir l'image à travers les voies.", Wallpaper::kMinOpacity, 1.0f } } };
        for (size_t i = 0; i < rows.size(); ++i)
        {
            const auto& [name, hint, low, high] = looks[i];
            auto& [label, slider] = rows[i];
            label.setText (utf8 (name), juce::dontSendNotification);
            label.setFont (font (13.0f));
            slider.setSliderStyle (juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 22);
            slider.setRange (std::round (low * 100.0), std::round (high * 100.0), 1.0);
            slider.setNumDecimalPlacesToDisplay (0);
            slider.setTextValueSuffix (" %");
            slider.setTitle (utf8 (name));
            slider.setTooltip (utf8 (hint));
            slider.setScrollWheelEnabled (false);
            setThemeColour (slider, juce::Slider::trackColourId, colour::accent);
            setThemeColour (slider, juce::Slider::textBoxTextColourId, colour::silkscreen);
            setThemeColour (slider, juce::Slider::textBoxOutlineColourId, colour::section);
            slider.onValueChange = [this]
            {
                auto look = backdrop.settings();
                look.blur     = (float) rows[0].slider.getValue() / 100.0f;
                look.darkness = (float) rows[1].slider.getValue() / 100.0f;
                look.opacity  = (float) rows[2].slider.getValue() / 100.0f;
                backdrop.adjust (look);
                if (! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) // au clavier ; à la souris, au relâchement
                    onSave();
            };
            slider.onDragEnd = [this] { onSave(); };
            addAndMakeVisible (label);
            addAndMakeVisible (slider);
        }
        refresh();
    }

    void refresh()
    {
        const auto& look = backdrop.settings();
        const bool present = backdrop.picture().isValid();
        const std::array values { look.blur, look.darkness, look.opacity };
        for (size_t i = 0; i < rows.size(); ++i)
        {
            if (! rows[i].slider.isMouseButtonDown())
                rows[i].slider.setValue (std::round (values[i] * 100.0f), juce::dontSendNotification);
            rows[i].slider.setEnabled (present);
            rows[i].label.setEnabled (present);
        }
        clear.setEnabled (! look.image.empty());
        const auto& problem = backdrop.problem();
        setThemeColour (status, juce::Label::textColourId, problem.isEmpty() ? colour::dim : colour::errorText);
        status.setText (problem.isNotEmpty() ? problem : backdrop.isLoading() ? utf8 ("Ouverture de l'image...")
                        : present ? utf8 ("Elle remplit la fenêtre principale.") : utf8 ("Aucune : c'est le fond du thème."), juce::dontSendNotification);
        repaint();
    }

    void resized() override
    {
        auto area = getLocalBounds().withTrimmedTop (28);
        preview = area.removeFromLeft (std::min (area.getWidth() / 3, area.getHeight() * 16 / 9));
        area.removeFromLeft (16);
        auto buttons = area.removeFromTop (28);
        choose.setBounds (buttons.removeFromLeft (160));
        buttons.removeFromLeft (8);
        clear.setBounds (buttons.removeFromLeft (80));
        buttons.removeFromLeft (8);
        status.setBounds (buttons);
        area.removeFromTop (8);
        const int h = std::min (30, area.getHeight() / 3);
        for (auto& [label, slider] : rows)
        {
            auto row = area.removeFromTop (h);
            label.setBounds (row.removeFromLeft (150));
            slider.setBounds (row);
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (colour::silkscreen);
        g.setFont (font (15.0f, true));
        g.drawText ("Image de fond", getLocalBounds().removeFromTop (22), juce::Justification::centredLeft);
        const auto frame = preview.toFloat().reduced (0.5f);
        juce::Path outline;
        outline.addRoundedRectangle (frame, 6.0f);
        if (const auto& picture = backdrop.picture(); picture.isValid())
        {
            const juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (outline);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (picture, frame, juce::RectanglePlacement::fillDestination);
        }
        else
        {
            g.setColour (colour::groove);
            g.fillPath (outline);
            g.setColour (colour::readable (colour::groove, colour::dim));
            g.setFont (font (12.5f));
            g.drawText (utf8 ("Fond du thème"), preview, juce::Justification::centred);
        }
        g.setColour (colour::line);
        g.strokePath (outline, juce::PathStrokeType (1.0f));
    }

private:
    void chooseFile()
    {
        const auto pictures = juce::File::getSpecialLocation (juce::File::userPicturesDirectory);
        chooser = std::make_unique<juce::FileChooser> (utf8 ("Choisir une image de fond"), pictures.isDirectory() ? pictures : juce::File::getSpecialLocation (juce::File::userHomeDirectory), Backdrop::patterns());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c)
        {
            if (const auto file = c.getResult(); file.existsAsFile())
                backdrop.choose (file);
        });
    }

    struct Row { juce::Label label; juce::Slider slider; };

    Backdrop& backdrop;
    std::function<void()> onSave;
    juce::TextButton choose { utf8 ("Choisir une image...") }, clear { "Retirer" };
    juce::Label status;
    std::array<Row, 3> rows;
    juce::Rectangle<int> preview;
    std::unique_ptr<juce::FileChooser> chooser;
};

AppearancePanel::AppearancePanel (int current, std::function<void (int)> onChoose, Backdrop& backdrop, std::function<void()> onSave)
{
    image = std::make_unique<ImageSection> (backdrop, std::move (onSave));
    addAndMakeVisible (*image);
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

void AppearancePanel::refresh() { image->refresh(); }

void AppearancePanel::resized()
{
    auto area = getLocalBounds().withTrimmedTop (kTop);
    image->setBounds (area.removeFromBottom (kImage));
    area.removeFromBottom (kGap);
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
    g.drawText (utf8 ("Un clic l'applique à toute l'application. Pour choisir vos propres couleurs, ouvrez la page Couleurs."), area.removeFromTop (18), juce::Justification::centredLeft);
}
} // namespace c1202::ui
