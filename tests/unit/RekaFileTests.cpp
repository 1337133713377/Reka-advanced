#include "core/model/ReaperProject.h"
#include "core/model/RekaFile.h"
#include "core/util/Base64.h"
#include "core/util/TextFold.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <map>

using namespace c1202;
using namespace c1202::reka;

namespace
{
using namespace std::string_literals;
using Files = std::map<std::string, std::string>;

LoadResult load (const Files& files, const std::string& name = "Live")
{
    return reka::read ([&files] (const char* wanted, std::size_t limit) -> Member
    {
        const auto file = files.find (wanted);
        if (file == files.end())
            return {};
        return file->second.size() > limit ? Member { Member::Status::tooLarge, {} } : Member { Member::Status::ok, file->second };
    }, name);
}

const std::string kChainManifest  = R"({"app":"REKA","type":"chain","format":1,"version":"1.1.1","created":"2026-12-22T18:04:11+01:00","name":"Voix radio","host":"reka"})";
const std::string kBackupManifest = R"({"app":"REKA","format":1,"version":"1.1.1","kind":"potato","host":"reka"})";

std::string bytes (std::initializer_list<unsigned> values)
{
    std::string out;
    for (const auto v : values)
        for (int i = 0; i < 4; ++i)
            out += (char) (v >> (8 * i));
    return out;
}

// Réglages tels que REAPER les écrit : en-tête, données, nom du préréglage.
std::string reaperState (const std::string& data)
{
    return toBase64 (bytes ({ 1, 0xFEED5EEE, 2, 1, 0, 2, 0, 2, 1, 0, 2, 0, (unsigned) data.size(), 1, 0x100000 })) + "\n" + toBase64 (data + "\0Preset\0"s);
}
} // namespace

TEST_SUITE_BEGIN ("reka");

TEST_CASE ("le base64 va et vient")
{
    for (const auto& text : { ""s, "a"s, "ab"s, "abc"s, "\0\xff\x7f\x80"s })
        CHECK (fromBase64 (toBase64 (text)) == text);
    CHECK (toBase64 ("Man!") == "TWFuIQ==");
    for (const auto* bad : { "abc", "ab=c", "a===", "====", "ab!c", "TWFuIQ==TWFu" })
        CHECK_FALSE (fromBase64 (bad));
}

TEST_CASE ("les textes se comparent sans accents ni majuscules")
{
    CHECK (foldText ("Réverb ÉTÉ Œuvre ß") == "reverb ete oeuvre ss");
    CHECK (foldText ("Łódź") == "lodz");
    CHECK (foldText ("e\xcc\x81") == "e");
    CHECK (foldText ("日本 × 2") == "日本 × 2");
}

TEST_CASE ("une chaîne partagée est lue avec son ordre, son bypass et ses réglages")
{
    const auto result = load ({ { "manifest.json", kChainManifest }, { "chain.json", R"({"fx":[
        {"kind":"VST3","name":"Pro-Q 4","vendor":"FabFilter","file":"C:\\VST3\\Pro-Q 4.vst3","uid":"ABCD","enabled":true,"state":"UksyMQ==","alias":"Voix\u202eclaire","color":"#3fc46b"},
        {"kind":"vst2","name":"","file":"/opt/vst/Comp.dll","uid":1234,"enabled":false,"state":"pas du base64"},
        {"kind":"JS","name":"3BandEQ"},
        {"kind":"???","name":"Inconnu"}, 12, {"kind":"VST3"}]})" } });
    REQUIRE (result);
    const auto& doc = *result.document;
    CHECK_FALSE (doc.isBackup);
    CHECK (doc.name == "Voix radio");
    CHECK (doc.host == "reka");
    REQUIRE (doc.strips.size() == 1);
    CHECK (doc.strips[0].strip == kUnassigned);
    const auto& fx = doc.strips[0].effects;
    REQUIRE (fx.size() == 3);
    CHECK (fx[0].file == "Pro-Q 4.vst3");
    CHECK (fx[0].state == "UksyMQ==");
    CHECK (fx[0].label() == "Voixclaire"); // le caractère qui inverse le sens du texte est retiré
    CHECK (fx[1].name == "Comp");
    CHECK (fx[1].kind == "VST2");
    CHECK (fx[1].uid == "1234");
    CHECK_FALSE (fx[1].enabled);
    CHECK (fx[1].state.empty());
    CHECK_FALSE (fx[2].isPlugin());
    REQUIRE (doc.notes.size() == 2);
    CHECK (doc.notes[0].find ("1 effet est enregistré sans réglages") == 0);
    CHECK (doc.notes[1].find ("3 effets n'ont pas pu être lus") == 0);
}

