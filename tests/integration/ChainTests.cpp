// Des fichiers produits par REKA lui-même (dossier tests/data), chargés jusque dans un vrai plugin.
#include "FakeBinary.h"
#include "HostFixture.h"

#include "core/util/Base64.h"
#include "host/ChainCatalog.h"
#include "host/ChainImport.h"
#include "host/RekaArchive.h"
#include "routing/SimulatedBackend.h"

#include <cstring>

using namespace c1202;

namespace
{
juce::File sampleFile (const char* name) { return juce::File (juce::String::fromUTF8 (C1202_TEST_DATA)).getChildFile (juce::String::fromUTF8 (name)); }

// Gain du plugin de test, tel qu'il l'enregistre lui-même.
float gainOf (IRackEffect& effect)
{
    const auto state = fromBase64 (effect.saveState());
    REQUIRE (state);
    const auto xml = juce::AudioProcessor::getXmlFromBinary (state->data(), (int) state->size());
    REQUIRE (xml != nullptr);
    juce::MemoryBlock component;
    REQUIRE (component.fromBase64Encoding (xml->getChildElementAllSubText ("IComponent", {})));
    return juce::MemoryInputStream (component, false).readFloat();
}
} // namespace

TEST_SUITE_BEGIN ("chains");

TEST_CASE_FIXTURE (HostFixture, "une sauvegarde de REKA revient dans la console avec les réglages de ses plugins")
{
    install (C1202_TEST_PLUGIN);
    PluginHost host (data);
    scan (host);
    const auto result = loadRekaFile (sampleFile ("reka.reka"));
    CAPTURE (result.error);
    REQUIRE (result);
    const auto& doc = *result.document;
    CHECK (doc.isBackup);
    CHECK (doc.host == "reka");
    REQUIRE (doc.strips.size() == 6);
    CHECK (doc.strips[0].name == "Voix");
    CHECK (doc.strips[2].strip == 5);

    const auto rack = ChainImporter (host.catalog()).rack (doc.strips[0]);
    REQUIRE (rack.slots.size() == 3);
    CHECK_FALSE (rack.bypass);
    CHECK_FALSE (rack.slots[0].bypass);
    CHECK (rack.slots[1].bypass);
    CHECK (rack.slots[2].plugin.name == "Absent");
    CHECK_FALSE (rack.slots[2].pluginState.empty()); // gardé pour le jour où le plugin sera là
    CHECK (ChainImporter (host.catalog()).presenceOf (doc.strips[0].effects[0]) == EffectPresence::ready);
    CHECK (ChainImporter (host.catalog()).presenceOf (doc.strips[0].effects[2]) == EffectPresence::missing);
    CHECK (ChainImporter (host.catalog()).rack (doc.strips[2]).bypass);

    SimulatedBackend backend;
    ConsoleController console (backend, host);
    constexpr RackId voice { RackId::Kind::channelPre, 0 };
    console.replaceRack (voice, rack);
    const auto slots = console.slots (voice);
    REQUIRE (slots.size() == 3);
    REQUIRE (slots[0].effect != nullptr);
    REQUIRE (slots[1].effect != nullptr);
    CHECK (slots[2].effect == nullptr);
    CHECK_FALSE (slots[2].problem.empty());
    CHECK (gainOf (*slots[0].effect) == doctest::Approx (0.25f));
    CHECK (gainOf (*slots[1].effect) == doctest::Approx (0.75f));
}

