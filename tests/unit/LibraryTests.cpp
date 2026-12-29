#include "control/AppSettings.h"
#include "control/LibraryIndex.h"
#include "control/ThemeColours.h"

#include <doctest/doctest.h>

#include <chrono>
#include <set>

using namespace c1202;
using scan::FileKind;

namespace
{
LibraryItem item (const char* name, FileKind kind, const char* path, const char* maker = "", std::int64_t modified = 0, std::vector<std::string> contents = {})
{
    LibraryItem i;
    i.name = name;
    i.kind = kind;
    i.path = path;
    i.maker = maker;
    i.modified = modified;
    i.contents = std::move (contents);
    return i;
}

struct Fixture
{
    Fixture()
    {
        index.assign ({ item ("Réverb 10", FileKind::vst3, "C:\\VST3\\Réverb 10.vst3", "Éclair Audio", 5),
                        item ("Réverb 2", FileKind::vst3, "C:\\VST3\\Réverb 2.vst3", "Éclair Audio", 9),
                        item ("Delay", FileKind::vst2, "C:\\VST2\\Delay.dll", "", 1),
                        item ("Ma super réverb", FileKind::rekafx, "D:\\Scènes\\Voix.rekafx", "", 7, { "Pro-Q 4", "Delay" }),
                        item ("Live", FileKind::reka, "D:\\Scènes\\2026\\Live.reka", "", 8, { "Compresseur" }) });
    }
    std::vector<std::string> find (LibraryQuery q)
    {
        std::vector<std::string> names;
        for (const int i : index.find (q))
            names.push_back (index.items()[(size_t) i].name);
        return names;
    }
    std::vector<std::string> search (const char* text) { LibraryQuery q; q.text = text; return find (q); }
    LibraryIndex index;
};
using Names = std::vector<std::string>;
} // namespace

TEST_SUITE_BEGIN ("library");

TEST_CASE_FIXTURE (Fixture, "la recherche ignore accents, majuscules et ordre des mots")
{
    CHECK (search ("") == Names { "Delay", "Live", "Ma super réverb", "Réverb 2", "Réverb 10" });
    CHECK (search ("REVERB") == Names { "Réverb 2", "Réverb 10", "Ma super réverb" }); // d'abord ceux qui commencent ainsi
    CHECK (search ("eclair 2") == Names { "Réverb 2" });
    CHECK (search ("  audio   reverb ") == Names { "Réverb 2", "Réverb 10" });
    CHECK (search ("pro-q") == Names { "Ma super réverb" }); // par un effet contenu
    CHECK (search ("scènes") == Names { "Live", "Ma super réverb" }); // par le dossier
    CHECK (search (".reka") == Names { "Live", "Ma super réverb" });
    CHECK (search ("rien de tel").empty());
}

TEST_CASE_FIXTURE (Fixture, "les filtres par type et par dossier se combinent")
{
    LibraryQuery q;
    q.kinds = { true, false, false, false };
    CHECK (find (q) == Names { "Réverb 2", "Réverb 10" });
    q.kinds = { false, false, true, true };
    CHECK (find (q) == Names { "Live", "Ma super réverb" });
    q.folder = "D:\\Scènes\\2026";
    CHECK (find (q) == Names { "Live" });
    q.folder = "D:\\Sc"; // un début de nom n'est pas un dossier
    CHECK (find (q).empty());
    q.folder = "D:\\";
    CHECK (find (q).size() == 2);

    q = {};
    q.text = "reverb";
    q.kinds = { false, false, false, false };
    CHECK (index.counts (q) == std::array<int, scan::kNumKinds> { 2, 0, 0, 1 }); // compte aussi les types masqués
    CHECK (index.folders() == Names { "C:\\VST2", "C:\\VST3", "D:\\Scènes", "D:\\Scènes\\2026" });
    CHECK (folderOf ("/a") == "/");
    CHECK (folderOf ("a").empty());
}

