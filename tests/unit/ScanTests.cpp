#include "FakeBinary.h"
#include "core/scan/DiskWalker.h"
#include "core/scan/PluginBinary.h"
#include "core/scan/Shortcut.h"
#include "core/util/Paths.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <map>
#include <string>
#include <thread>

using namespace c1202;
using namespace c1202::scan;
using namespace c1202::test;
namespace fs = std::filesystem;

namespace
{
std::map<std::string, FileKind> walk (DiskWalker& walker, const fs::path& base, WalkRequest request)
{
    std::map<std::string, FileKind> found;
    CHECK (walker.run (request, [&] (FoundFile f) { CHECK (found.emplace (fromPath (f.path.lexically_relative (base).generic_u8string()), f.kind).second); }, {}));
    return found;
}

fs::path system (const char* text) { return fs::path (text); }
bool skipped (const char* name, bool all) { return isSkippedName (system (name).native(), all); }
std::optional<FileKind> kind (const char* name, bool folder = false) { return kindOf (system (name).native(), folder); }
} // namespace

TEST_SUITE_BEGIN ("scan");

TEST_CASE ("un fichier se reconnaît à son nom")
{
    CHECK (kind ("Delay.vst3") == FileKind::vst3);
    CHECK (kind ("DELAY.VST3", true) == FileKind::vst3);
    CHECK (kind ("Scène.reka") == FileKind::reka);
    CHECK (kind ("Voix.RekaFx") == FileKind::rekafx);
    CHECK (kind ("Mixage.RPP") == FileKind::rpp);
    CHECK_FALSE (kind ("Mixage.rpp-bak")); // REAPER en laisse une à côté de chaque projet
    CHECK (kind ((std::string ("vieux") + kLibraryExtension).c_str()) == FileKind::vst2);
    CHECK_FALSE (kind ("scène.reka", true));
    CHECK_FALSE (kind (".vst3"));
    CHECK_FALSE (kind ("vst3"));
    CHECK_FALSE (kind ("photo.jpg"));
    CHECK_FALSE (kind (""));
}

TEST_CASE ("les dossiers sans intérêt sont écartés")
{
    for (const auto* name : { "node_modules", ".git", "$RECYCLE.BIN", "System Volume Information", ".Trash-1000" })
        CHECK (skipped (name, false));
    for (const auto* name : { "WinSxS", ".cache", "Code Cache", "$WINDOWS.~BT", "site-packages" })
    {
        CHECK (skipped (name, true));
        CHECK_FALSE (skipped (name, false)); // choisi par l'utilisateur : il est lu
    }
    for (const auto* name : { "VST3", "VSTPlugins", "Program Files", "Musique", "git", "caché", "un nom bien plus long que tous ceux de la liste" })
        CHECK_FALSE (skipped (name, true));

   #if defined(_WIN32)
    for (const auto* path : { "Windows", "windows", "Users\\Zoé\\AppData\\Local\\Temp", "Program Files\\WindowsApps", "ProgramData\\Microsoft" })
        CHECK (isSkippedPath (toPath (path)));
    for (const auto* path : { "Users", "Users\\Zoé\\AppData\\Local", "Users\\Zoé\\Windows", "Program Files\\Common Files\\VST3", "" })
        CHECK_FALSE (isSkippedPath (toPath (path)));
   #else
    for (const auto* path : { "proc", "usr/share/doc", "var/lib/docker" })
        CHECK (isSkippedPath (path));
    for (const auto* path : { "usr", "usr/lib/vst3", "usr/share", "home/proc", "home/zoe/.vst3", "" })
        CHECK_FALSE (isSkippedPath (path));
   #endif
}

