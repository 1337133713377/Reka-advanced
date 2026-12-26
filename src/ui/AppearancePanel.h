// Réglages > Apparence : les thèmes, chacun montré avec ses propres couleurs. Un clic l'applique partout et l'enregistre.
#pragma once

#include "Theme.h"

namespace c1202::ui
{
class AppearancePanel final : public juce::Component
{
public:
    AppearancePanel (int currentTheme, std::function<void (int)> onChoose);
    ~AppearancePanel() override;
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    class Card;
    std::vector<std::unique_ptr<Card>> cards;
};
} // namespace c1202::ui
