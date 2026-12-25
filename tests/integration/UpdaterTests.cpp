// Mise à jour complète depuis un petit serveur local, sur un faux programme dans un dossier temporaire.
#include <doctest/doctest.h>

#include "host/Updater.h"

#include <juce_cryptography/juce_cryptography.h>

#include <filesystem>
#include <map>

using namespace c1202;
using Step = Updater::Step;

namespace
{
// Sert des fichiers en mémoire, une requête par connexion. « lent » n'envoie que le début, puis attend.
class Site
{
public:
    Site()
    {
        REQUIRE (listener.createListener (0, "127.0.0.1"));
        worker = std::jthread ([this] (std::stop_token token)
        {
            while (! token.stop_requested())
            {
                if (listener.waitUntilReady (true, 50) != 1)
                    continue;
                const std::unique_ptr<juce::StreamingSocket> client (listener.waitForNextConnection());
                std::string request;
                char c = 0;
                while (client != nullptr && ! request.ends_with ("\r\n\r\n") && client->waitUntilReady (true, 2000) == 1 && client->read (&c, 1, true) == 1)
                    request += c;
                if (client == nullptr || request.size() < 6)
                    continue;
                const auto name = request.substr (5, request.find (' ', 5) - 5);
                std::string body;
                bool found = false;
                {
                    const std::scoped_lock lock (mutex);
                    if (const auto it = files.find (name); it != files.end())
                    {
                        body  = it->second;
                        found = true;
                    }
                }
                auto reply = (found ? "HTTP/1.0 200 OK\r\nContent-Length: " : "HTTP/1.0 404 Not Found\r\nContent-Length: ") + std::to_string (body.size()) + "\r\n\r\n";
                const bool slow = name == "lent";
                reply += slow ? body.substr (0, body.size() / 2) : body;
                client->write (reply.data(), (int) reply.size());
                while (slow && ! token.stop_requested() && client->waitUntilReady (true, 20) == 0) {} // jusqu'à ce que l'autre raccroche
            }
        });
    }
    ~Site() { worker.request_stop(); }

    void put (const std::string& name, const std::string& body) { const std::scoped_lock lock (mutex); files[name] = body; }
    void publish (int build, const std::string& file, const std::string& body, const std::string& announced)
    {
        put (file, body);
        const auto text = R"({"version":"0.2.0","build":)" + std::to_string (build) + R"(,"file":")" + file + R"(","size":)" + std::to_string (announced.size())
                        + R"(,"sha256":")" + juce::SHA256 (announced.data(), announced.size()).toHexString().toStdString() + R"(","notes":"Du neuf"})";
        put ("version.json", text);
        put ("version-linux.json", text);
    }
    std::string feed() const { return "http://127.0.0.1:" + std::to_string (listener.getBoundPort()) + "/"; }

private:
    juce::StreamingSocket listener;
    std::mutex mutex;
    std::map<std::string, std::string> files;
    std::jthread worker;
};

struct Fixture
{
    Fixture()
    {
        REQUIRE (folder.createDirectory());
        REQUIRE (program.replaceWithText ("ancien"));
    }
    ~Fixture() { folder.deleteRecursively(); }

    static Updater::Status settle (const Updater& updater)
    {
        for (int i = 0; i < 1000; ++i)
        {
            if (const auto s = updater.status(); s.step == Step::idle || s.step == Step::installed)
                return s;
            juce::Thread::sleep (10);
        }
        return updater.status();
    }
    int filesLeft() const { return folder.getNumberOfChildFiles (juce::File::findFiles); }

    Site site;
    juce::File folder = juce::File::createTempFile ("reka-advanced maj (été)");
    juce::File program = folder.getChildFile ("Reka.exe"), old = folder.getChildFile ("Reka.old.exe");
    const std::string fresh = "nouveau" + std::string (300000, 'x');
};
} // namespace

TEST_CASE_FIXTURE (Fixture, "mise à jour : trouvée, téléchargée, vérifiée, installée")
{
    site.publish (8, "Reka.exe", fresh, fresh);
    Updater updater ({ "0.1.0", 7, site.feed() }, program);
    updater.install(); // rien n'est encore connu : sans effet
    CHECK (updater.status().step == Step::idle);

    updater.check();
    auto s = settle (updater);
    CHECK (s.error == "");
    CHECK (s.checked);
    REQUIRE (s.update);
    CHECK (s.update->describe() == "0.2.0 (build 8)");
    CHECK (program.loadFileAsString() == "ancien"); // chercher n'installe rien

    updater.install();
    s = settle (updater);
    CHECK (s.error == "");
    CHECK (s.step == Step::installed);
    CHECK (s.received == fresh.size());
    CHECK (program.loadFileAsString().toStdString() == fresh);
    CHECK (old.loadFileAsString() == "ancien");
   #if JUCE_LINUX
    const auto rights = std::filesystem::status (program.getFullPathName().toStdString()).permissions();
    CHECK ((rights & std::filesystem::perms::owner_exec) != std::filesystem::perms::none);
   #endif

    CHECK (Updater::removePrevious (program));
    CHECK (Updater::removePrevious (program)); // déjà parti
    CHECK (filesLeft() == 1);
}

