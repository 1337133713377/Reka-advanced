// L'analyse de bout en bout : tout ce qui se trouve sur un disque réel, bon ou mauvais.
#include "FakeBinary.h"
#include "HostFixture.h"


using namespace c1202;

namespace
{
const LibraryItem* find (const std::vector<LibraryItem>& items, const std::string& name)
{
    for (const auto& i : items)
        if (i.name == name)
            return &i;
    return nullptr;
}

void write (const juce::File& file, const std::vector<char>& data = {})
{
    file.getParentDirectory().createDirectory();
    REQUIRE ((data.empty() ? file.create().wasOk() : file.replaceWithData (data.data(), data.size())));
}
} // namespace

TEST_SUITE_BEGIN ("scanner");

TEST_CASE_FIXTURE (HostFixture, "la bibliothèque réunit plugins et chaînes, et explique ce qui ne marchera pas")
{
    install (C1202_TEST_PLUGIN);
    sample ("reka.reka");
    sample ("Voix radio.rekafx");
    sample ("projet.rpp");
    write (plugins.getChildFile ("Vide.vst3"));
    write (plugins.getChildFile ("Sous dossier").getChildFile (utf8 ("Abîmé.vst3")), { 'M', 'Z', 0, 1 });
    write (plugins.getChildFile ("Faux.reka"), { 'P', 'K' });
    write (plugins.getChildFile ("photo.jpg"));
    write (plugins.getChildFile (juce::String ("Ancien") + test::kLibraryExtension), test::fakeLibrary ({ "VSTPluginMain" }));
    write (plugins.getChildFile (juce::String ("moteur") + test::kLibraryExtension), test::fakeLibrary ({ "autre" }));
    REQUIRE (plugins.getChildFile ("Dossier.vst3").createDirectory());

    PluginHost host (data);
    scan (host);
    const auto progress = host.scanner().progress();
    CHECK_FALSE (progress.cancelled);
    CHECK (progress.fraction == 1.0);
    CHECK (progress.walk.found == 9);
    CHECK (progress.added == 9);
    CHECK (progress.failed == 4);

    const auto items = host.library();
    CHECK (items.size() == 9);
    REQUIRE (find (items, "Console Test") != nullptr);
    const auto& good = *find (items, "Console Test");
    CHECK (good.status == LibraryItem::Status::ready);
    CHECK (good.maker == "REKA Advanced");
    CHECK (good.kind == scan::FileKind::vst3);
    CHECK (good.modified > 0);
    CHECK_FALSE (good.id.empty());

    REQUIRE (find (items, "reka") != nullptr);
    const auto& backup = *find (items, "reka");
    CHECK (backup.kind == scan::FileKind::reka);
    CHECK (backup.contents == std::vector<std::string> { "Voix claire (Console Test)", "Console Test", "Absent", "Console Test" });
    CHECK (backup.note == "Un de ses effets manque sur cet ordinateur.");
    REQUIRE (find (items, "Voix radio") != nullptr);
    CHECK (find (items, "Voix radio")->kind == scan::FileKind::rekafx);

    REQUIRE (find (items, "projet") != nullptr);
    const auto& project = *find (items, "projet");
    CHECK (project.kind == scan::FileKind::rpp);
    CHECK (project.isChain());
    CHECK (project.contents == std::vector<std::string> { "Vieux Gain", "Console Test", "Vieux Bloc", "Compresseur absent", "Console Test", "Console Test" });

    for (const auto* name : { "Vide", "Abîmé", "Faux", "Dossier", "Ancien" })
    {
        CAPTURE (name);
        REQUIRE (find (items, name) != nullptr);
        CHECK (find (items, name)->status == LibraryItem::Status::blocked);
        CHECK_FALSE (find (items, name)->note.empty());
    }
    CHECK (find (items, "Ancien")->modified > 0);

    // Tout est gardé d'un lancement à l'autre, et rien n'est rouvert.
    PluginHost again (data);
    CHECK (again.library().size() == 9);
    CHECK (find (again.library(), "reka")->contents == backup.contents);
    CHECK (again.chains().entries().at (utf8 (project.path.c_str())).document.isProject);
    scan (again);
    CHECK (again.scanner().progress().total == 0);
    CHECK (again.scanner().progress().added == 0);
    CHECK (again.library().size() == 9);
}

TEST_CASE_FIXTURE (HostFixture, "analyse suivante : ajouts, modifications et disparitions, sans le reste")
{
    const auto plugin = install (C1202_TEST_PLUGIN);
    const auto chain = sample ("Voix radio.rekafx");
    PluginHost host (data);
    scan (host);
    CHECK (host.library().size() == 2);

    chain.deleteFile();
    sample ("banana.reka");
    write (plugins.getChildFile ("Nouveau.vst3"));
    scan (host);
    CHECK (host.scanner().progress().total == 1); // le seul plugin nouveau
    CHECK (host.scanner().progress().added == 2);
    const auto items = host.library();
    CHECK (items.size() == 3);
    CHECK (find (items, "Voix radio") == nullptr);
    CHECK (find (items, "banana") != nullptr);

    // Un dossier retiré emporte ce qu'il contenait, sauf si un autre dossier choisi le couvre.
    host.forgetFolder (plugins.getFullPathName(), { root.getFullPathName() });
    CHECK (host.library().size() == 3);
    host.forgetFolder (plugins.getFullPathName(), {});
    CHECK (host.library().empty());
}