TEST_CASE ("l'en-tête d'un programme dit s'il est un plugin")
{
    const TemporaryFolder folder ("entetes");
    const auto file = folder.path / "programme";
    const auto read = [&file] (const std::vector<char>& data)
    {
        writeFile (file, data);
        return readPluginBinary (file);
    };
    for (const auto make : { +[] (const std::vector<std::string>& e) { return fakePe (e); }, +[] (const std::vector<std::string>& e) { return fakeElf (e); } })
    {
        const auto vst2 = read (make ({ "autre", "VSTPluginMain" })), vst3 = read (make ({ "GetPluginFactory" })), nothing = read (make ({ "rien" }));
        REQUIRE (vst2);
        REQUIRE (vst3);
        REQUIRE (nothing);
        CHECK (vst2->vst2);
        CHECK_FALSE (vst2->vst3);
        CHECK (vst3->vst3);
        CHECK_FALSE (vst3->vst2);
        CHECK_FALSE (nothing->vst2);
        CHECK (vst2->machine == PluginBinary::Machine::x64);

        // Coupé n'importe où, ou un octet faux : une réponse, jamais un plantage.
        const auto whole = make ({ "autre", "VSTPluginMain", "GetPluginFactory" });
        for (size_t size = 0; size < whole.size(); size += 7)
            read ({ whole.begin(), whole.begin() + (std::ptrdiff_t) size });
        for (size_t i = 0; i < whole.size(); ++i)
        {
            auto damaged = whole;
            damaged[i] = '\xff';
            read (damaged);
        }
    }
    for (const auto& make : { +[] (const std::vector<std::string>& exports) { return fakePe (exports); }, +[] (const std::vector<std::string>& exports) { return fakeElf (exports); } })
    {
        CHECK (read (make ({ "main" }))->vst2);
        CHECK_FALSE (read (make ({ "main", "a", "b", "c", "d" }))->vst2); // un programme comme un autre
    }
    CHECK (read (fakePe ({ "VSTPluginMain" }, 0x14c))->machine == PluginBinary::Machine::x86);
    CHECK_FALSE (read ({}));
    CHECK_FALSE (read (std::vector<char> (4096, 'x')));
    CHECK_FALSE (readPluginBinary (folder.path / "absent"));
    CHECK_FALSE (readPluginBinary (folder.path));
}

TEST_CASE ("un plugin impossible à charger est expliqué sans être lancé")
{
    const TemporaryFolder folder ("vst3");
    const auto file = folder.path / "A.vst3";
    const auto problem = [&file] (const std::vector<char>& data)
    {
        writeFile (file, data);
        return vst3Problem (file);
    };
    CHECK (problem (fakeLibrary ({ "GetPluginFactory" })).empty());
    CHECK (problem (fakeLibrary ({ "autre" })).find ("n'en est pas un") != std::string::npos);
    CHECK (problem ({ 'a', 'b' }).find ("endommagé") != std::string::npos);
    CHECK (problem (fakePe ({ "GetPluginFactory" }, 0x14c)).size() > 0);
    CHECK (problem (fakeElf ({ "GetPluginFactory" }, 3)).size() > 0);

    const auto bundle = folder.path / "B.vst3";
    fs::create_directories (bundle);
    CHECK (vst3Problem (bundle).find ("incomplet") != std::string::npos);
    fs::create_directories (bundle / "Contents" / toPath ("日本-語")); // hors de l'alphabet d'un Windows français
    CHECK (vst3Problem (bundle).size() > 0);
    fs::create_directories (bundle / "Contents" / "MacOS");
    CHECK (vst3Problem (bundle).find ("MacOS") != std::string::npos);
   #if defined(_WIN32)
    writeFile (bundle / "Contents" / "x86_64-win" / "B.vst3", fakeLibrary ({ "GetPluginFactory" }));
   #else
    writeFile (bundle / "Contents" / "x86_64-linux" / "B.so", fakeLibrary ({ "GetPluginFactory" }));
   #endif
    CHECK (vst3Problem (bundle).empty());

    writeFile (file, fakeLibrary ({ "VSTPluginMain" }));
    CHECK (vst2Problem (file).empty());
   #if defined(_WIN32)
    writeFile (file, fakePe ({ "VSTPluginMain" }, 0x14c));
   #else
    auto old = fakeElf ({ "VSTPluginMain" }, 3);
    old[4] = 1; // 32 bits
    writeFile (file, old);
   #endif
    CHECK (vst2Problem (file).find ("32 bits") != std::string::npos);
}