TEST_CASE_FIXTURE (HostFixture, "une chaîne partagée et un projet REAPER donnent les mêmes plugins, réglés")
{
    install (C1202_TEST_PLUGIN);
    PluginHost host (data);
    scan (host);
    std::string error;

    const auto shared = loadRekaFile (sampleFile ("Voix radio.rekafx"));
    REQUIRE (shared);
    CHECK_FALSE (shared.document->isBackup);
    CHECK (shared.document->name == "Voix radio");
    REQUIRE (shared.document->strips.size() == 1);
    CHECK (shared.document->strips[0].effects.size() == 3); // dont un effet JS, propre à REAPER
    auto rack = ChainImporter (host.catalog()).rack (shared.document->strips[0]);
    REQUIRE (rack.slots.size() == 2);
    auto effect = host.loadPlugin (rack.slots[0], error);
    REQUIRE (effect != nullptr);
    CHECK (gainOf (*effect) == doctest::Approx (0.25f));

    const auto project = loadRekaFile (sampleFile ("reaper.reka"));
    REQUIRE (project);
    const auto& strips = project.document->strips;
    REQUIRE (strips.size() == 7); // six entrées, et la piste sans entrée correspondante
    CHECK (strips[0].effects.size() == 5);
    CHECK (strips[0].effects[1].name == "Pro-Q 3");
    CHECK_FALSE (strips[1].enabled);
    REQUIRE (strips[2].effects.size() == 1); // piste « Appels », retrouvée par son nom
    CHECK (strips[2].effects[0].label() == "Émission");
    rack = ChainImporter (host.catalog()).rack (strips[2]);
    effect = host.loadPlugin (rack.slots.at (0), error);
    REQUIRE (effect != nullptr);
    CHECK (gainOf (*effect) == doctest::Approx (0.13f)); // 0,125, au pas de ce réglage
    CHECK (strips[6].name == "Ailleurs");
}

TEST_CASE_FIXTURE (HostFixture, "un projet REAPER se répartit sur les voies, VST2 et VST3 avec leurs réglages")
{
    install (C1202_TEST_PLUGIN);
    install (C1202_TEST_VST2_GAIN);
    install (C1202_TEST_VST2_BLOC);
    PluginHost host (data);
    scan (host);
    const auto result = loadRekaFile (sampleFile ("projet.rpp"));
    CAPTURE (result.error);
    REQUIRE (result);
    const auto& strips = result.document->strips;
    REQUIRE (strips.size() == 4); // ni la piste vide, ni celle de l'instrument
    CHECK (strips[0].name == "Voix principale");
    CHECK_FALSE (strips[1].enabled);
    CHECK (strips[3].isMaster);
    CHECK (result.document->notes.size() == 2);

    const ChainImporter importer (host.catalog());
    const auto level = [&host] (SlotState slot)
    {
        std::string error;
        const auto effect = host.loadPlugin (slot, error);
        CAPTURE (error);
        REQUIRE (effect != nullptr);
        effect->prepare (48000.0, 256);
        std::vector<float> l (256, 1.0f), r (256, 1.0f);
        float* stereo[2] { l.data(), r.data() };
        for (int i = 0; i < 4; ++i)
        {
            std::ranges::fill (l, 1.0f);
            effect->process (stereo, 256);
        }
        return l[200];
    };
    const auto voice = importer.rack (strips[0]);
    REQUIRE (voice.slots.size() == 2);
    CHECK (voice.slots[0].plugin.name == "Vieux Gain");
    CHECK (level (voice.slots[0]) == doctest::Approx (0.75f)); // un VST2 qui donne ses paramètres un à un
    CHECK (level (voice.slots[1]) == doctest::Approx (0.25f)); // un VST3
    const auto guitar = importer.rack (strips[1]);
    REQUIRE (guitar.slots.size() == 2);
    CHECK (guitar.bypass);
    CHECK (guitar.slots[0].bypass);
    CHECK (level (guitar.slots[0]) == doctest::Approx (0.625f)); // un VST2 qui donne un bloc
    CHECK (importer.presenceOf (strips[1].effects[1]) == EffectPresence::missing);
    CHECK (level (importer.rack (strips[3]).slots.at (0)) == doctest::Approx (0.5f));
}

TEST_CASE ("Banana et Equalizer APO")
{
    const auto banana = loadRekaFile (sampleFile ("banana.reka"));
    REQUIRE (banana);
    REQUIRE (banana.document->strips.size() == 5);
    CHECK (banana.document->strips[2].strip == 5);
    CHECK (banana.document->strips[4].strip == 2);
    CHECK (banana.document->numEffects() == 5); // comme l'annonce REKA

    const auto apo = loadRekaFile (sampleFile ("apo.reka"));
    REQUIRE (apo);
    REQUIRE (apo.document->strips[0].effects.size() == 2);
    CHECK (apo.document->strips[0].effects[1].label() == "Compresseur");
    CHECK (apo.document->notes.size() == 1);
}