TEST_CASE_FIXTURE (HostFixture, "un dossier choisi par un lien emporte aussi ce qu'il contenait")
{
    write (plugins.getChildFile ("B.vst3"));
    const auto link = root.getChildFile ("lien");
    if (! plugins.createSymbolicLink (link, true)) // Windows le réserve aux administrateurs et aux développeurs
        return;
    PluginHost host (data);
    host.scanner().systemFolders = false;
    host.scanner().scan ({ link.getFullPathName() });
    REQUIRE (pumpUntil ([&] { return ! host.scanner().progress().running && host.library().size() == 1; }));
    host.forgetFolder (link.getFullPathName(), { plugins.getFullPathName() });
    CHECK (host.library().size() == 1); // choisi aussi sous son vrai nom
    host.forgetFolder (link.getFullPathName(), {});
    CHECK (host.library().empty());
}

TEST_CASE_FIXTURE (HostFixture, "une analyse annulée garde ce qu'elle a trouvé, et la suivante termine le travail")
{
    install (C1202_TEST_PLUGIN);
    install (C1202_HANGING_PLUGIN);
    PluginHost host (data);
    host.scanner().systemFolders = false;
    host.scanner().timeoutMs     = 60000;
    host.scanner().scan ({ plugins.getFullPathName() });
    REQUIRE (pumpUntil ([&] { return host.scanner().progress().done == 1; }));
    CHECK (host.scanner().progress().current.contains ("Hanging")); // le seul encore ouvert
    const auto during = host.scanner().progress();
    CHECK (during.running);
    CHECK (during.total == 2);
    CHECK (during.fraction >= 0.6);
    CHECK (during.fraction < 1.0);
    REQUIRE (pumpUntil ([&] { return host.library().size() == 2; })); // déjà dans la liste
    CHECK (find (host.library(), "Hanging")->status == LibraryItem::Status::pending);

    const auto start = juce::Time::getMillisecondCounter();
    host.scanner().cancel();
    REQUIRE (pumpUntil ([&] { return ! host.scanner().progress().running; }));
    CHECK (juce::Time::getMillisecondCounter() - start < 3000);
    CHECK (host.scanner().progress().cancelled);
    CHECK (find (host.library(), "Hanging")->status == LibraryItem::Status::pending);

    scan (host, 1000);
    CHECK_FALSE (host.scanner().progress().cancelled);
    CHECK (find (host.library(), "Hanging")->status == LibraryItem::Status::blocked);
    CHECK (find (host.library(), "Console Test") != nullptr);
}

TEST_CASE_FIXTURE (HostFixture, "une nouvelle demande remplace l'analyse en cours")
{
    const auto hanging = install (C1202_HANGING_PLUGIN);
    const auto other = root.getChildFile ("autre");
    write (other.getChildFile ("B.vst3"));
    PluginHost host (data);
    host.scanner().systemFolders = false;
    host.scanner().timeoutMs     = 60000;
    host.scanner().scan ({ plugins.getFullPathName() });
    REQUIRE (pumpUntil ([&] { return host.scanner().progress().total == 1; }));
    // Déplacé, et non effacé : Windows refuse d'effacer un plugin que le processus d'analyse a déjà ouvert.
    REQUIRE (pumpUntil ([&] { return hanging.moveFileTo (root.getChildFile ("ailleurs")); }));
    host.scanner().scan ({ other.getFullPathName() });
    REQUIRE (pumpUntil ([&] { return ! host.scanner().progress().running && find (host.library(), "B") != nullptr && find (host.library(), "Hanging") == nullptr; }));
    CHECK (find (host.library(), "B")->status == LibraryItem::Status::blocked);
}

TEST_CASE_FIXTURE (HostFixture, "deux cents analyses à la suite : à la fin de chacune, tout est dans la bibliothèque")
{
    PluginHost host (data);
    host.scanner().systemFolders = false;
    int finished = 0, incomplete = 0;
    const auto name = [&] { return "P" + std::to_string (finished); };
    const auto next = [&]
    {
        write (plugins.getChildFile (juce::String (name()) + ".vst3"));
        host.scanner().scan ({ plugins.getFullPathName() });
    };
    host.scanner().onProgress = [&]
    {
        if (host.scanner().progress().running)
            return;
        const auto items = host.library();
        const auto* item = find (items, name());
        incomplete += item == nullptr || item->status != LibraryItem::Status::blocked ? 1 : 0;
        if (++finished < 200)
            next();
    };
    next();
    CHECK (pumpUntil ([&] { return finished >= 200; }));
    CHECK (incomplete == 0);
}

// À la main : reka_advanced_host_tests --test-case="tout l'ordinateur*" --no-skip
TEST_CASE_FIXTURE (HostFixture, "tout l'ordinateur, plugins vérifiés" * doctest::skip())
{
    PluginHost host (data);
    host.scanner().timeoutMs = 5000;
    for (int pass = 0; pass < 2; ++pass)
    {
        host.scanner().scan ({}, true);
        int turns = 0;
        auto longest = juce::Time::getMillisecondCounterHiRes(), before = longest;
        longest = 0;
        REQUIRE (pumpUntil ([&]
        {
            const auto now = juce::Time::getMillisecondCounterHiRes();
            longest = std::max (longest, now - std::exchange (before, now));
            ++turns;
            return ! host.scanner().progress().running;
        }, 600000));
        const auto p = host.scanner().progress();
        MESSAGE (p.walk.folders << " dossiers, " << p.walk.files << " fichiers, " << p.walk.found << " trouvés, " << p.failed << " inutilisables, "
                 << p.seconds << " s ; boucle de messages occupée " << longest << " ms au plus");
    }
}

TEST_SUITE_END();