TEST_CASE ("le parcours trouve tout, une seule fois")
{
    const TemporaryFolder folder ("parcours");
    const auto& root = folder.path;
    std::map<std::string, FileKind> expected;
    for (int i = 0; i < 40; ++i)
        for (int j = 0; j < 12; ++j)
        {
            const auto sub = "Marque " + std::to_string (i) + "/Série " + std::to_string (j);
            writeFile (root / toPath (sub) / "a.txt");
            writeFile (root / toPath (sub) / toPath ("Écho.vst3"), {});
            expected.emplace (fromPath (toPath (sub + "/Écho.vst3")), FileKind::vst3);
        }
    writeFile (root / "Bundle.vst3" / "Contents" / "x86_64-linux" / "Bundle.vst3"); // l'intérieur ne compte pas
    writeFile (root / "scenes" / "Live.reka");
    writeFile (root / "scenes" / "Voix.rekafx");
    writeFile (root / "vieux" / (std::string ("Comp") + kLibraryExtension), fakeLibrary ({ "VSTPluginMain" }));
    writeFile (root / "vieux" / (std::string ("moteur") + kLibraryExtension), fakeLibrary ({ "autre" }));
    writeFile (root / "vieux" / (std::string ("abime") + kLibraryExtension), { 'M', 'Z' });
    writeFile (root / "node_modules" / "Piege.vst3");
    expected.emplace ("Bundle.vst3", FileKind::vst3);
    expected.emplace ("scenes/Live.reka", FileKind::reka);
    expected.emplace ("scenes/Voix.rekafx", FileKind::rekafx);
    expected.emplace (std::string ("vieux/Comp") + kLibraryExtension, FileKind::vst2);

    for (const int threads : { 1, 3, 16 })
    {
        CAPTURE (threads);
        DiskWalker walker;
        const auto found = walk (walker, root, { { root, root / "scenes", root }, false, threads }); // le même dossier, donné trois fois
        CHECK (found == expected);
        const auto progress = walker.progress();
        CHECK (progress.found == expected.size());
        CHECK (progress.folders == 1 + 40 * 13 + 2);
        CHECK (progress.fraction == 1.0);
        CHECK (progress.current.starts_with (fromPath (root)));

        // La bibliothèque déjà écartée est reconnue sans être rouverte ; modifiée, elle est relue.
        CHECK (walker.rejected.size() == 1);
        CHECK (walk (walker, root, { { root }, false, threads }) == expected);
        CHECK (walker.rejected.size() == 1);
    }
    DiskWalker walker;
    walk (walker, root, { { root } });
    const auto engine = root / "vieux" / (std::string ("moteur") + kLibraryExtension);
    writeFile (engine, fakeLibrary ({ "autre", "VSTPluginMain" }));
    CHECK (walk (walker, root, { { root } }).size() == expected.size() + 1);
}

TEST_CASE ("le parcours survit aux dossiers absents, interdits et aux liens en boucle")
{
    const TemporaryFolder folder ("obstacles");
    const auto root = folder.path / "racine", elsewhere = folder.path / "ailleurs";
    writeFile (root / "A.vst3");
    writeFile (root / "secret" / "B.vst3");
    writeFile (elsewhere / "C.vst3");
    writeFile (elsewhere / "D.reka");

    DiskWalker walker;
    CHECK (walk (walker, folder.path, { { folder.path / "nulle part" } }).empty());
    CHECK (walker.progress().brokenLinks == 1);
    CHECK (walk (walker, folder.path, {}).empty());

    std::error_code error;
    fs::create_directory_symlink (root, root / "boucle", error);
    if (error) // Windows sans le mode développeur : pas de liens symboliques
        return;
    fs::create_directory_symlink (elsewhere, root / "lien");
    fs::create_directory_symlink (elsewhere, root / "même lien");
    fs::create_symlink (elsewhere / "C.vst3", root / "Raccourci.vst3");
    fs::create_symlink (folder.path / "disparu.vst3", root / "Mort.vst3");
   #if ! defined(_WIN32)
    fs::permissions (root / "secret", fs::perms::none);
   #endif
    std::vector<std::string> names;
    CHECK (walker.run ({ { root } }, [&] (FoundFile f) { names.push_back (f.path.filename().string()); }, {}));
    std::ranges::sort (names);
    names.erase (std::unique (names.begin(), names.end()), names.end()); // C.vst3 : par son lien et par son dossier, selon l'ordre
    const auto denied = walker.progress().denied;
    CHECK (walker.progress().brokenLinks == 1);
    if (denied == 1)
        CHECK (names == std::vector<std::string> { "A.vst3", "C.vst3", "D.reka" });
    else // l'administrateur lit tout
        CHECK (names == std::vector<std::string> { "A.vst3", "B.vst3", "C.vst3", "D.reka" });
   #if ! defined(_WIN32)
    fs::permissions (root / "secret", fs::perms::owner_all);
   #endif
}

