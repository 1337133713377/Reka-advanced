#include "control/AppSettings.h"
#include "control/LibraryIndex.h"
#include "control/ThemeCatalog.h"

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
