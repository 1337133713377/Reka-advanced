#include "AboutPanel.h"

#include <Assets.h>

namespace c1202::ui
{
namespace
{
struct Link { const char* label; const char* url; };
constexpr std::array<Link, 4> kLinks { {
    { "Dépôt de REKA Advanced", "https://github.com/1337133713377/reka-advanced" },
    { "Versions officielles", "https://github.com/1337133713377/reka-advanced/releases" },
    { "Demander une autorisation", "https://github.com/1337133713377/reka-advanced/issues" },
    { "REKA", "https://github.com/1337133713377/reka" },
} };

constexpr std::array kAllowed {
    "L'utiliser gratuitement, sur tous vos PC, même pour un usage commercial",
    "Lire le code, et le compiler pour votre usage personnel",
    "Proposer des modifications par pull request",
    "Partager vos scènes, vos .reka, vos captures et vos vidéos",
};
constexpr std::array kForbidden {
    "Reprendre le code, l'interface ou les images dans un autre logiciel",
    "Le distribuer ailleurs que par les versions officielles",
    "Publier, vendre ou louer un logiciel dérivé",
    "Utiliser le nom ou le logo REKA pour autre chose",
};

template <size_t N>
void drawRights (juce::Graphics& g, juce::Rectangle<int> area, const char* title, const char* mark, const colour::Role& tint, const std::array<const char*, N>& lines)
{
    g.setColour (colour::section);
    g.fillRoundedRectangle (area.toFloat(), 5.0f);
    area = area.reduced (12, 8);
    g.setColour (colour::silkscreen);
    g.setFont (font (13.0f, true));
    g.drawText (utf8 (title), area.removeFromTop (20), juce::Justification::centredLeft);
    const int row = area.getHeight() / (int) N;
    for (const auto* line : lines)
    {
        auto place = area.removeFromTop (row);
        g.setColour (tint);
        g.setFont (font (14.0f, true));
        g.drawText (utf8 (mark), place.removeFromLeft (20), juce::Justification::centredLeft);
        g.setColour (colour::silkscreen);
        g.setFont (font (12.5f));
        g.drawFittedText (utf8 (line), place, juce::Justification::centredLeft, 2, 0.9f);
    }
}
} // namespace

AboutPanel::AboutPanel (const juce::String& v) : version (v)
{
    for (size_t i = 0; i < links.size(); ++i)
    {
        links[i].setButtonText (utf8 (kLinks[i].label));
        links[i].setURL (juce::URL (kLinks[i].url));
        links[i].setFont (font (13.0f), false, juce::Justification::centredLeft);
        links[i].setTooltip (kLinks[i].url);
        addAndMakeVisible (links[i]);
    }
    for (auto* tab : { &licence, &thirdParty })
    {
        tab->setClickingTogglesState (true);
        tab->setRadioGroupId (1);
        addAndMakeVisible (tab);
    }
    licence.onClick    = [this] { showText (false); };
    thirdParty.onClick = [this] { showText (true); };
    copy.setTooltip (utf8 ("Copier ce texte dans le presse-papiers"));
    copy.onClick = [this] { juce::SystemClipboard::copyTextToClipboard (text.getText()); };
    addAndMakeVisible (copy);
    text.setMultiLine (true);
    text.setReadOnly (true);
    text.setCaretVisible (false);
    text.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::plain));
    text.setTitle ("Texte de la licence");
    addAndMakeVisible (text);
    licence.setToggleState (true, juce::dontSendNotification);
    showText (false);
}

void AboutPanel::showText (bool other)
{
    text.setText (other ? juce::String::fromUTF8 (assets::LICENCESTIERCES_md, assets::LICENCESTIERCES_mdSize) : juce::String::fromUTF8 (assets::LICENSE, assets::LICENSESize), false);
    text.moveCaretToTop (false);
}

void AboutPanel::resized()
{
    auto area = getLocalBounds();
    header = area.removeFromTop (88);
    auto row = area.removeFromTop (24);
    for (auto& link : links)
        link.setBounds (row.removeFromLeft (link.getButtonText().length() * 7 + 26));
    area.removeFromTop (8);
    auto rights = area.removeFromTop (150);
    allowed = rights.removeFromLeft (rights.getWidth() / 2 - 6);
    forbidden = rights.withTrimmedLeft (12);
    area.removeFromTop (12);
    row = area.removeFromTop (28);
    licence.setBounds (row.removeFromLeft (110));
    row.removeFromLeft (4);
    thirdParty.setBounds (row.removeFromLeft (150));
    copy.setBounds (row.removeFromRight (90));
    area.removeFromTop (6);
    text.setBounds (area);
}

void AboutPanel::paint (juce::Graphics& g)
{
    auto area = header;
    brand->drawLogo (g, area.removeFromLeft (130).reduced (0, 6).toFloat());
    area.removeFromLeft (16);
    g.setColour (colour::silkscreen);
    g.setFont (font (22.0f, true));
    g.drawText ("REKA Advanced", area.removeFromTop (30), juce::Justification::centredLeft);
    g.setFont (font (13.0f));
    g.drawText (version, area.removeFromTop (18), juce::Justification::centredLeft);
    g.setColour (colour::dim);
    g.drawText (utf8 ("Créé par Regrettable et Zerka. © 2026, tous droits réservés."), area.removeFromTop (18), juce::Justification::centredLeft);
    g.drawText (utf8 ("Licence REKA : gratuit, code consultable, mais pas open source. Fourni tel quel, sans garantie."), area.removeFromTop (18), juce::Justification::centredLeft);
    drawRights (g, allowed, "Vous pouvez", "✓", colour::ledGreen, kAllowed);
    drawRights (g, forbidden, "Sans accord écrit des auteurs, il est interdit de", "✕", colour::ledRed, kForbidden);
}
} // namespace c1202::ui
