// Hébergement VST2 et VST3 de bout en bout : analyse, plantages, chargement, audio, état, fenêtres.
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include "HostFixture.h"
#include "host/HostedPlugin.h"
#include "host/PluginWindows.h"
#include "routing/SimulatedBackend.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

using namespace c1202;
using Fixture = HostFixture;

TEST_CASE ("analyse : le bon plugin est trouvé, le planteur et le figé sont bloqués, sans dommage")
{
    Fixture f;
    f.install (C1202_TEST_PLUGIN);
    f.install (C1202_CRASHING_PLUGIN);
    const auto hanging = f.install (C1202_HANGING_PLUGIN);
    {
        PluginHost host (f.data);
        f.scan (host);
        REQUIRE (Fixture::testPlugin (host) != nullptr);
        CHECK (Fixture::problemOf (host, "Crashing").contains (utf8 ("planté")));
        CHECK (Fixture::problemOf (host, "Hanging").contains (utf8 ("Ne répond pas")));
    }

    // Au démarrage suivant, tout vient du cache : aucun fichier n'est rouvert.
    PluginHost host (f.data);
    REQUIRE (Fixture::testPlugin (host) != nullptr);
    CHECK (host.catalog().blocked().size() >= 2);
    f.scan (host);
    CHECK (host.scanner().progress().total == 0);

    // Un plugin désinstallé disparaît ; un plugin bloqué peut être réessayé.
    hanging.deleteRecursively();
    host.catalog().unblockAll();
    f.scan (host);
    CHECK (Fixture::problemOf (host, "Hanging").isEmpty());
    CHECK (Fixture::problemOf (host, "Crashing").isNotEmpty());
}

TEST_CASE ("chargement, audio, latence, état et fenêtre")
{
    Fixture f;
    f.install (C1202_TEST_PLUGIN);
    PluginHost host (f.data);
    f.scan (host);
    const auto* description = Fixture::testPlugin (host);
    REQUIRE (description != nullptr);

    auto slot = PluginHost::slotFor (*description);
    std::string error;
    auto effect = host.loadPlugin (slot, error);
    CAPTURE (error);
    REQUIRE (effect != nullptr);
    CHECK_FALSE (f.data.getChildFile ("plugin-en-chargement.txt").existsAsFile());

    constexpr int kBlock = 256;
    std::vector<float> l (kBlock), r (kBlock);
    float* stereo[2] { l.data(), r.data() };
    const auto slotInRack = std::make_shared<RackSlot> (effect);
    {
        // Comme dans la console : le plugin calcule à part, un bloc plus tard.
        Rack apart;
        apart.setEntries ({ { slotInRack, false } });
        apart.prepare (48000.0, kBlock);
        CHECK (apart.latencySamples() == kBlock + 64);
        std::vector<float> heard;
        for (int b = 0; b < 4; ++b)
        {
            std::fill (l.begin(), l.end(), 0.0f);
            std::fill (r.begin(), r.end(), 0.0f);
            l[0] = b == 0 ? 1.0f : 0.0f;
            apart.process (stereo, kBlock);
            heard.insert (heard.end(), l.begin(), l.end());
            apart.waitUntilIdle();
        }
        CHECK (apart.lateCount() == 0);
        CHECK (heard[kBlock + 64] == doctest::Approx (0.5f));
        CHECK (heard[64] == 0.0f);
    }

    Rack rack; // la suite, bloc par bloc, sans attendre
    rack.setProtected (false);
    rack.setEntries ({ { slotInRack, false } });
    rack.prepare (48000.0, kBlock);
    CHECK (rack.latencySamples() == 64);
    std::fill (l.begin(), l.end(), 0.0f);
    std::fill (r.begin(), r.end(), 0.0f);
    l[0] = 1.0f;
    r[0] = -1.0f;
    rack.process (stereo, kBlock);
    CHECK (l[64] == doctest::Approx (0.5f));
    CHECK (r[64] == doctest::Approx (-0.5f));
    CHECK (l[0] == 0.0f);

    // L'état suit le plugin d'une instance à l'autre.
    auto& plugin = dynamic_cast<HostedPlugin&> (*effect);
    for (auto* p : plugin.instance().getParameters())
        if (p->getName (32) == "Gain")
            p->setValue (0.25f);
    for (int i = 0; i < 4; ++i) // le paramètre passe par le thread audio du plugin
        rack.process (stereo, kBlock);
    CHECK (effect->stateMayHaveChanged());
    slot.pluginState = effect->saveState();
    CHECK_FALSE (slot.pluginState.empty());
    CHECK_FALSE (effect->stateMayHaveChanged()); // la sauvegarde automatique le laissera tranquille
    for (int i = 0; i < 4; ++i)
        rack.process (stereo, kBlock);
    CHECK_FALSE (effect->stateMayHaveChanged());
    for (auto* p : plugin.instance().getParameters())
        if (p->getName (32) == "Gain")
            p->setValueNotifyingHost (0.25f);
    CHECK (effect->stateMayHaveChanged());
    effect->saveState();
    auto second = host.loadPlugin (slot, error);
    REQUIRE (second != nullptr);
    CHECK (second->saveState() == slot.pluginState);

    if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr)
    {
        juce::DocumentWindow console ("Console", juce::Colours::black, 0);
        PluginWindows windows;
        windows.stayInFrontOf (console);
        windows.show (*effect, "Test");
        CHECK (windows.isOpen (*effect));
        // Le système la garde devant la console.
        const auto& desktop = juce::Desktop::getInstance();
        int attached = 0;
        for (int i = 0; i < desktop.getNumComponents(); ++i)
            if (auto* c = desktop.getComponent (i); c->getName() == "Test")
            {
                attached += c->getPeer()->getAssociatedComponent() == &console ? 1 : 0;
                console.setVisible (true);
                console.toFront (true);
                pumpUntil ([] { return false; }, 100);
               #if JUCE_WINDOWS
                bool consoleIsBehind = false;
                for (auto w = (HWND) c->getPeer()->getNativeHandle(); w != nullptr; w = GetWindow (w, GW_HWNDNEXT))
                    consoleIsBehind = consoleIsBehind || w == (HWND) console.getPeer()->getNativeHandle();
                CHECK (consoleIsBehind);
               #endif
            }
        CHECK (attached == 1);
        pumpUntil ([] { return false; }, 200);
        windows.show (*effect, "Test");
        windows.close (*effect);
        CHECK_FALSE (windows.isOpen (*effect));
        CHECK (effect->stateMayHaveChanged());
    }
    else
        MESSAGE ("pas d'écran : fenêtre non testée");
}