TEST_CASE ("une sauvegarde rend à chaque entrée ses effets")
{
    Files files { { "manifest.json", kBackupManifest },
                  { "config.json", R"({"ui":{"strip_names":["Voix","",3]},"voicemeeter":{"kind":"potato"}})" },
                  { "chains.json", R"({"format":1,"strips":[{"enabled":false,"fx":[{"format":"VST3","path":"C:\\A.vst3","name":"A"}]},{},{"fx":[{"format":"VST2","path":"B.dll"}]}]})" } };
    auto doc = load (files).document;
    REQUIRE (doc);
    CHECK (doc->isBackup);
    CHECK (doc->name == "Live");
    CHECK (doc->numEffects() == 2);
    REQUIRE (doc->strips.size() == 6);
    CHECK (doc->strips[0].name == "Voix");
    CHECK (doc->strips[1].name == "Entrée 2");
    CHECK_FALSE (doc->strips[0].enabled);
    CHECK (doc->strips[2].strip == 5); // VAIO
    CHECK (doc->strips[2].effects.at (0).name == "B");

    // Banana : trois entrées matérielles puis deux virtuelles, qui sont ici les strips 6 et 7.
    files["manifest.json"] = R"({"app":"REKA","format":1,"kind":"banana","host":"reka"})";
    doc = load (files).document;
    REQUIRE (doc);
    std::vector<int> strips;
    for (const auto& s : doc->strips)
        strips.push_back (s.strip);
    CHECK (strips == std::vector<int> { 0, 1, 5, 6, 2 });

    files["config.json"] = R"({"voicemeeter":{"strip_maps":{"banana":[4,0,99,-1,"x"]}}})";
    doc = load (files).document;
    REQUIRE (doc);
    REQUIRE (doc->strips.size() == 2);
    CHECK (doc->strips[0].strip == 6);

    files["chains.json"] = "[";
    doc = load (files).document;
    REQUIRE (doc);
    CHECK (doc->numEffects() == 0);
    CHECK (doc->notes.size() == 1);

    files.erase ("chains.json");
    files["manifest.json"] = R"({"app":"REKA","format":1,"host":"flstudio"})";
    CHECK (load (files).document->notes.at (0).find ("FL Studio") != std::string::npos);

    files["manifest.json"] = R"({"app":"REKA","format":1,"host":"apo"})";
    files["config.json"] = R"({"apo":{"strips":[{"plugins":[{"path":"C:\\VST\\Comp.dll","enabled":false,"alias":"Mon comp"},{"path":null}]}]}})";
    doc = load (files).document;
    REQUIRE (doc->strips[0].effects.size() == 1);
    CHECK (doc->strips[0].effects[0].label() == "Mon comp");
    CHECK_FALSE (doc->strips[0].effects[0].enabled);
}

