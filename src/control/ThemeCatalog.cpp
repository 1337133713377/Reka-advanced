#include "ThemeCatalog.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace c1202
{
namespace
{
constexpr std::array<ThemeInfo, kNumThemes> kThemes { {
    { "studio", "Studio sombre", "Le gris anthracite d'origine, reposant dans la pénombre.", false },
    { "clair", "Clair net", "Fond clair et textes foncés, pour travailler en plein jour.", true },
    { "minuit", "Minuit cyber", "Bleu nuit et néons, pour la scène et les sets.", false },
    { "analogique", "Studio analogique", "Bois, cuivre et ambre des consoles d'autrefois.", false },
    { "nord", "Nord", "Tons froids et doux, sans rien qui accroche l'œil.", false },
    { "contraste", "Contraste élevé", "Noir et blanc francs, pour lire sans effort.", false },
} };

struct Row
{
    ThemeRole role;
    std::array<std::uint32_t, kNumThemes> colours;
};

using R = ThemeRole;
constexpr std::array<Row, (std::size_t) R::mute> kRows { {
    //                      studio    clair     minuit    analogique nord     contraste
    { R::chassis,       { { 0x2b2e33, 0xe6e8eb, 0x12131f, 0x2e251f, 0x2e3440, 0x000000 } } },
    { R::strip,         { { 0x33373d, 0xf7f8fa, 0x1a1c2e, 0x3a2f27, 0x3b4252, 0x0d0d0d } } },
    { R::stripAlt,      { { 0x2f3338, 0xeef0f3, 0x161829, 0x352a23, 0x353c4a, 0x141414 } } },
    { R::stripSelected, { { 0x40454d, 0xcfe2f5, 0x2a2d4a, 0x4c3d32, 0x475064, 0x2b2b2b } } },
    { R::section,       { { 0x24272b, 0xf1f3f5, 0x0e0f1a, 0x261e19, 0x292e39, 0x0a0a0a } } },
    { R::groove,        { { 0x16181a, 0xc3c8cf, 0x07080f, 0x17120e, 0x20242d, 0x000000 } } },
    { R::field,         { { 0x16181a, 0xffffff, 0x07080f, 0x17120e, 0x20242d, 0x000000 } } },
    { R::line,          { { 0x4a4f57, 0xa3abb5, 0x3a3f66, 0x5c4a3c, 0x4c566a, 0x8c8c8c } } },
    { R::button,        { { 0x3e434a, 0xdce0e5, 0x262a45, 0x4a3b30, 0x434c5e, 0x262626 } } },

    { R::text,          { { 0xe4e6e8, 0x1a1e23, 0xe6e9ff, 0xf3e6d3, 0xeceff4, 0xffffff } } },
    { R::dim,           { { 0xafb5bd, 0x4c545e, 0x9ea4cc, 0xc2ab91, 0xb9c2d2, 0xd6d6d6 } } },
    { R::accentText,    { { 0x7cc4ee, 0x0b5c9e, 0x4fe0ff, 0xf2b56b, 0xa3d3e0, 0xffd400 } } },
    { R::okText,        { { 0x5ddb72, 0x176b2d, 0x3dffa2, 0xb1d672, 0xb0cb99, 0x4dff6a } } },
    { R::warnText,      { { 0xf2c230, 0x7d5100, 0xffd84a, 0xf2c14e, 0xebcb8b, 0xffe14d } } },
    { R::errorText,     { { 0xff8177, 0xa8231b, 0xff7d98, 0xff9a82, 0xf0a3ab, 0xff9a9a } } },
    { R::onTint,        { { 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff } } },
    { R::ink,           { { 0x101214, 0x101214, 0x07080f, 0x17100a, 0x1a1e27, 0x000000 } } },

    { R::accent,        { { 0x4aa3df, 0x4a9fe0, 0x00d4ff, 0xe59a3c, 0x88c0d0, 0xffd400 } } },
    { R::primary,       { { 0x2f6f97, 0x1a66a6, 0x0b6896, 0x85531c, 0x466a94, 0x0050b0 } } },
    { R::confirm,       { { 0x2c743e, 0x1c7038, 0x0d6e51, 0x566a2c, 0x486f44, 0x006b1f } } },
    { R::danger,        { { 0x8c2b25, 0xb3261e, 0xa01846, 0x8f2f1f, 0x9c3f49, 0xa00000 } } },

    { R::knobTop,       { { 0x4b5058, 0x78818c, 0x3a3f63, 0x5e4b3c, 0x4c566a, 0x595959 } } },
    { R::knobBottom,    { { 0x1c1e21, 0x3c434c, 0x14162a, 0x241b14, 0x242933, 0x1a1a1a } } },
    { R::faderSlot,     { { 0x000000, 0x8b939d, 0x000000, 0x0a0705, 0x14171d, 0x000000 } } },
    { R::faderCap,      { { 0xd5d8dc, 0x9aa2ac, 0xc8ccf0, 0xe8d9bf, 0xd8dee9, 0xffffff } } },
    { R::masterCap,     { { 0xd64a3a, 0xd64a3a, 0xff3d7f, 0xc4452f, 0xbf616a, 0xff3030 } } },
    { R::knobGain,      { { 0xc9cdd2, 0xb9c0c8, 0xc5caf2, 0xd9c7a8, 0xd8dee9, 0xffffff } } },
    { R::knobEq,        { { 0x3f8fd0, 0x3f8fd0, 0x22a7f0, 0x4f93a8, 0x81a1c1, 0x4db2ff } } },
    { R::knobAux,       { { 0xd8a23a, 0xd8a23a, 0xffb020, 0xd99a2b, 0xebcb8b, 0xffd400 } } },
    { R::knobFx,        { { 0xc4503f, 0xc4503f, 0xff3d7f, 0xc4503f, 0xbf616a, 0xff5a4d } } },
    { R::knobPan,       { { 0x6d747d, 0x7f8893, 0x6a70a8, 0x8c7762, 0x7b88a1, 0xa6a6a6 } } },
    { R::knobMaster,    { { 0xc9cdd2, 0xb9c0c8, 0xc5caf2, 0xd9c7a8, 0xd8dee9, 0xffffff } } },
    { R::ledGreen,      { { 0x49d160, 0x3bc95d, 0x2bff9a, 0x9bd14f, 0xa3be8c, 0x3dff5e } } },
    { R::ledYellow,     { { 0xf2c230, 0xf2c230, 0xffd84a, 0xf5b52e, 0xebcb8b, 0xffe600 } } },
    { R::ledRed,        { { 0xff4a3d, 0xff5a4d, 0xff4d6d, 0xf0583f, 0xe07b85, 0xff5050 } } },
    { R::ledBlue,       { { 0x55b4ff, 0x55b4ff, 0x5aa0ff, 0x6fb0c9, 0x88c0d0, 0x59c2ff } } },
    { R::tintUsb,       { { 0x4db6a5, 0x5cc4b3, 0x1fd3c0, 0x7fb08a, 0x8fbcbb, 0x40ffe0 } } },
    { R::tintFx,        { { 0xd0634f, 0xe5836f, 0xff5c8f, 0xd6794f, 0xd08770, 0xff8a73 } } },
    { R::tintMaster,    { { 0xd9b44a, 0xe2bf58, 0xffc83d, 0xe0aa45, 0xebcb8b, 0xffd400 } } },
    { R::deckA,         { { 0x42a8ff, 0x42a8ff, 0x22d3ff, 0x5fa8c4, 0x88c0d0, 0x4db2ff } } },
    { R::deckB,         { { 0xff8d3f, 0xff8d3f, 0xff4fa0, 0xe8923a, 0xd08770, 0xff9a3d } } },
    { R::effectOn,      { { 0x3d5a4a, 0xc9e6d1, 0x14463f, 0x4a5530, 0x46594f, 0x003d14 } } },
    { R::effectOff,     { { 0x3a3e44, 0xdfe2e6, 0x23263c, 0x43362c, 0x434c5e, 0x262626 } } },
    { R::effectFault,   { { 0x73211b, 0xf6cfcb, 0x5c1430, 0x6b2418, 0x6a3a44, 0x660000 } } },

    { R::screen,        { { 0x0f1113, 0x14181d, 0x05060d, 0x120d09, 0x1c2029, 0x000000 } } },
    { R::screenText,    { { 0x8fe3ff, 0x9fe6ff, 0x37e6ff, 0xffcf8a, 0x9fdcec, 0xffffff } } },
    { R::screenDim,     { { 0xafb5bd, 0xaab2bc, 0x9ea4cc, 0xc2ab91, 0xb9c2d2, 0xd6d6d6 } } },
    { R::lane,          { { 0x212429, 0xeceef1, 0x10121f, 0x2a211b, 0x2b303b, 0x0d0d0d } } },
    { R::laneBack,      { { 0x191b1e, 0xd9dde2, 0x0b0c16, 0x1f1813, 0x242933, 0x000000 } } },
    { R::laneSelected,  { { 0x282c32, 0xdcebfa, 0x1c1f36, 0x382c23, 0x353c4a, 0x262626 } } },
    { R::grid,          { { 0xffffff, 0x000000, 0xb0b8ff, 0xffe0b8, 0xd8dee9, 0xffffff } } },

    { R::shadow,        { { 0x000000, 0x2b333d, 0x000000, 0x000000, 0x0b0d12, 0x000000 } } },
    { R::scrim,         { { 0x101214, 0x20262d, 0x05060d, 0x120d09, 0x1c2029, 0x000000 } } },
} };

constexpr bool everyRoleInOrder()
{
    for (std::size_t i = 0; i < kRows.size(); ++i)
        if (kRows[i].role != (ThemeRole) i)
            return false;
    return true;
}
static_assert (everyRoleInOrder());

constexpr std::array kFollowed { R::ledRed, R::ledYellow, R::ledGreen, R::ledGreen, R::ledBlue, R::ledGreen, R::ledYellow, R::ledRed }; // à partir de R::mute
constexpr std::array<std::uint32_t, 8> kChannelTints { 0x73aec7, 0xc77396, 0x7fc773, 0x7f73c7, 0xc79673, 0x73c7ae, 0xc573c7, 0xb1c773 };
static_assert ((int) R::mute + (int) kFollowed.size() == (int) R::channel1 && (int) R::channel1 + (int) kChannelTints.size() == kNumThemeRoles);

constexpr auto kPalettes = []
{
    std::array<Palette, kNumThemes> palettes {};
    for (std::size_t t = 0; t < palettes.size(); ++t)
    {
        for (std::size_t r = 0; r < kRows.size(); ++r)
            palettes[t][r] = kRows[r].colours[t];
        for (std::size_t f = 0; f < kFollowed.size(); ++f)
            palettes[t][(std::size_t) R::mute + f] = palettes[t][(std::size_t) kFollowed[f]];
        for (std::size_t c = 0; c < kChannelTints.size(); ++c)
            palettes[t][(std::size_t) R::channel1 + c] = kChannelTints[c];
    }
    return palettes;
}();

double luminance (std::uint32_t colour)
{
    const auto channel = [colour] (int shift)
    {
        const double c = (double) ((colour >> shift) & 255) / 255.0;
        return c <= 0.04045 ? c / 12.92 : std::pow ((c + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel (16) + 0.7152 * channel (8) + 0.0722 * channel (0);
}
} // namespace

const std::array<ThemeInfo, kNumThemes>& themes() { return kThemes; }

const Palette& themePalette (int theme) { return kPalettes[(std::size_t) std::clamp (theme, 0, kNumThemes - 1)]; }

std::optional<ThemeRole> followedRole (ThemeRole role)
{
    return role >= R::mute && role < R::channel1 ? std::optional (kFollowed[(std::size_t) role - (std::size_t) R::mute]) : std::nullopt;
}

int themeFromId (std::string_view id)
{
    const auto found = std::find_if (kThemes.begin(), kThemes.end(), [id] (const ThemeInfo& t) { return id == t.id; });
    return found != kThemes.end() ? (int) (found - kThemes.begin()) : 0;
}

double contrastRatio (std::uint32_t text, std::uint32_t background)
{
    const double a = luminance (text), b = luminance (background);
    return (std::max (a, b) + 0.05) / (std::min (a, b) + 0.05);
}
} // namespace c1202
