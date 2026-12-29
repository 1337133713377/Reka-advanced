// Les thèmes de l'interface : une palette de couleurs nommées par leur rôle, jamais par leur teinte. Ajouter un thème,
// c'est ajouter une colonne au tableau de ThemeCatalog.cpp ; aucun écran n'est à modifier.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace c1202
{
enum class ThemeRole : int
{
    // Surfaces
    chassis,        // fond des fenêtres
    strip, stripAlt, stripSelected, // cartes et tranches, une sur deux, et celle choisie
    section,        // surface secondaire
    groove,         // creux entre les cartes, contours
    field,          // champs de saisie, menus et listes
    line,           // bordures
    button,
    // Textes
    text, dim,      // principal, secondaire
    accentText, okText, warnText, errorText,
    onTint,         // sur un bouton coloré (danger, confirm, primary)
    ink,            // sur une étiquette ou un bouton allumé
    // Actions
    accent,         // sélection, focus, bouton actif
    primary, confirm, danger,
    // Commandes de la console
    knobTop, knobBottom, faderSlot, faderCap, masterCap,
    knobGain, knobEq, knobAux, knobFx, knobPan, knobMaster,
    ledGreen, ledYellow, ledRed, ledBlue,
    tintUsb, tintFx, tintMaster, deckA, deckB,
    effectOn, effectOff, effectFault,
    // Afficheurs, toujours sombres, et pistes du studio
    screen, screenText, screenDim,
    lane, laneBack, laneSelected, grid,
    // Ombres et voiles
    shadow, scrim,
    // Boutons et mesures de la console : chacun a la couleur d'un témoin, tant qu'on ne lui en choisit pas une à lui
    // (voir followedRole)
    mute, solo, pfl, route, virtualRoute, meterLow, meterMid, meterHigh,
    // Étiquettes des huit voies, les mêmes dans tous les thèmes
    channel1, channel2, channel3, channel4, channel5, channel6, channel7, channel8,
    count
};
inline constexpr int kNumThemeRoles = (int) ThemeRole::count;

using Palette = std::array<std::uint32_t, kNumThemeRoles>; // 0xRRVVBB
inline constexpr std::uint32_t colourOf (const Palette& palette, ThemeRole role) { return palette[(std::size_t) role]; }

struct ThemeInfo
{
    const char* id;          // enregistré dans les réglages : ne change jamais
    const char* name;
    const char* description;
    bool isLight;
};

inline constexpr int kNumThemes = 6;
const std::array<ThemeInfo, kNumThemes>& themes();
const Palette& themePalette (int theme);
std::optional<ThemeRole> followedRole (ThemeRole); // le témoin dont ce rôle prend la couleur
int themeFromId (std::string_view id); // 0, le thème d'origine, si l'identifiant est inconnu

// Lisibilité d'un texte sur un fond, de 1 à 21, selon le W3C. 4,5 au moins pour un texte courant.
double contrastRatio (std::uint32_t text, std::uint32_t background);
} // namespace c1202