TEST_CASE ("les effets d'un projet REAPER joint à la sauvegarde")
{
    const auto vst3 = bytes ({ 5, 1 }) + "COMP!" + bytes ({ 3, 1 }) + "UI!";
    const auto project = R"rpp(<REAPER_PROJECT 0.1 "7.27/win64" 1700000000
  <TEMPOENVEX
    ACT 1 -1
  >
  <TRACK {AAAA}
    NAME "Micro Live"
    REC 1 1024 1 0 0 0 0 0
    <FXCHAIN_REC
      BYPASS 0 0 0
      <VST "VST: ReaGate (Cockos)" reagate.dll 0 "" 1919248244<565354> ""
)rpp" + reaperState ("GATE") + R"rpp(
      >
    >
    <FXCHAIN
      BYPASS 1 0 0
      <VST "VST3: Pro-Q 3 (FabFilter)" "FabFilter Pro-Q 3.vst3" 0 "" 197{72C4DB717A4D459AB97E51745D84B39D} ""
)rpp" + reaperState (vst3) + R"rpp(
      >
      FXID {abc}
      BYPASS 0 0 0
      <JS "loser/3BandEQ" ""
        0 200
      >
      BYPASS 0 1 0
      <CONTAINER Container "" ""
        BYPASS 0 0 0
        <VST "VSTi: Serum (Xfer Records)" Serum.dll 0 "" 12
        >
      >
      BYPASS 0 0 0
      <JS "reka_spectrum" ""
      >
    >
  >
  <TRACK
    NAME musique
    FX 0
    REC 0 -1 1
    <FXCHAIN
      <VST "VST: Brisé (Moi)" brise.dll 0 "Mon effet" 42 ""
        pas du base64 !
      >
    >
  >
  <TRACK
    NAME Ailleurs
    <FXCHAIN
      <VST "Sans type" x.vst3 0 "" 0
      >
    >
  >
  <EXTSTATE
    <AUTRE
      {ABC} rien
    >
    <REKA_FX
      {ABC} 3fc46b_566f6978c3a9
    >
  >
>
)rpp";
    const auto tracks = readReaperProject (project);
    REQUIRE (tracks.size() == 3);
    const auto& mic = tracks[0];
    CHECK (mic.name == "Micro Live");
    CHECK (mic.channel == 0);
    REQUIRE (mic.effects.size() == 4);
    CHECK (mic.effects[0].name == "ReaGate");
    CHECK (mic.effects[0].vendor == "Cockos");
    CHECK (mic.effects[0].uid == "1919248244");
    CHECK (fromBase64 (mic.effects[0].state) == "RKC2GATE");
    CHECK (mic.effects[1].uid == "72C4DB717A4D459AB97E51745D84B39D");
    CHECK (mic.effects[1].label() == "Voixé");
    CHECK_FALSE (mic.effects[1].enabled);
    CHECK (fromBase64 (mic.effects[1].state) == "RK31" + bytes ({ 5 }) + "COMP!" + bytes ({ 3 }) + "UI!");
    CHECK (mic.effects[2].kind == "JS");
    CHECK (mic.effects[2].name == "3BandEQ");
    CHECK (mic.effects[3].instrument);
    CHECK_FALSE (mic.effects[3].enabled); // son conteneur est hors ligne
    CHECK (tracks[1].channel == -1);
    CHECK_FALSE (tracks[1].enabled);
    CHECK (tracks[1].unreadableStates == 1);
    CHECK (tracks[1].effects[0].name == "Mon effet");
    CHECK (tracks[2].effects[0].kind == "VST3");
    CHECK (tracks[2].effects[0].uid.empty());

    const auto doc = load ({ { "manifest.json", R"({"app":"REKA","format":1,"host":"reaper"})" }, { "config.json", R"({"ui":{"strip_names":["Voix","Musique"]}})" }, { "project.rpp", project } }).document;
    REQUIRE (doc);
    REQUIRE (doc->strips.size() == 7);
    CHECK (doc->strips[0].effects.size() == 4);          // par le canal
    CHECK (doc->strips[1].effects.at (0).name == "Mon effet"); // par le nom, sans tenir compte des majuscules
    CHECK_FALSE (doc->strips[1].enabled);
    CHECK (doc->strips[6].name == "Ailleurs");           // à placer soi-même
    CHECK (doc->strips[6].strip == kUnassigned);
    CHECK (doc->notes.size() == 1);

    // Coupé n'importe où : jamais de plantage.
    for (std::size_t size = 0; size < project.size(); size += 3)
        readReaperProject (std::string_view (project).substr (0, size));
}

