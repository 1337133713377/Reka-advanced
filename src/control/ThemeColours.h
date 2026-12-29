// Les couleurs que l'utilisateur choisit lui-même, par-dessus un thème : une teinte pour toute l'application, puis chaque
// élément, partout ou dans une seule colonne de la console. Ce qu'il ne choisit pas suit le thème, et les textes restent
// lisibles sur les fonds qu'il a changés.
#pragma once

#include "ThemeCatalog.h"
#include "core/model/ConsoleState.h"

#include <map>
#include <span>
#include <string>

namespace c1202
{
// Où une couleur s'applique : partout, ou dans une colonne : 8 voies, USB, 4 bus d'effets, L MIX R.
inline constexpr int kWholeApp       = -1;
inline constexpr int kUsbColumn      = spec::kNumChannels;
inline constexpr int kFirstFxColumn  = kUsbColumn + 1;
inline constexpr int kMasterColumn   = kFirstFxColumn + kNumFxBuses;
inline constexpr int kNumColourPlaces = kMasterColumn + 1;

enum class ColourGroup { backgrounds, texts, buttons, strips, levels, media };
inline constexpr int kNumColourGroups = 6;

struct ColourElement
{
    enum Where : unsigned { appOnly = 0, channels = 1, usb = 2, fx = 4, master = 8, everyColumn = 15 };
    const char* id;     // enregistré dans les réglages : ne change jamais
    const char* name;
    ColourGroup group;
    ThemeRole role;     // pour « names », celui de la première voie
    unsigned where;     // les colonnes où il a un sens, en plus de toute l'application
    bool isIn (int place) const;
    ThemeRole roleIn (int place) const;
};
std::span<const ColourElement> colourElements();
const char* colourGroupName (ColourGroup);

struct ColourChoices
{
    std::optional<std::uint32_t> tint;           // 0xRRVVBB
    std::map<std::string, std::uint32_t> chosen; // « mute » : partout ; « mute@voie1 » : une colonne, qui l'emporte

    bool empty() const { return ! tint && chosen.empty(); }
    static std::string key (const ColourElement&, int place);
    static bool isKnown (const std::string& key);
    bool operator== (const ColourChoices&) const = default;
};

// Toutes les couleurs d'un endroit de l'application. Sans choix, exactement celles du thème.
Palette resolvePalette (int theme, const ColourChoices&, int place = kWholeApp);

// `preferred` s'il se lit sur ce fond, sinon du noir ou du blanc.
std::uint32_t readableOn (std::uint32_t background, std::uint32_t preferred);
// Un texte choisi par l'utilisateur qui ne se lit pas sur les fonds en service.
bool isHardToRead (const Palette&, ThemeRole text, int place = kWholeApp);

std::string toHexColour (std::uint32_t);                         // « #1a2b3c »
std::optional<std::uint32_t> fromHexColour (std::string_view);   // avec ou sans #
} // namespace c1202