TEST_CASE_FIXTURE (HostFixture, "un plugin est retrouvé par sa classe, son fichier ou son nom")
{
    install (C1202_TEST_PLUGIN);
    PluginHost host (data);
    scan (host);
    reka::Effect e;
    e.kind = "VST3";
    e.name = "Autre nom";
    CHECK (ChainImporter (host.catalog()).presenceOf (e) == EffectPresence::missing);
    e.uid = "ABCDEF019182FAEB4331323054737431";
    CHECK (ChainImporter (host.catalog()).presenceOf (e) == EffectPresence::ready);
    e.uid = "01EFCDAB8291EBFA4331323054737431"; // la même, dans l'ordre de Windows
    CHECK (ChainImporter (host.catalog()).presenceOf (e) == EffectPresence::ready);
    e.uid = "00000000000000000000000000000001";
    CHECK (ChainImporter (host.catalog()).presenceOf (e) == EffectPresence::missing);
    e.file = "Console_Test.vst3"; // REAPER remplace parfois les espaces
    CHECK (ChainImporter (host.catalog()).presenceOf (e) == EffectPresence::ready);
    e.file.clear();
    e.name = "console test";
    CHECK (ChainImporter (host.catalog()).presenceOf (e) == EffectPresence::ready);
    e.vendor = "Quelqu'un d'autre";
    CHECK (ChainImporter (host.catalog()).presenceOf (e) == EffectPresence::missing);
    e.kind = "CLAP";
    CHECK (ChainImporter (host.catalog()).presenceOf (e) == EffectPresence::unsupported);
    CHECK (ChainImporter (host.catalog()).rack ({ "x", kUnassigned, true, { e } }).slots.empty());
}

TEST_CASE_FIXTURE (HostFixture, "un fichier abîmé, étranger ou absent est refusé, jamais fatal")
{
    CHECK (loadRekaFile (root.getChildFile ("absent.reka")).error.find ("n'existe plus") != std::string::npos);
    juce::MemoryBlock whole;
    REQUIRE (sampleFile ("reka.reka").loadFileAsData (whole));
    const auto file = root.getChildFile ("x.reka");
    for (size_t size = 0; size < whole.getSize(); size += 97)
    {
        REQUIRE (file.replaceWithData (whole.getData(), size));
        loadRekaFile (file);
    }
    CHECK_FALSE (loadRekaFile (file));
    for (size_t i = 0; i < whole.getSize(); i += 5)
    {
        auto damaged = whole;
        damaged[i] = (char) ~damaged[i];
        REQUIRE (file.replaceWithData (damaged.getData(), damaged.getSize()));
        loadRekaFile (file);
    }
    juce::ZipFile::Builder other;
    other.addEntry (std::make_unique<juce::MemoryInputStream> ("x", 1, true), 0, "autre.txt", {});
    file.deleteFile();
    juce::FileOutputStream out (file);
    other.writeToStream (out, nullptr);
    out.flush();
    CHECK (loadRekaFile (file).error.find ("ne vient pas de REKA") != std::string::npos);
}