TEST_CASE ("un projet REAPER seul : les VST de chaque piste, et rien d'autre")
{
    const auto fx = [] (const std::string& kind, const std::string& more = {}) { return "<" + kind + "\n" + more + ">\n"; };
    const auto vst = [&fx] (const std::string& name) { return fx ("VST \"VST: " + name + " (Moi)\" " + name + ".dll 0 \"\" 42", reaperState ("A") + "\n"); };
    const auto track = [] (const std::string& name, const std::string& chain) { return "<TRACK\nNAME \"" + name + "\"\n<FXCHAIN\n" + chain + ">\n<ITEM\n<TAKEFX\nBYPASS 0 0 0\n>\n>\n>\n"; };
    const auto open = [] (const std::string& content) { return readProject ("<REAPER_PROJECT 0.1 \"7.27/win64\"\r\n" + content + ">\n", "Mixage"); };

    const auto doc = open ("MASTER_FX 0\n<MASTERFXLIST\nBYPASS 0 0 0\n" + vst ("Limiteur") + ">\n"
                           + track ("Voix", vst ("Comp") + fx ("JS 3BandEQ") + vst ("Delay")) + track ("Clavier", fx ("VST \"VSTi: Piano (Moi)\" piano.dll 0 \"\" 7"))
                           + track ("Vide", "") + track ("Basse", fx ("CLAP \"CLAP: X\" x") + vst ("Ampli") + fx ("VST \"VST3: Sans (Moi)\" sans.vst3 0 \"\" 0"))).document;
    REQUIRE (doc);
    CHECK (doc->isProject);
    CHECK (doc->isBackup);
    CHECK_FALSE (doc->isScene);
    CHECK (doc->name == "Mixage");
    REQUIRE (doc->strips.size() == 3);
    CHECK (doc->strips[0].name == "Voix");
    CHECK (doc->strips[0].strip == kUnassigned);
    REQUIRE (doc->strips[0].effects.size() == 2);
    CHECK (doc->strips[0].effects[1].name == "Delay");
    CHECK (doc->strips[1].name == "Basse");
    CHECK (doc->strips[1].effects.size() == 2);
    CHECK (doc->strips[1].effects[1].kind == "VST3");
    CHECK (doc->strips[2].name == "Master");
    CHECK (doc->strips[2].isMaster);
    CHECK_FALSE (doc->strips[2].enabled);
    REQUIRE (doc->notes.size() == 3); // autres formats, instrument, VST sans réglages
    CHECK (doc->notes[0].starts_with ("2 effets laissés de côté"));
    CHECK (doc->notes[1].starts_with ("1 instrument"));
    CHECK (doc->notes[2].starts_with ("1 VST sans"));

    std::string many, tracks;
    for (int i = 0; i < 40; ++i)
        many += vst ("E" + std::to_string (i));
    for (int i = 0; i < 300; ++i)
        tracks += track ("P" + std::to_string (i), vst ("A"));
    const auto huge = open (track ("Pleine", many) + tracks).document;
    REQUIRE (huge);
    CHECK (huge->strips.size() == kMaxTracks);
    CHECK (huge->strips[0].effects.size() == kMaxEffects);
    REQUIRE (huge->notes.size() == 1);
    CHECK (huge->notes[0].starts_with ("53 VST en trop")); // 8 sur la première piste, et 45 pistes

    CHECK (open ("").document->strips.empty());
    for (const auto* bad : { "", "PK", "<AUTRE\n>" })
        CHECK (readProject (bad, "x").error.find ("projet REAPER") != std::string::npos);
}

TEST_CASE ("un fichier étranger, abîmé ou trop récent est refusé avec une explication")
{
    const auto error = [] (const Files& files) { const auto r = load (files); CHECK_FALSE (r); return r.error; };
    CHECK (error ({}).find ("ne vient pas de REKA") != std::string::npos);
    CHECK (error ({ { "manifest.json", R"({"app":"Autre"})" } }).find ("ne vient pas de REKA") != std::string::npos);
    CHECK (error ({ { "manifest.json", "{" } }).find ("abîmé") != std::string::npos);
    CHECK (error ({ { "manifest.json", "[]" } }).find ("abîmé") != std::string::npos);
    CHECK (error ({ { "manifest.json", std::string (3 << 20, ' ') } }).find ("trop gros") != std::string::npos);
    CHECK (error ({ { "manifest.json", R"({"app":"REKA","type":"chain","format":2})" } }).find ("plus récente") != std::string::npos);
    CHECK (error ({ { "manifest.json", kChainManifest }, { "chain.json", R"({"fx":[]})" } }).find ("aucun effet") != std::string::npos);
    CHECK (error ({ { "manifest.json", kChainManifest }, { "chain.json", R"({"fx":"x"})" } }).find ("aucun effet") != std::string::npos);
    CHECK (error ({ { "manifest.json", kChainManifest } }).find ("ne vient pas") != std::string::npos);
    CHECK (load ({ { "manifest.json", kBackupManifest }, { "config.json", "{}" } }));
}

