#include "ThemeColours.h"

#include <algorithm>
#include <bitset>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <vector>

namespace c1202
{
namespace
{
using R = ThemeRole;
using G = ColourGroup;
using W = ColourElement::Where;

constexpr ColourElement kElements[] {
    { "chassis", "Fond des fenêtres", G::backgrounds, R::chassis, W::appOnly },
    { "strip", "Fond des colonnes", G::backgrounds, R::strip, W::everyColumn },
    { "stripAlt", "Fond des colonnes, une sur deux", G::backgrounds, R::stripAlt, W::appOnly },
    { "stripSelected", "Ligne choisie", G::backgrounds, R::stripSelected, W::appOnly },
    { "section", "Menus et cadres", G::backgrounds, R::section, W::everyColumn },
    { "groove", "Creux entre les colonnes", G::backgrounds, R::groove, W::appOnly },
    { "field", "Champs et listes", G::backgrounds, R::field, W::everyColumn },
    { "line", "Bordures", G::backgrounds, R::line, W::everyColumn },

    { "text", "Texte principal", G::texts, R::text, W::everyColumn },
    { "dim", "Texte secondaire", G::texts, R::dim, W::everyColumn },
    { "accentText", "Texte mis en avant", G::texts, R::accentText, W::everyColumn },
    { "okText", "Texte « tout va bien »", G::texts, R::okText, W::appOnly },
    { "warnText", "Texte d'attention", G::texts, R::warnText, W::appOnly },
    { "errorText", "Texte d'erreur", G::texts, R::errorText, W::appOnly },
    { "ink", "Texte des étiquettes et boutons allumés", G::texts, R::ink, W::everyColumn },
    { "onTint", "Texte des boutons d'action", G::texts, R::onTint, W::appOnly },

    { "accent", "Sélection et bouton actif", G::buttons, R::accent, W::appOnly },
    { "button", "Boutons au repos", G::buttons, R::button, W::everyColumn },
    { "mute", "MUTE allumé", G::buttons, R::mute, W::everyColumn },
    { "solo", "SOLO allumé", G::buttons, R::solo, W::channels },
    { "pfl", "PFL allumé", G::buttons, R::pfl, W::channels },
    { "route", "Sorties A1 à A5 allumées", G::buttons, R::route, W::channels | W::usb | W::fx },
    { "virtualRoute", "Sorties B1 à B3 allumées", G::buttons, R::virtualRoute, W::channels | W::usb | W::fx },
    { "primary", "Bouton principal", G::buttons, R::primary, W::appOnly },
    { "confirm", "Bouton de validation", G::buttons, R::confirm, W::appOnly },
    { "danger", "Bouton COUPER TOUT", G::buttons, R::danger, W::appOnly },

    { "names", "Étiquettes des voies", G::strips, R::channel1, W::channels },
    { "tintUsb", "Étiquette USB / 2-TRACK", G::strips, R::tintUsb, W::usb },
    { "tintFx", "Étiquettes FX", G::strips, R::tintFx, W::fx },
    { "tintMaster", "Étiquette L MIX R", G::strips, R::tintMaster, W::master },
    { "faderCap", "Faders", G::strips, R::faderCap, W::channels | W::usb | W::fx },
    { "masterCap", "Fader L MIX R", G::strips, R::masterCap, W::master },
    { "faderSlot", "Rail des faders", G::strips, R::faderSlot, W::everyColumn },
    { "knobGain", "Potards GAIN", G::strips, R::knobGain, W::channels },
    { "knobEq", "Potards d'égaliseur", G::strips, R::knobEq, W::channels },
    { "knobAux", "Départs AUX", G::strips, R::knobAux, W::channels | W::fx | W::master },
    { "knobFx", "Départs FX", G::strips, R::knobFx, W::channels | W::fx },
    { "knobPan", "Potards PAN", G::strips, R::knobPan, W::channels },
    { "knobMaster", "Potards des sorties", G::strips, R::knobMaster, W::fx | W::master },
    { "knobTop", "Corps des potards, en haut", G::strips, R::knobTop, W::channels | W::fx },
    { "knobBottom", "Corps des potards, en bas", G::strips, R::knobBottom, W::channels | W::fx },
    { "effectOn", "Effet en service", G::strips, R::effectOn, W::everyColumn },
    { "effectOff", "Effet contourné", G::strips, R::effectOff, W::everyColumn },
    { "effectFault", "Effet absent", G::strips, R::effectFault, W::appOnly },

    { "meterLow", "Afficheurs, niveau normal", G::levels, R::meterLow, W::everyColumn },
    { "meterMid", "Afficheurs, niveau fort", G::levels, R::meterMid, W::everyColumn },
    { "meterHigh", "Afficheurs, saturation", G::levels, R::meterHigh, W::everyColumn },
    { "ledGreen", "Témoins verts", G::levels, R::ledGreen, W::everyColumn },
    { "ledYellow", "Témoins jaunes", G::levels, R::ledYellow, W::everyColumn },
    { "ledRed", "Témoins rouges", G::levels, R::ledRed, W::everyColumn },
    { "ledBlue", "Témoins bleus", G::levels, R::ledBlue, W::everyColumn },

    { "deckA", "Platine A", G::media, R::deckA, W::appOnly },
    { "deckB", "Platine B", G::media, R::deckB, W::appOnly },
    { "screen", "Fond des afficheurs", G::media, R::screen, W::everyColumn },
    { "screenText", "Texte des afficheurs", G::media, R::screenText, W::appOnly },
    { "screenDim", "Texte secondaire des afficheurs", G::media, R::screenDim, W::appOnly },
    { "lane", "Pistes du studio", G::media, R::lane, W::appOnly },
    { "laneBack", "Fond du studio", G::media, R::laneBack, W::appOnly },
    { "laneSelected", "Piste choisie", G::media, R::laneSelected, W::appOnly },
    { "grid", "Grille du studio", G::media, R::grid, W::appOnly },
};

// Les fonds sur lesquels les textes sont écrits directement. Boutons, champs et étiquettes choisissent au moment de dessiner.
constexpr std::array kPaper { R::chassis, R::section, R::strip, R::stripAlt };
std::span<const R> papersIn (int place) // une voie n'a que son propre fond
{
    return place == kWholeApp || place == kMasterColumn ? std::span<const R> (kPaper) : std::span<const R> (kPaper).last (2);
}

std::string placeId (int place)
{
    if (place < kUsbColumn)
        return "voie" + std::to_string (place + 1);
    if (place == kUsbColumn)
        return "usb";
    return place == kMasterColumn ? "master" : "fx" + std::to_string (place - kFirstFxColumn + 1);
}

// --- Calculs sur les couleurs ----------------------------------------------------------------
struct Hsl { double h, s, l; };

double channel (std::uint32_t colour, int shift) { return (double) ((colour >> shift) & 255u) / 255.0; }
std::uint32_t pack (double r, double g, double b)
{
    const auto byte = [] (double v) { return (std::uint32_t) std::lround (std::clamp (v, 0.0, 1.0) * 255.0); };
    return byte (r) << 16 | byte (g) << 8 | byte (b);
}

Hsl toHsl (std::uint32_t colour)
{
    const double r = channel (colour, 16), g = channel (colour, 8), b = channel (colour, 0);
    const double high = std::max ({ r, g, b }), low = std::min ({ r, g, b }), range = high - low, l = (high + low) / 2.0;
    if (range <= 0.0)
        return { 0.0, 0.0, l };
    const double h = high == r ? std::fmod ((g - b) / range + 6.0, 6.0) : high == g ? (b - r) / range + 2.0 : (r - g) / range + 4.0;
    return { h / 6.0, range / (1.0 - std::abs (2.0 * l - 1.0)), l };
}

std::uint32_t fromHsl (Hsl c)
{
    const double chroma = (1.0 - std::abs (2.0 * c.l - 1.0)) * c.s, h = c.h * 6.0;
    const double x = chroma * (1.0 - std::abs (std::fmod (h, 2.0) - 1.0)), m = c.l - chroma / 2.0;
    const auto rgb = h < 1.0 ? std::array { chroma, x, 0.0 } : h < 2.0 ? std::array { x, chroma, 0.0 } : h < 3.0 ? std::array { 0.0, chroma, x }
                   : h < 4.0 ? std::array { 0.0, x, chroma } : h < 5.0 ? std::array { x, 0.0, chroma } : std::array { chroma, 0.0, x };
    return pack (rgb[0] + m, rgb[1] + m, rgb[2] + m);
}

std::uint32_t mix (std::uint32_t a, std::uint32_t b, double amount)
{
    const auto part = [&] (int shift) { return channel (a, shift) + (channel (b, shift) - channel (a, shift)) * amount; };
    return pack (part (16), part (8), part (0));
}

double worstContrast (const Palette& p, std::uint32_t text, std::span<const R> papers)
{
    double worst = 21.0;
    for (const auto paper : papers)
        worst = std::min (worst, contrastRatio (text, colourOf (p, paper)));
    return worst;
}

// La couleur la plus proche de `text` qui se lit sur tous ces fonds, à défaut celle qui s'y lit le mieux.
std::uint32_t madeReadable (const Palette& p, std::uint32_t text, std::span<const R> papers, double wanted)
{
    constexpr int kSteps = 20;
    auto best = text;
    double bestContrast = worstContrast (p, text, papers);
    for (int i = 1; i <= kSteps && bestContrast < wanted; ++i)
        for (const auto end : { 0xffffffu, 0x000000u })
            if (const auto tried = mix (text, end, (double) i / kSteps); worstContrast (p, tried, papers) > bestContrast)
            {
                best         = tried;
                bestContrast = worstContrast (p, tried, papers);
            }
    return best;
}

// Tout le thème glisse vers cette couleur. Le vert, le jaune et le rouge gardent leur sens, les platines leurs couleurs.
void retint (Palette& p, std::uint32_t tint)
{
    const auto wanted = toHsl (tint);
    const auto at     = [&p] (R role) -> std::uint32_t& { return p[(std::size_t) role]; };
    for (const auto role : { R::chassis, R::strip, R::stripAlt, R::section, R::groove, R::field, R::line, R::button, R::text, R::dim, R::knobTop, R::knobBottom, R::faderSlot, R::faderCap,
                             R::knobGain, R::knobPan, R::knobMaster, R::effectOff, R::screen, R::screenDim, R::lane, R::laneBack })
        at (role) = fromHsl ({ wanted.h, wanted.s * 0.3, toHsl (at (role)).l });

    at (R::accent)        = madeReadable (p, tint, kPaper, 3.0);
    at (R::accentText)    = madeReadable (p, at (R::accent), kPaper, 4.5);
    at (R::knobEq)        = at (R::accent);
    at (R::primary)       = madeReadable (p, tint, std::array { R::onTint }, 4.5);
    at (R::stripSelected) = mix (at (R::strip), at (R::accent), 0.22);
    at (R::laneSelected)  = mix (at (R::lane), at (R::accent), 0.15);
    at (R::screenText)    = madeReadable (p, mix (tint, 0xffffff, 0.3), std::array { R::screen }, 7.0);
}
} // namespace

// --- Éléments --------------------------------------------------------------------------------
std::span<const ColourElement> colourElements() { return kElements; }

const char* colourGroupName (ColourGroup group)
{
    constexpr std::array<const char*, kNumColourGroups> names { "Fonds", "Textes", "Boutons", "Commandes de la console", "Niveaux et témoins", "Platines, studio et afficheurs" };
    return names[(std::size_t) group];
}

bool ColourElement::isIn (int place) const
{
    const auto needed = place == kWholeApp ? 0u : place < kUsbColumn ? channels : place == kUsbColumn ? usb : place == kMasterColumn ? master : fx;
    return place == kWholeApp || (where & needed) != 0;
}

ThemeRole ColourElement::roleIn (int place) const
{
    return role == R::channel1 && place > 0 && place < kUsbColumn ? (ThemeRole) ((int) role + place) : role;
}

std::string ColourChoices::key (const ColourElement& element, int place)
{
    return place == kWholeApp ? std::string (element.id) : element.id + ("@" + placeId (place));
}

bool ColourChoices::isKnown (const std::string& wanted)
{
    for (const auto& element : kElements)
        for (int place = kWholeApp; place < kNumColourPlaces; ++place)
            if (element.isIn (place) && key (element, place) == wanted)
                return true;
    return false;
}

// --- Palette ---------------------------------------------------------------------------------
Palette resolvePalette (int theme, const ColourChoices& choices, int place)
{
    auto p = themePalette (theme);
    if (choices.empty())
        return p;
    if (choices.tint)
        retint (p, *choices.tint);

    std::bitset<(std::size_t) kNumThemeRoles> chosen;
    const auto take = [&] (const ColourElement& element, ThemeRole role, int from)
    {
        if (const auto it = choices.chosen.find (ColourChoices::key (element, from)); it != choices.chosen.end())
        {
            p[(std::size_t) role] = it->second;
            chosen.set ((std::size_t) role);
        }
    };
    for (const auto& element : kElements)
    {
        if (element.role == R::channel1) // l'étiquette d'une voie est la même partout où elle est montrée
        {
            for (int c = 0; c < kUsbColumn; ++c)
            {
                take (element, element.roleIn (c), kWholeApp);
                take (element, element.roleIn (c), c);
            }
            continue;
        }
        take (element, element.role, kWholeApp);
        if (place == kWholeApp || ! element.isIn (place))
            continue;
        take (element, element.role, place);
        if (element.role == R::strip) // dans sa console fidèle, une voie sur deux a l'autre fond
            take (element, R::stripAlt, place);
    }
    for (int r = 0; r < kNumThemeRoles; ++r)
        if (const auto followed = followedRole ((R) r); followed && ! chosen[(std::size_t) r])
            p[(std::size_t) r] = colourOf (p, *followed);

    const auto keepReadable = [&] (R text, std::span<const R> papers)
    {
        if (! chosen[(std::size_t) text])
            p[(std::size_t) text] = madeReadable (p, colourOf (p, text), papers, text == R::text ? 7.0 : 4.5);
    };
    for (const auto text : { R::text, R::dim, R::accentText, R::okText, R::warnText, R::errorText })
        keepReadable (text, papersIn (place));
    for (const auto text : { R::screenText, R::screenDim })
        keepReadable (text, std::array { R::screen });
    const auto label = place == kWholeApp ? R::accent : place < kUsbColumn ? (R) ((int) R::channel1 + place) : place == kUsbColumn ? R::tintUsb : place == kMasterColumn ? R::tintMaster : R::tintFx;
    if (! chosen[(std::size_t) R::ink])
        p[(std::size_t) R::ink] = readableOn (colourOf (p, label), colourOf (p, R::ink));
    return p;
}

std::uint32_t readableOn (std::uint32_t background, std::uint32_t preferred)
{
    if (contrastRatio (preferred, background) >= 3.0)
        return preferred;
    return contrastRatio (0xffffff, background) > contrastRatio (0x000000, background) ? 0xffffff : 0x000000;
}

bool isHardToRead (const Palette& p, ThemeRole text, int place)
{
    switch (text)
    {
        case R::text: case R::dim: case R::accentText: case R::okText: case R::warnText: case R::errorText:
            return worstContrast (p, colourOf (p, text), papersIn (place)) < 3.0;
        case R::screenText: case R::screenDim:
            return contrastRatio (colourOf (p, text), colourOf (p, R::screen)) < 3.0;
        default:
            return false;
    }
}

// --- Écriture --------------------------------------------------------------------------------
std::string toHexColour (std::uint32_t colour)
{
    std::array<char, 16> text {};
    std::snprintf (text.data(), text.size(), "#%06x", colour & 0xffffffu);
    return text.data();
}

std::optional<std::uint32_t> fromHexColour (std::string_view text)
{
    if (! text.empty() && text.front() == '#')
        text.remove_prefix (1);
    std::uint32_t value = 0;
    const auto [end, error] = std::from_chars (text.data(), text.data() + text.size(), value, 16);
    return text.size() == 6 && error == std::errc() && end == text.data() + text.size() ? std::optional (value) : std::nullopt;
}
} // namespace c1202