TEST_CASE_FIXTURE (Fixture, "les tris")
{
    LibraryQuery q;
    q.sort = LibraryQuery::Sort::modified;
    CHECK (find (q) == Names { "Réverb 2", "Live", "Ma super réverb", "Réverb 10", "Delay" });
    q.descending = true;
    CHECK (find (q).front() == "Delay");
    q.descending = false;
    q.sort = LibraryQuery::Sort::kind;
    CHECK (find (q) == Names { "Réverb 2", "Réverb 10", "Delay", "Live", "Ma super réverb" });
    q.sort = LibraryQuery::Sort::maker;
    CHECK (find (q).front() == "Réverb 2"); // sans éditeur : à la fin
    q.sort = LibraryQuery::Sort::name;
    q.descending = true;
    CHECK (find (q).front() == "Réverb 10");

    CHECK (compareNatural ("piste 2", "piste 10") < 0);
    CHECK (compareNatural ("piste 02", "piste 2") == 0);
    CHECK (compareNatural ("a", "ab") < 0);
    CHECK (compareNatural ("b", "ab") > 0);
}

TEST_CASE ("chercher parmi vingt mille éléments ne se remarque pas")
{
    std::vector<LibraryItem> many;
    for (int i = 0; i < 20000; ++i)
        many.push_back (item (("Effet " + std::to_string (i)).c_str(), FileKind::vst3, ("/usr/lib/vst3/Marque " + std::to_string (i % 50) + "/Effet.vst3").c_str()));
    LibraryIndex index;
    index.assign (std::move (many));
    LibraryQuery q;
    q.text = "marque 7 effet 1";
    const auto start = std::chrono::steady_clock::now();
    CHECK (index.find (q).size() > 100);
    CHECK (std::chrono::steady_clock::now() - start < std::chrono::milliseconds (250)); // une vingtaine d'ordinaire ; large, pour les machines de test
}

TEST_CASE ("les thèmes sont lisibles")
{
    using R = ThemeRole;
    std::set<std::string> ids;
    for (int t = 0; t < kNumThemes; ++t)
    {
        const auto& info = themes()[(size_t) t];
        const auto& p = themePalette (t);
        CHECK (ids.insert (info.id).second);
        CHECK (themeFromId (info.id) == t);
        const auto readable = [&] (R text, R background, double wanted)
        {
            const std::string theme = info.id;
            const int a = (int) text, b = (int) background;
            CAPTURE (theme);
            CAPTURE (a);
            CAPTURE (b);
            CHECK (contrastRatio (colourOf (p, text), colourOf (p, background)) >= wanted);
        };
        for (const auto background : { R::chassis, R::strip, R::stripAlt, R::stripSelected, R::section, R::field, R::button, R::lane, R::laneSelected })
        {
            readable (R::text, background, 7.0);
            readable (R::dim, background, 4.5);
        }
        for (const auto text : { R::accentText, R::okText, R::warnText, R::errorText })
            for (const auto background : { R::chassis, R::strip, R::section, R::field })
                readable (text, background, 4.5);
        for (const auto background : { R::primary, R::confirm, R::danger })
            readable (R::onTint, background, 4.5);
        for (const auto background : { R::accent, R::ledGreen, R::ledYellow, R::ledRed, R::ledBlue, R::tintUsb, R::tintFx, R::tintMaster, R::deckA, R::deckB })
            readable (R::ink, background, 4.5);
        for (const auto background : { R::effectOn, R::effectOff, R::effectFault })
            readable (R::text, background, 4.5);
        readable (R::screenText, R::screen, 7.0);
        readable (R::screenDim, R::screen, 4.5);
    }
    CHECK (themeFromId ("inconnu") == 0);
    CHECK (&themePalette (99) == &themePalette (kNumThemes - 1));
    CHECK (contrastRatio (0xffffff, 0x000000) == doctest::Approx (21.0));
}

