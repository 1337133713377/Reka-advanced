#include "Toasts.h"

namespace c1202::ui
{
namespace
{
constexpr int kWidth = 380, kMargin = 14, kMostShown = 4, kTickMs = 50;
constexpr float kFadeMs = 180.0f;
} // namespace

class Toasts::Card final : public juce::Component
{
public:
    Card (Kind k, const juce::String& message, const juce::String& actionText, std::function<void()> onAction)
        : text (message), kind (k), remaining (k == Kind::error ? 12000 : actionText.isNotEmpty() ? 10000 : 5000)
    {
        close.setButtonText (utf8 ("✕"));
        close.setTitle ("Fermer ce message");
        close.onClick = [this] { remaining = 0; };
        addAndMakeVisible (close);
        if (actionText.isNotEmpty())
        {
            action.setButtonText (actionText);
            action.onClick = [this, onAction]
            {
                dismiss(); // une seule fois
                juce::MessageManager::callAsync (onAction); // un autre message peut prendre la place de celui-ci
            };
            addAndMakeVisible (action);
        }
        setTitle (text);
        layOut();
        setSize (kWidth, juce::jmax (44, (int) std::ceil (layout.getHeight()) + 24));
        setAlpha (0.0f);
    }

    void dismiss()
    {
        remaining = 0;
        action.setEnabled (false);
    }

    // Rend faux une fois effacé.
    bool advance()
    {
        if (remaining > 0 && ! isMouseOver (true) && ! hasKeyboardFocus (true))
            remaining -= kTickMs;
        shown = juce::jlimit (0.0f, 1.0f, shown + (remaining > 0 ? 1.0f : -1.0f) * (float) kTickMs / kFadeMs);
        setAlpha (shown);
        return remaining > 0 || shown > 0.0f;
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (8);
        close.setBounds (area.removeFromRight (24).withSizeKeepingCentre (24, 24));
        area.removeFromRight (4);
        if (action.isVisible())
            action.setBounds (area.removeFromRight (kActionWidth).withSizeKeepingCentre (kActionWidth, 26));
    }

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced (3.0f);
        juce::Path card;
        card.addRoundedRectangle (area, 5.0f);
        juce::DropShadow (colour::shadow.withAlpha (0.5f), 6, { 0, 2 }).drawForPath (g, card);
        g.setColour (colour::section);
        g.fillPath (card);
        g.setColour (colour::line);
        g.strokePath (card, juce::PathStrokeType (1.0f));
        g.setColour (kind == Kind::success ? colour::ledGreen : kind == Kind::warning ? colour::ledYellow : kind == Kind::error ? colour::ledRed : colour::accent);
        g.fillRoundedRectangle (area.withWidth (5.0f), 2.5f);
        layout.draw (g, { 16.0f, 0.0f, textWidth(), (float) getHeight() });
    }
    void lookAndFeelChanged() override { layOut(); }

private:
    static constexpr int kActionWidth = 84;
    float textWidth() const { return (float) (kWidth - 16 - 8 - 32 - (action.isVisible() ? kActionWidth + 6 : 0)); }
    void layOut()
    {
        juce::AttributedString s;
        s.append (text, font (13.5f), colour::silkscreen);
        s.setJustification (juce::Justification::centredLeft);
        layout.createLayout (s, textWidth());
    }

    const juce::String text;
    const Kind kind;
    int remaining; // millisecondes
    float shown = 0.0f;
    juce::TextLayout layout;
    juce::TextButton action, close;
};

Toasts::Toasts()
{
    setInterceptsMouseClicks (false, true);
    setAlwaysOnTop (true); // devant ses voisins, quel que soit l'ordre d'arrivée
}
Toasts::~Toasts() = default;

void Toasts::show (Kind kind, const juce::String& text, const juce::String& action, std::function<void()> onAction)
{
    if (cards.size() >= (size_t) kMostShown)
        cards.erase (cards.begin());
    cards.push_back (std::make_unique<Card> (kind, text, action, std::move (onAction)));
    addAndMakeVisible (*cards.back());
    arrange();
    setVisible (true);
    startTimer (kTickMs);
    juce::AccessibilityHandler::postAnnouncement (text, kind == Kind::error ? juce::AccessibilityHandler::AnnouncementPriority::high : juce::AccessibilityHandler::AnnouncementPriority::medium);
}

void Toasts::arrange()
{
    int bottom = getHeight() - kMargin;
    for (auto it = cards.rbegin(); it != cards.rend(); ++it)
    {
        auto& card = **it;
        card.setTopLeftPosition (getWidth() - kMargin - card.getWidth(), bottom - card.getHeight());
        bottom = card.getY() - 6;
    }
}

void Toasts::timerCallback()
{
    const auto before = cards.size();
    std::erase_if (cards, [] (const auto& card) { return ! card->advance(); });
    if (cards.size() != before)
        arrange();
    if (cards.empty())
    {
        stopTimer();
        setVisible (false);
    }
}

void Toasts::dismissAll()
{
    for (auto& card : cards)
        card->dismiss();
}
} // namespace c1202::ui