// Lancé à part par le test suivant : un programme ouvert, jusqu'à ce qu'on l'arrête.
TEST_CASE ("temoin" * doctest::skip()) { juce::Thread::sleep (30000); }

TEST_CASE_FIXTURE (Fixture, "mise à jour : le programme est remplacé pendant qu'il tourne")
{
    REQUIRE (juce::File::getSpecialLocation (juce::File::currentExecutableFile).copyFileTo (program));
    program.setExecutePermission (true); // Linux : la copie l'a perdu
    juce::ChildProcess running;
    REQUIRE (running.start (juce::StringArray { program.getFullPathName(), "--no-skip", "--test-case=temoin" }, 0));
    juce::Thread::sleep (1000);
    REQUIRE (running.isRunning());

    CHECK (Updater::replaceProgram (program, fresh) == "");
    CHECK (program.loadFileAsString().toStdString() == fresh);
    CHECK (running.isRunning());
   #if JUCE_WINDOWS
    CHECK_FALSE (Updater::removePrevious (program)); // encore ouvert : l'application y reviendra
   #endif
    running.kill();
    running.waitForProcessToFinish (5000);
    bool removed = false;
    for (int i = 0; i < 50 && ! (removed = Updater::removePrevious (program)); ++i)
        juce::Thread::sleep (100);
    CHECK (removed);
    CHECK (filesLeft() == 1);
}

TEST_CASE_FIXTURE (Fixture, "mise à jour : rien de plus récent")
{
    site.publish (7, "Reka.exe", fresh, fresh);
    for (const int mine : { 7, 9 })
    {
        Updater updater ({ "0.1.0", mine, site.feed() }, program);
        updater.check();
        const auto s = settle (updater);
        CHECK (s.checked);
        CHECK_FALSE (s.update);
    }
    Updater local ({ "0.1.0", 0, site.feed() }, program); // compilé à la main
    local.check();
    CHECK (local.status().step == Step::idle);
    CHECK_FALSE (settle (local).checked);
}

TEST_CASE_FIXTURE (Fixture, "mise à jour : un fichier abîmé ou incomplet n'est jamais installé")
{
    auto damaged = fresh;
    damaged[1000] = '?';
    for (const auto& served : { damaged, fresh.substr (0, 500), fresh + "x" })
    {
        site.publish (8, "Reka.exe", served, fresh);
        Updater updater ({ "0.1.0", 7, site.feed() }, program);
        updater.check();
        REQUIRE (settle (updater).update);
        updater.install();
        const auto s = settle (updater);
        CHECK (s.step == Step::idle);
        CHECK_FALSE (s.error.empty());
        CHECK (s.update); // on peut réessayer
        CHECK (program.loadFileAsString() == "ancien");
        CHECK (filesLeft() == 1);
    }
}

TEST_CASE_FIXTURE (Fixture, "mise à jour : serveur absent, description illisible")
{
    Updater updater ({ "0.1.0", 7, site.feed() }, program);
    updater.check(); // rien de publié : 404
    CHECK (settle (updater).error.find ("404") != std::string::npos);
    site.put ("version.json", "<html>");
    site.put ("version-linux.json", "<html>");
    updater.check();
    const auto s = settle (updater);
    CHECK (s.error.find ("illisible") != std::string::npos);
    CHECK_FALSE (s.checked);
    CHECK_FALSE (s.update);
}

TEST_CASE_FIXTURE (Fixture, "mise à jour : annuler, ou quitter, pendant le téléchargement")
{
    site.publish (8, "lent", fresh, fresh);
    const auto start = juce::Time::getMillisecondCounter();
    for (const bool quitting : { false, true })
    {
        auto updater = std::make_unique<Updater> (BuildInfo { "0.1.0", 7, site.feed() }, program);
        updater->check();
        REQUIRE (settle (*updater).update);
        updater->install();
        for (int i = 0; i < 500 && updater->status().received == 0; ++i)
            juce::Thread::sleep (10);
        CHECK (updater->status().step == Step::downloading);
        CHECK (updater->status().received > 0);
        if (! quitting)
        {
            updater->cancel();
            const auto s = settle (*updater);
            CHECK (s.step == Step::idle);
            CHECK (s.error == ""); // voulu : rien à signaler
        }
        updater.reset();
        CHECK (program.loadFileAsString() == "ancien");
        CHECK (filesLeft() == 1);
    }
    CHECK (juce::Time::getMillisecondCounter() - start < 10000);
}

TEST_CASE_FIXTURE (Fixture, "mise à jour : si le programme ne peut pas être remplacé, l'ancien reste")
{
    REQUIRE (old.createDirectory()); // un dossier non vide barre le chemin de l'ancien programme
    REQUIRE (old.getChildFile ("x").replaceWithText ("x"));
    CHECK (Updater::replaceProgram (program, fresh).isNotEmpty());
    CHECK (program.loadFileAsString() == "ancien");
    CHECK (filesLeft() == 1);
}