TEST_CASE ("couleurs choisies")
{
    using R = ThemeRole;
    ColourChoices choices;
    const auto whole = [&] (R role, int theme = 0) { return colourOf (resolvePalette (theme, choices), role); };
    const auto in    = [&] (int place, R role) { return colourOf (resolvePalette (0, choices, place), role); };

    SUBCASE ("sans choix, le thème et rien d'autre")
    {
        for (int t = 0; t < kNumThemes; ++t)
            for (int place = kWholeApp; place < kNumColourPlaces; ++place)
                CHECK (resolvePalette (t, choices, place) == themePalette (t));
    }
    SUBCASE ("un choix sans effet sur les textes ne touche à rien d'autre")
    {
        choices.chosen["deckA"] = 0x123456;
        for (int t = 0; t < kNumThemes; ++t)
        {
            auto expected = themePalette (t);
            expected[(size_t) R::deckA] = 0x123456;
            CHECK (resolvePalette (t, choices) == expected);
        }
    }
    SUBCASE ("une colonne passe avant toute l'application")
    {
        choices.chosen = { { "mute", 0x00ffff }, { "mute@voie3", 0xff00ff }, { "strip@fx2", 0x003355 } };
        CHECK (whole (R::mute) == 0x00ffff);
        CHECK (in (0, R::mute) == 0x00ffff);
        CHECK (in (2, R::mute) == 0xff00ff);
        CHECK (in (kMasterColumn, R::mute) == 0x00ffff);
        CHECK (in (kFirstFxColumn + 1, R::strip) == 0x003355);
        CHECK (whole (R::strip) == colourOf (themePalette (0), R::strip));
    }
    SUBCASE ("les boutons suivent leur témoin, sauf s'ils ont leur couleur")
    {
        choices.chosen = { { "ledRed", 0xaa0000 }, { "ledYellow", 0x00aa00 }, { "solo", 0x0000aa } };
        CHECK (whole (R::mute) == 0xaa0000);
        CHECK (whole (R::meterHigh) == 0xaa0000);
        CHECK (whole (R::solo) == 0x0000aa);
        CHECK (whole (R::meterMid) == 0x00aa00);
    }
    SUBCASE ("l'étiquette d'une voie est la même partout")
    {
        choices.chosen = { { "names", 0xff8800 }, { "names@voie2", 0x202020 } };
        CHECK (whole (R::channel1) == 0xff8800);
        CHECK (whole (R::channel2) == 0x202020);
        CHECK (in (5, R::channel2) == 0x202020);
        CHECK (contrastRatio (in (1, R::ink), 0x202020) >= 4.5); // son texte s'éclaircit
        CHECK (in (0, R::ink) == colourOf (themePalette (0), R::ink));
    }
    SUBCASE ("les textes restent lisibles sur un fond changé")
    {
        choices.chosen = { { "chassis", 0xffffff }, { "strip", 0xffe0ea }, { "stripAlt", 0xffd0e0 }, { "section", 0xffc0d5 } };
        for (const auto text : { R::text, R::dim, R::accentText, R::okText, R::warnText, R::errorText })
            for (const auto paper : { R::chassis, R::strip, R::stripAlt, R::section })
                CHECK (contrastRatio (whole (text), whole (paper)) >= 4.5);
        choices.chosen["text"] = 0xfafafa; // choisi : on n'y touche pas, on le signale
        CHECK (whole (R::text) == 0xfafafa);
        CHECK (isHardToRead (resolvePalette (0, choices), R::text));
        CHECK_FALSE (isHardToRead (resolvePalette (0, choices), R::dim));
    }
    SUBCASE ("une teinte, quelle qu'elle soit, garde l'application lisible")
    {
        for (const std::uint32_t tint : { 0x0000ffu, 0xff0000u, 0x00ff00u, 0xffff00u, 0x000000u, 0xffffffu, 0x808080u, 0xb04cffu, 0x5a3a1au })
            for (int t = 0; t < kNumThemes; ++t)
            {
                choices.tint = tint;
                const auto p = resolvePalette (t, choices);
                CAPTURE (tint);
                CAPTURE (t);
                for (const auto paper : { R::chassis, R::strip, R::stripAlt, R::section })
                {
                    CHECK (contrastRatio (colourOf (p, R::text), colourOf (p, paper)) >= 4.5);
                    CHECK (contrastRatio (colourOf (p, R::dim), colourOf (p, paper)) >= 4.5);
                    CHECK (contrastRatio (colourOf (p, R::accentText), colourOf (p, paper)) >= 4.5);
                }
                CHECK (contrastRatio (colourOf (p, R::onTint), colourOf (p, R::primary)) >= 4.5);
                CHECK (contrastRatio (colourOf (p, R::ink), colourOf (p, R::accent)) >= 3.0);
                CHECK (contrastRatio (colourOf (p, R::screenText), colourOf (p, R::screen)) >= 4.5);
                CHECK (colourOf (p, R::ledRed) == colourOf (themePalette (t), R::ledRed));
                CHECK (colourOf (p, R::danger) == colourOf (themePalette (t), R::danger));
            }
        choices.tint = 0xb04cff;
        CHECK (whole (R::accent) == 0xb04cff); // assez claire : prise telle quelle
    }
    SUBCASE ("éléments")
    {
        std::set<std::string> ids;
        std::set<R> roles;
        for (const auto& element : colourElements())
        {
            CHECK (ids.insert (element.id).second);
            CHECK (roles.insert (element.role).second);
            CHECK (ColourChoices::isKnown (element.id));
            for (int place = 0; place < kNumColourPlaces; ++place)
                CHECK (ColourChoices::isKnown (ColourChoices::key (element, place)) == element.isIn (place));
        }
        CHECK_FALSE (ColourChoices::isKnown ("solo@usb"));
        CHECK_FALSE (ColourChoices::isKnown ("mute@voie9"));
    }
    SUBCASE ("écriture d'une couleur")
    {
        CHECK (toHexColour (0x0a1b2c) == "#0a1b2c");
        CHECK (fromHexColour ("#0a1B2c") == 0x0a1b2cu);
        CHECK (fromHexColour ("ffffff") == 0xffffffu);
        for (const char* wrong : { "", "#", "#fff", "#12345g", "#1234567", "-12345", "bleu" })
            CHECK_FALSE (fromHexColour (wrong));
    }
}

