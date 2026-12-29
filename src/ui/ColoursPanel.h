// Réglages > Couleurs : une teinte pour toute l'application, puis la couleur de chaque élément, partout ou dans une seule
// colonne de la console. Tout s'applique à mesure que l'on choisit, et s'enregistre.
#pragma once

#include "BoundPanel.h"
#include "control/AppSettings.h"

namespace c1202::ui
{
class ColoursPanel final : public juce::Component, private juce::Timer
{
public:
    ColoursPanel (ConsoleController&, AppSettings&, std::function<void()> onApply, std::function<void()> onSave);
    ~ColoursPanel() override;

    void resized() override;
    void colourChanged() override { refresh(); } // un autre thème, ou une couleur qui en entraîne d'autres
    void visibilityChanged() override;

private:
    class Swatch;
    class Row;

    void timerCallback() override;    // les couleurs choisies à la souris s'appliquent quelques fois par seconde
    void choosePlace (int);
    void edit (std::function<void()>); // change settings.colours, puis applique
    void refresh();
    void layOutRows();

    ConsoleController& console;
    AppSettings& settings;
    std::function<void()> apply, save;
    int place = kWholeApp;
    bool waiting = false;
    juce::Label tintLabel, placeLabel, hint;
    std::unique_ptr<Swatch> tint;
    juce::TextButton noTint { "Retirer" }, resetAll { "Tout remettre" };
    juce::ComboBox places;
    juce::Component list;
    juce::Viewport viewport;
    std::vector<std::unique_ptr<Row>> rows;
    std::array<juce::Label, (size_t) kNumColourGroups> headers;
    Palette palette {}; // celle de l'endroit montré
};
} // namespace c1202::ui
