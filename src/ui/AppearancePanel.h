// Réglages > Apparence : les thèmes, chacun montré avec ses propres couleurs, et l'image de fond de la fenêtre. Tout
// s'applique aussitôt et s'enregistre.
#pragma once

#include "Theme.h"

namespace c1202::ui
{
class Backdrop;

class AppearancePanel final : public juce::Component
{
public:
    AppearancePanel (int currentTheme, std::function<void (int)> onChoose, Backdrop&, std::function<void()> onSave);
    ~AppearancePanel() override;
    void refresh(); // l'image de fond, ou son état, a changé
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    class Card;
    class ImageSection;
    std::vector<std::unique_ptr<Card>> cards;
    std::unique_ptr<ImageSection> image;
};
} // namespace c1202::ui