TEST_CASE ("une scène de REKA Advanced fait l'aller-retour dans un .reka")
{
    auto s = ConsoleState::makeDefault();
    s.sceneName = "Répétition";
    s.channels[1].name    = "Voix";
    s.channels[1].faderDb = -7.5f;
    s.fx[2].sendDb        = -3.0f;
    SlotState vst;
    vst.kind        = SlotState::Kind::plugin;
    vst.plugin      = { "VST3", "Réverbe", "Acme", "1.2", "abc123", "C:\\VST3\\R.vst3", {} };
    vst.pluginState = "QUJD";
    s.channels[1].preFaderInsert.slots  = { SlotState {}, vst };
    vst.bypass = true;
    s.channels[1].postFaderInsert.slots = { vst };
    s.master.insert.slots = { vst };

    Files files;
    for (auto& m : writeScene (s, "0.0.2", "2026-12-26T18:00:00+01:00"))
        files[m.name] = std::move (m.data);
    const auto back = readScene ([&files] (const char* name, std::size_t) -> Member { return files.contains (name) ? Member { Member::Status::ok, files[name] } : Member {}; });
    CAPTURE (back.error);
    REQUIRE (back);
    CHECK (*back.state == s);

    // La bibliothèque en montre les VST, sans les effets internes.
    const auto listed = load (files, "Live");
    REQUIRE (listed);
    const auto& doc = *listed.document;
    CHECK (doc.isScene);
    CHECK (doc.isBackup);
    CHECK (doc.name == "Live");
    CHECK (doc.version == "0.0.2");
    REQUIRE (doc.strips.size() == 2);
    CHECK (doc.strips[0].name == "Voix");
    REQUIRE (doc.strips[0].effects.size() == 2);
    CHECK (doc.strips[0].effects[0].name == "Réverbe");
    CHECK (doc.strips[0].effects[0].file == "R.vst3");
    CHECK (doc.strips[0].effects[0].enabled);
    CHECK_FALSE (doc.strips[0].effects[1].enabled);
    CHECK (doc.strips[1].name == "L MIX R");

    SUBCASE ("abîmée ou trop récente, elle est refusée")
    {
        const auto error = [] (Files broken) { return load (broken).error; };
        auto broken = files;
        broken.erase ("scene.json");
        CHECK (error (broken) == "Cette scène est abîmée.");
        broken["scene.json"] = "{";
        CHECK_FALSE (error (broken).empty());
        broken = files;
        broken["manifest.json"] = R"({"app":"REKA Advanced","type":"scene","format":2})";
        CHECK (error (broken) == "Ce fichier vient d'une version plus récente de REKA Advanced : mettez REKA Advanced à jour pour l'ouvrir.");
    }
    SUBCASE ("une sauvegarde de REKA n'est pas une scène")
    {
        files["manifest.json"] = kBackupManifest;
        const auto refused = readScene ([&files] (const char* name, std::size_t) -> Member { return files.contains (name) ? Member { Member::Status::ok, files[name] } : Member {}; });
        CHECK_FALSE (refused);
        CHECK (refused.error == "Ce fichier est une sauvegarde de REKA, pas une scène.");
    }
}

TEST_CASE ("un nom venu d'un fichier est nettoyé")
{
    CHECK (cleanText ("  a\tb\nc\x01  ") == "a bc");
    CHECK (cleanText ("été 🎛", 5) == "été");
    CHECK (cleanText ("\xff") == "\xef\xbf\xbd");
    CHECK (fileNameOf ("C:\\a\\b.dll") == "b.dll");
    CHECK (fileNameOf ("/a/b.vst3/") == "b.vst3");
    CHECK (fileNameOf ("..").empty());
    CHECK (fileNameOf ("a/..").empty());
    CHECK (fileNameOf ("").empty());
}