TEST_CASE ("un VST2 se charge, traite le son et retrouve ses réglages")
{
    Fixture f;
    f.install (C1202_TEST_VST2_GAIN);
    f.install (C1202_TEST_VST2_BLOC);
    PluginHost host (f.data);
    f.scan (host);
    CHECK (host.catalog().blocked().empty());
    const auto plugins = host.catalog().plugins();
    REQUIRE (plugins.size() == 2);
    for (const auto& description : plugins)
    {
        CAPTURE (description.name);
        CHECK (description.pluginFormatName == "VST");
        CHECK (juce::StringArray { "Vieux Gain", "Vieux Bloc" }.contains (description.name)); // et non celui du fichier
        CHECK (description.manufacturerName == "REKA Advanced");
        CHECK_FALSE (description.isInstrument);
        auto slot = PluginHost::slotFor (description);
        std::string error;
        const auto effect = host.loadPlugin (slot, error);
        CAPTURE (error);
        REQUIRE (effect != nullptr);

        constexpr int kBlock = 128;
        const auto level = [] (IRackEffect& e)
        {
            std::vector<float> l (kBlock, 1.0f), r (kBlock, -1.0f);
            float* stereo[2] { l.data(), r.data() };
            e.process (stereo, kBlock);
            CHECK (r[5] == -l[5]);
            return l[5];
        };
        effect->prepare (48000.0, kBlock);
        CHECK (effect->latencySamples() == 32);
        CHECK (level (*effect) == doctest::Approx (0.5f));

        dynamic_cast<HostedPlugin&> (*effect).instance().getParameters()[0]->setValue (0.75f);
        CHECK (level (*effect) == doctest::Approx (0.75f));
        slot.pluginState = effect->saveState();
        const auto second = host.loadPlugin (slot, error);
        REQUIRE (second != nullptr);
        second->prepare (44100.0, kBlock);
        CHECK (level (*second) == doctest::Approx (0.75f));
        CHECK (second->name() == description.name.toStdString());

        if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() == nullptr)
            continue;
        PluginWindows windows;
        windows.show (*effect, "Test");
        pumpUntil ([] { return false; }, 200);
        CHECK (windows.isOpen (*effect));
        windows.close (*effect);
        CHECK_FALSE (windows.isOpen (*effect));
    }
}

