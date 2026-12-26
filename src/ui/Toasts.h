// Messages brefs, en bas à droite d'une fenêtre : ce qui vient de se passer, et de quoi revenir en arrière. Ils s'en vont
// d'eux-mêmes, sauf quand la souris est dessus.
#pragma once

#include "Theme.h"

namespace c1202::ui
{
class Toasts final : public juce::Component, private juce::Timer
{
public:
    enum class Kind { info, success, warning, error };

    Toasts();
    ~Toasts() override;

    void show (Kind, const juce::String& text, const juce::String& action = {}, std::function<void()> onAction = {});
    void dismissAll(); // ce qu'ils proposaient n'a plus de sens
    void resized() override { arrange(); }

private:
    class Card;
    void arrange();
    void timerCallback() override;

    std::vector<std::unique_ptr<Card>> cards; // le plus récent en dernier, tout en bas
};
} // namespace c1202::ui