TEST_CASE_FIXTURE (HostFixture, "Ctrl+S : la scène devient un .reka, qui se rouvre avec les réglages de ses plugins")
{
    install (C1202_TEST_PLUGIN);
    PluginHost host (data);
    scan (host);
    SimulatedBackend backend;
    ConsoleController console (backend, host);
    constexpr RackId voice { RackId::Kind::channelPre, 0 };
    console.replaceRack (voice, ChainImporter (host.catalog()).rack (loadRekaFile (sampleFile ("reka.reka")).document->strips[0]));
    console.edit ([] (ConsoleState& s) { s.channels[0].faderDb = -12.0f; s.sceneName = "Été"; });
    const auto scene = console.captureScene();
    REQUIRE (scene.channels[0].preFaderInsert.slots.size() == 3);

    const auto file = data.getChildFile (juce::String::fromUTF8 ("Scène d'été.reka"));
    REQUIRE (file.replaceWithText ("ancien contenu")); // un fichier déjà là est remplacé
    CHECK (saveSceneFile (file, scene, "0.0.2").isEmpty());
    CHECK (data.getNumberOfChildFiles (juce::File::findFiles, "*temp*") == 0);

    const auto loaded = loadSceneFile (file);
    CAPTURE (loaded.error);
    REQUIRE (loaded);
    CHECK (*loaded.state == scene);
    ConsoleController other (backend, host);
    other.loadScene (*loaded.state);
    const auto slots = other.slots (voice);
    REQUIRE (slots.size() == 3);
    REQUIRE (slots[0].effect != nullptr);
    CHECK (gainOf (*slots[0].effect) == doctest::Approx (0.25f));

    // La bibliothèque la reconnaît, et s'en souvient d'une ouverture à l'autre.
    const auto catalogue = data.getChildFile ("chaines-essai.xml");
    {
        ChainCatalog chains (catalogue);
        chains.store ({ ChainCatalog::read (file) });
    }
    const ChainCatalog again (catalogue);
    REQUIRE (again.entries().size() == 1);
    CHECK (again.entries().begin()->second.document.isScene);
    CHECK (again.entries().begin()->second.document.numEffects() == 3);

    // Les scènes des premières versions s'ouvrent toujours ; une sauvegarde de REKA n'en est pas une.
    const auto old = data.getChildFile ("ancienne.json");
    REQUIRE (old.replaceWithText (juce::String::fromUTF8 (scene::toJson (scene).c_str())));
    REQUIRE (loadSceneFile (old));
    CHECK (*loadSceneFile (old).state == scene);
    CHECK_FALSE (loadSceneFile (sampleFile ("reka.reka")));
    CHECK_FALSE (loadSceneFile (data.getChildFile ("absente.reka")));
    CHECK (saveSceneFile (data.getChildFile ("absent").getChildFile ("x.reka"), scene, "0.0.2").isNotEmpty());
}

TEST_CASE ("réglages VST2 : l'enveloppe attendue par les hôtes")
{
    reka::Effect e;
    e.kind = "VST2";
    e.name = "Comp";
    e.uid = "1919247213";
    e.state = toBase64 ("RKC2abc");
    const auto folder = juce::File::createTempFile ("catalogue");
    const PluginCatalog empty (folder);
    auto bytes = fromBase64 (ChainImporter (empty).effect (e).slot.pluginState);
    REQUIRE (bytes);
    CHECK (bytes->size() == 160 + 3);
    CHECK (bytes->substr (0, 4) == "CcnK");
    CHECK (bytes->substr (8, 4) == "FBCh");
    CHECK (juce::ByteOrder::bigEndianInt (bytes->data() + 4) == bytes->size() - 8);
    CHECK (juce::ByteOrder::bigEndianInt (bytes->data() + 16) == 1919247213u);
    CHECK (juce::ByteOrder::bigEndianInt (bytes->data() + 156) == 3u);
    CHECK (bytes->substr (160) == "abc");

    const float values[] { 0.25f, 1.0f };
    std::string parameters ("RKP2\1\0\0\0\2\0\0\0", 12);
    parameters.append (reinterpret_cast<const char*> (values), sizeof (values));
    e.state = toBase64 (parameters);
    bytes = fromBase64 (ChainImporter (empty).effect (e).slot.pluginState);
    REQUIRE (bytes);
    CHECK (bytes->size() == 56 + 8);
    CHECK (bytes->substr (8, 4) == "FxCk");
    CHECK (juce::ByteOrder::bigEndianInt (bytes->data() + 24) == 2u);
    const auto raw = juce::ByteOrder::bigEndianInt (bytes->data() + 56);
    float first = 0.0f;
    std::memcpy (&first, &raw, 4);
    CHECK (first == 0.25f);
}

TEST_SUITE_END();