TEST_CASE ("une scène venue de l'autre OS retrouve le plugin ; un plugin absent est expliqué")
{
    Fixture f;
    f.install (C1202_TEST_PLUGIN);
    PluginHost host (f.data);
    f.scan (host);
    const auto* description = Fixture::testPlugin (host);
    REQUIRE (description != nullptr);
    std::string error;

    auto slot = PluginHost::slotFor (*description);
    slot.plugin.name = "Ancien nom";
    slot.plugin.windowsPath = "C:\\VST3\\X.vst3";
    slot.plugin.linuxPath = "/nulle/part.vst3";
    CHECK (host.loadPlugin (slot, error) != nullptr); // par l'identifiant
    CHECK (slot.plugin.name == "Console Test");
   #if ! JUCE_WINDOWS
    CHECK (slot.plugin.windowsPath == "C:\\VST3\\X.vst3");
    CHECK (slot.plugin.linuxPath == description->fileOrIdentifier.toStdString());
   #endif

    slot.plugin.uid = "0";
    CHECK (host.loadPlugin (slot, error) != nullptr); // par le nom
    slot.plugin.uid = "0";
    slot.plugin.name = "Inconnu";
    CHECK (host.loadPlugin (slot, error) == nullptr);
    CHECK (error.find ("Introuvable") != std::string::npos);

    slot = PluginHost::slotFor (*description);
    host.setLoadingEnabled (false);
    CHECK (host.loadPlugin (slot, error) == nullptr);
}

TEST_CASE ("un plugin qui a fait tomber l'application au chargement est bloqué au démarrage suivant")
{
    Fixture f;
    f.install (C1202_TEST_PLUGIN);
    juce::String file;
    {
        PluginHost host (f.data);
        f.scan (host);
        REQUIRE (Fixture::testPlugin (host) != nullptr);
        file = Fixture::testPlugin (host)->fileOrIdentifier;
    }
    f.data.getChildFile ("plugin-en-chargement.txt").replaceWithText ("VST3\n" + file + "\n");
    PluginHost host (f.data);
    CHECK (Fixture::testPlugin (host) == nullptr);
    CHECK (host.catalog().blocked().size() == 1);
}

TEST_CASE ("dans la console complète : le plugin traite le master et son état part dans la scène")
{
    Fixture f;
    f.install (C1202_TEST_PLUGIN);
    PluginHost host (f.data);
    f.scan (host);
    const auto* description = Fixture::testPlugin (host);
    REQUIRE (description != nullptr);

    SimulatedBackend backend;
    ConsoleController console (backend, host);
    constexpr RackId master { RackId::Kind::master, 0 };
    console.addSlot (master, PluginHost::slotFor (*description));
    console.start();
    REQUIRE (pumpUntil ([&] { console.pump(); return console.slots (master)[0].latencySamples == 64 && console.engine().sampleRate() > 0; }));
    CHECK (pumpUntil ([&] { console.pump(); return console.levels().buses[A1].left > 0.0f; }));
    CHECK (console.slots (master)[0].problem.empty());
    CHECK_FALSE (console.captureScene().master.insert.slots[0].pluginState.empty());
    console.stop();
}

TEST_CASE ("scène ouverte avant l'analyse : le plugin arrive ensuite, sauf si la protection après plantage est active")
{
    Fixture f;
    f.install (C1202_TEST_PLUGIN);
    SlotState slot;
    slot.kind = SlotState::Kind::plugin;
    slot.plugin.format = "VST3";
    slot.plugin.name = "Console Test";
    slot.plugin.manufacturer = "REKA Advanced";
    auto scene = ConsoleState::makeDefault();
    scene.master.insert.slots = { slot };

    PluginHost host (f.data);
    SimulatedBackend backend;
    ConsoleController console (backend, host);
    constexpr RackId master { RackId::Kind::master, 0 };
    host.setLoadingEnabled (false);
    console.loadScene (scene, true);
    f.scan (host);
    REQUIRE (Fixture::testPlugin (host) != nullptr);
    console.loadMissingPlugins();
    CHECK (console.slots (master)[0].effect == nullptr);

    host.setLoadingEnabled (true);
    console.loadMissingPlugins();
    CHECK (console.slots (master)[0].effect != nullptr);
    CHECK (console.slots (master)[0].problem.empty());
}

int main (int argc, char** argv)
{
    // Ce même exécutable sert d'analyseur, comme l'application.
    juce::StringArray arguments;
    for (int i = 1; i < argc; ++i)
        arguments.add (juce::String::fromUTF8 (argv[i]));
    if (const auto exitCode = PluginScanner::runChildIfRequested (arguments))
        return *exitCode;

    const juce::ScopedJuceInitialiser_GUI juceRuntime;
    doctest::Context context (argc, argv);
    return context.run();
}
