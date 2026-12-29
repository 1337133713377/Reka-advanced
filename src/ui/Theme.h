// Couleurs, polices et tracés communs. Les teintes de chaque thème sont dans control/ThemeCatalog : aucune n'est écrite
// dans les écrans.
#pragma once

#include "control/ThemeColours.h"
#include "core/util/Decibels.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace c1202::ui
{
namespace colour
{
// Une couleur du thème choisi. Elle s'emploie comme une juce::Colour et change de valeur avec le thème : ce qui est
// dessiné suit tout seul. Une couleur confiée à une commande de JUCE passe par setThemeColour().
class Role final
{
public:
    explicit Role (ThemeRole);
    operator juce::Colour() const noexcept { return value; }

    juce::Colour withAlpha (float alpha) const { return value.withAlpha (alpha); }
    juce::Colour withMultipliedAlpha (float amount) const { return value.withMultipliedAlpha (amount); }
    juce::Colour withMultipliedBrightness (float amount) const { return value.withMultipliedBrightness (amount); }
    juce::Colour brighter (float amount) const { return value.brighter (amount); }
    juce::Colour darker (float amount) const { return value.darker (amount); }
    juce::Colour interpolatedWith (juce::Colour other, float proportion) const { return value.interpolatedWith (other, proportion); }

    const ThemeRole role;
    juce::Colour value; // changée par Theme::apply(), et le temps de dessiner une colonne qui a ses propres couleurs
};

const Role& of (ThemeRole);

// Une colonne de la console peut avoir ses propres couleurs (voir ColourChoices). Son composant le dit avec setPlace(), et
// encadre le dessin de tout ce qu'il contient : enterPlace() au début de paint(), leavePlace() dans paintOverChildren().
void setPlace (juce::Component&, int place);
void enterPlace (const juce::Component&);
void leavePlace();

// `preferred` s'il se lit sur ce fond, sinon du noir ou du blanc : l'utilisateur peut avoir changé l'un sans l'autre.
juce::Colour readable (juce::Colour background, juce::Colour preferred);

// Surfaces.
inline Role chassis       { ThemeRole::chassis };
inline Role strip         { ThemeRole::strip };
inline Role stripAlt      { ThemeRole::stripAlt };
inline Role stripSelected { ThemeRole::stripSelected };
inline Role section       { ThemeRole::section };
inline Role groove        { ThemeRole::groove };
inline Role field         { ThemeRole::field };
inline Role line          { ThemeRole::line };
inline Role button        { ThemeRole::button };
// Textes. `silkscreen`, la sérigraphie de la console, est le texte principal.
inline Role silkscreen { ThemeRole::text };
inline Role dim        { ThemeRole::dim };
inline Role accentText { ThemeRole::accentText };
inline Role okText     { ThemeRole::okText };
inline Role warnText   { ThemeRole::warnText };
inline Role errorText  { ThemeRole::errorText };
inline Role onTint     { ThemeRole::onTint };
inline Role ink        { ThemeRole::ink };
// Actions.
inline Role accent  { ThemeRole::accent };
inline Role primary { ThemeRole::primary };
inline Role confirm { ThemeRole::confirm };
inline Role danger  { ThemeRole::danger };
// Commandes.
inline Role knobTop     { ThemeRole::knobTop };
inline Role knobBottom  { ThemeRole::knobBottom };
inline Role faderSlot   { ThemeRole::faderSlot };
inline Role faderCap    { ThemeRole::faderCap };
inline Role masterCap   { ThemeRole::masterCap };
inline Role knobGain    { ThemeRole::knobGain };
inline Role knobEq      { ThemeRole::knobEq };
inline Role knobAux     { ThemeRole::knobAux };
inline Role knobFx      { ThemeRole::knobFx };
inline Role knobPan     { ThemeRole::knobPan };
inline Role knobMaster  { ThemeRole::knobMaster };
inline Role ledGreen    { ThemeRole::ledGreen };
inline Role ledYellow   { ThemeRole::ledYellow };
inline Role ledRed      { ThemeRole::ledRed };
inline Role ledBlue     { ThemeRole::ledBlue };
inline Role tintUsb     { ThemeRole::tintUsb };
inline Role tintFx      { ThemeRole::tintFx };
inline Role tintMaster  { ThemeRole::tintMaster };
inline Role deckA       { ThemeRole::deckA };
inline Role deckB       { ThemeRole::deckB };
inline Role effectOn    { ThemeRole::effectOn };
inline Role effectOff   { ThemeRole::effectOff };
inline Role effectFault { ThemeRole::effectFault };
// Afficheurs et pistes.
inline Role screen       { ThemeRole::screen };
inline Role screenText   { ThemeRole::screenText };
inline Role screenDim    { ThemeRole::screenDim };
inline Role lane         { ThemeRole::lane };
inline Role laneBack     { ThemeRole::laneBack };
inline Role laneSelected { ThemeRole::laneSelected };
inline Role grid         { ThemeRole::grid };
// Ombres et voiles.
inline Role shadow { ThemeRole::shadow };
inline Role scrim  { ThemeRole::scrim };
// Boutons et mesures de la console, qui suivent un témoin tant qu'ils n'ont pas leur propre couleur.
inline Role mute         { ThemeRole::mute };
inline Role solo         { ThemeRole::solo };
inline Role pfl          { ThemeRole::pfl };
inline Role route        { ThemeRole::route };
inline Role virtualRoute { ThemeRole::virtualRoute };
inline Role meterLow     { ThemeRole::meterLow };
inline Role meterMid     { ThemeRole::meterMid };
inline Role meterHigh    { ThemeRole::meterHigh };
// Étiquettes des voies.
inline std::array<Role, spec::kNumChannels> channels { Role (ThemeRole::channel1), Role (ThemeRole::channel2), Role (ThemeRole::channel3), Role (ThemeRole::channel4),
                                                       Role (ThemeRole::channel5), Role (ThemeRole::channel6), Role (ThemeRole::channel7), Role (ThemeRole::channel8) };

// Avec une image de fond (voir Backdrop), les panneaux de la fenêtre principale la laissent voir au travers. 1 sans image.
inline bool hasBackdrop = false;
inline float panelOpacity = 1.0f;
inline juce::Colour panel (const Role& role) { return role.withMultipliedAlpha (panelOpacity); }

// Le vert et le rouge du logo RK : les mêmes dans tous les thèmes.
inline const juce::Colour brandGreen { 0xff3fc46b };
inline const juce::Colour brandRed   { 0xffee3a3c };
} // namespace colour

// Couleur retenue par une commande : celle d'un rôle, qui suit le thème, ou une teinte fixe.
class Tint final
{
public:
    Tint (const colour::Role& r) : role ((int) r.role) {}
    Tint (juce::Colour c) : fixed (c) {}
    juce::Colour get() const { return role < 0 ? fixed : colour::of ((ThemeRole) role).value; }
    int roleIndex() const noexcept { return role; } // -1 : teinte fixe

private:
    int role = -1;
    juce::Colour fixed;
};

// Comme setColour(), mais la couleur suit le thème.
void setThemeColour (juce::Component&, int colourId, Tint);
void setTinted (juce::TextButton&, const colour::Role& background); // bouton coloré, et son texte lisible

inline juce::String utf8 (const char* text) { return juce::String::fromUTF8 (text); }
inline juce::String utf8 (const std::string& text) { return juce::String::fromUTF8 (text.c_str()); }

inline juce::Font font (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::String formatDb (float db, float offBelow = kOffDb)
{
    if (db <= offBelow)
        return utf8 ("−∞");
    const auto rounded = std::round (db * 10.0f) / 10.0f;
    return (rounded > 0.0f ? "+" : "") + juce::String (rounded + 0.0f, 1);
}

// Le fond d'une vue, sous ses panneaux : il s'efface devant une image de fond.
inline void fillBack (juce::Graphics& g, const colour::Role& role)
{
    if (! colour::hasBackdrop)
        g.fillAll (role);
}

// Logo et nom de l'application. Une seule image, partagée par les vues (juce::SharedResourcePointer).
class Brand final
{
public:
    Brand();
    void draw (juce::Graphics&, juce::Rectangle<int>) const; // le logo, et le nom dessous
    void drawLogo (juce::Graphics&, juce::Rectangle<float>) const;

private:
    juce::Image logo;
};

class Theme final : public juce::LookAndFeel_V4
{
public:
    explicit Theme (int theme = 0, const ColourChoices& = {});
    // Applique un thème à tout ce qui est à l'écran, sans rien recréer. `hidden` : composants qui ne sont dans aucune
    // fenêtre pour l'instant.
    void apply (int theme, const ColourChoices&, std::initializer_list<juce::Component*> hidden = {});
    int current() const noexcept { return theme; }

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float position, float start, float end, juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float position, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawLabel (juce::Graphics&, juce::Label&) override;
    void drawTableHeaderColumn (juce::Graphics&, juce::TableHeaderComponent&, const juce::String& name, int id, int w, int h, bool over, bool down, int flags) override;
    juce::Font getTextButtonFont (juce::TextButton&, int height) override { return font (std::min (13.0f, (float) height * 0.62f), true); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (13.0f); }
    juce::Font getPopupMenuFont() override { return font (14.0f); }

private:
    void setPalette (int theme, const ColourChoices&);
    int theme;
};
} // namespace c1202::ui