TEST_CASE ("les couleurs choisies sont gardées")
{
    AppSettings a;
    CHECK (AppSettings::fromJson (a.toJson()).colours.empty());
    a.colours.tint = 0x0000ff;
    a.colours.chosen = { { "mute", 0x00ffff }, { "names@voie8", 0x010203 }, { "masterCap@master", 0x445566 } };
    CHECK (AppSettings::fromJson (a.toJson()).colours == a.colours);
    const auto odd = AppSettings::fromJson (R"({"colours":{"tint":7,"chosen":{"mute":"rouge","solo":"#00ff00","inconnu":"#00ff00","pfl":3}}})").colours;
    CHECK_FALSE (odd.tint);
    CHECK (odd.chosen == std::map<std::string, std::uint32_t> { { "solo", 0x00ff00 } });
    CHECK (AppSettings::fromJson (R"({"colours":[]})").colours.empty());
    CHECK (AppSettings::fromJson (R"({"colours":{"chosen":"non"}})").colours.empty());
}

TEST_CASE ("le thème et la portée de l'analyse sont gardés")
{
    AppSettings a;
    CHECK (a.theme == "studio");
    CHECK_FALSE (a.scanWholeComputer);
    a.theme = "nord";
    a.scanWholeComputer = true;
    a.pluginFolders = { "D:\\Été" };
    const auto b = AppSettings::fromJson (a.toJson());
    CHECK (b.theme == "nord");
    CHECK (b.scanWholeComputer);
    CHECK (b.pluginFolders == a.pluginFolders);
    CHECK (AppSettings::fromJson (R"({"theme":3,"scanWholeComputer":"oui"})").theme == "studio");
}