TEST_CASE ("tout l'ordinateur n'oublie pas un dossier choisi, même dans un endroit d'ordinaire laissé de côté")
{
    CHECK (isLeftAside ("/home/a/.cache/plugins"));
    CHECK (isLeftAside ("/home/a/projet/node_modules/x"));
    CHECK_FALSE (isLeftAside ("/home/a/.vst3/Marque"));
    CHECK_FALSE (isLeftAside ("/opt/plugins"));
}

TEST_CASE ("les dossiers réseau et ceux du système ne sont pas des disques de la machine")
{
    const auto foreign = foreignMounts ("/dev/sda2 / ext4 rw 0 0\nproc /proc proc rw 0 0\n/dev/sdb1 /media/cle\\040usb vfat rw 0 0\n"
                                        "serveur:/x /mnt/mon\\040serveur nfs4 rw 0 0\nillisible\n\n");
    CHECK (foreign == std::unordered_set<std::string> { "/proc", "/mnt/mon serveur" });
}

TEST_CASE ("un parcours s'interrompt aussitôt")
{
    const TemporaryFolder folder ("arret");
    for (int i = 0; i < 300; ++i)
        writeFile (folder.path / std::to_string (i) / "A.vst3");
    DiskWalker walker;
    std::stop_source stop;
    int found = 0;
    CHECK_FALSE (walker.run ({ { folder.path }, false, 4 }, [&] (FoundFile) { if (++found == 10) stop.request_stop(); }, stop.get_token()));
    CHECK (found < 50);
    CHECK (walker.progress().fraction < 1.0);
    CHECK (walker.run ({ { folder.path } }, [] (FoundFile) {}, {})); // et repart
}

TEST_CASE ("un raccourci Windows mène à sa cible")
{
    const TemporaryFolder folder ("raccourci");
    const auto file = folder.path / "a.lnk";
    Bytes b (0x4c + 0x24);
    b.put<uint32_t> (0, 0x4c).put<uint32_t> (20, 2); // sans liste de cible, avec un emplacement
    b.put<uint32_t> (0x4c + 4, 0x24).put<uint32_t> (0x4c + 8, 1);
    const auto wide = [&b] (const std::u16string& text)
    {
        const auto at = b.data.size();
        b.data.resize (at + (text.size() + 1) * 2);
        for (size_t i = 0; i < text.size(); ++i)
            b.put<char16_t> (at + i * 2, text[i]);
        return (uint32_t) (at - 0x4c);
    };
    b.put<uint32_t> (0x4c + 28, wide (u"/plugins/été"));
    b.put<uint32_t> (0x4c + 32, wide (u"/fin"));
    writeFile (file, b.data);
    REQUIRE (readShortcut (file));
    CHECK (fromPath (*readShortcut (file)) == "/plugins/été/fin");

    for (size_t size = 0; size < 0x4c + 28; ++size)
    {
        writeFile (file, { b.data.begin(), b.data.begin() + (std::ptrdiff_t) size });
        CHECK_FALSE (readShortcut (file));
    }
    CHECK_FALSE (readShortcut (folder.path / "absent.lnk"));
}

TEST_CASE ("un nom de fichier invalide ne gêne personne")
{
    CHECK (isUtf8 ("Été 日本 🎛"));
    CHECK_FALSE (isUtf8 ("\xff"));
    CHECK_FALSE (isUtf8 ("a\xc3"));
    CHECK_FALSE (isUtf8 ("\xe9t\xe9"));
   #if ! defined(_WIN32)
    CHECK (fromFoundPath (fs::path ("\xe9t\xe9.vst3")).empty());
   #endif
}

// À la main : reka_advanced_unit_tests --test-case="tout l'ordinateur" --no-skip
TEST_CASE ("tout l'ordinateur" * doctest::skip())
{
    DiskWalker walker;
    for (int pass = 0; pass < 2; ++pass)
    {
        const auto start = std::chrono::steady_clock::now();
        std::map<FileKind, int> kinds;
        CHECK (walker.run ({ {}, true }, [&] (FoundFile f) { ++kinds[f.kind]; }, {}));
        const auto p = walker.progress();
        std::cout << p.folders << " dossiers, " << p.files << " fichiers, " << p.found << " trouvés, " << p.denied << " refusés, " << p.brokenLinks << " liens morts, "
                  << std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - start).count() << " ms\n";
    }
}
