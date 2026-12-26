// Réglages > À propos : la version, les auteurs, ce que la licence permet et interdit, et les textes complets. Ces textes
// sont ceux des fichiers LICENSE et LICENCES-TIERCES.md, embarqués à la compilation : un seul endroit à tenir à jour.
#pragma once

#include "Theme.h"

namespace c1202::ui
{
class AboutPanel final : public juce::Component
{
public:
    explicit AboutPanel (const juce::String& version);
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    void showText (bool thirdParty);

    juce::SharedResourcePointer<Brand> brand;
    const juce::String version;
    std::array<juce::HyperlinkButton, 4> links;
    juce::TextButton licence { "Licence" }, thirdParty { "Composants tiers" }, copy { "Copier" };
    juce::TextEditor text;
    juce::Rectangle<int> header, allowed, forbidden;
};
} // namespace c1202::ui
