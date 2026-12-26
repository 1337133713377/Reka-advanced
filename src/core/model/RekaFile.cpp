#include "RekaFile.h"

#include "ReaperProject.h"
#include "core/util/Base64.h"
#include "core/util/TextFold.h"
#include "core/util/Utf16.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <numeric>

namespace c1202::reka
{
namespace
{
using Json = nlohmann::json;

constexpr std::size_t kMaxManifest = 2 << 20, kMaxConfig = 2 << 20, kMaxLarge = 64 << 20, kMaxState = 16 << 20;
constexpr std::size_t kMaxScene = 512 << 20; // certains échantillonneurs rangent leurs sons dans leurs réglages
constexpr const char *kOurApp = "REKA Advanced", *kManifestFile = "manifest.json", *kSceneFile = "scene.json";

// Une valeur absente ou d'un autre type donne la valeur par défaut.
const Json& child (const Json& j, const char* key)
{
    static const Json nothing;
    const auto it = j.is_object() ? j.find (key) : j.end();
    return it != j.end() ? *it : nothing;
}

std::string text (const Json& j, const char* key, std::size_t limit = 200)
{
    const auto& value = child (j, key);
    if (value.is_string())
        return cleanText (value.get_ref<const std::string&>(), limit);
    return value.is_number_integer() ? value.dump() : std::string();
}

bool flag (const Json& j, const char* key)
{
    const auto& value = child (j, key);
    return ! value.is_boolean() || value.get<bool>();
}

std::string upper (std::string s)
{
    std::ranges::transform (s, s.begin(), [] (char c) { return c >= 'a' && c <= 'z' ? (char) (c - ('a' - 'A')) : c; });
    return s;
}

std::string withoutExtension (const std::string& file)
{
    const auto dot = file.rfind ('.');
    return dot == std::string::npos || dot == 0 ? file : file.substr (0, dot);
}

std::string readState (const Json& j)
{
    const auto& value = child (j, "state");
    if (! value.is_string())
        return {};
    const auto& state = value.get_ref<const std::string&>();
    return state.size() <= kMaxState / 3 * 4 + 4 && fromBase64 (state) ? state : std::string();
}

// `format` et `path` dans une sauvegarde, `kind` et `file` dans une chaîne.
std::optional<Effect> readEffect (const Json& j, const char* kindKey, const char* fileKey)
{
    if (! j.is_object())
        return std::nullopt;
    Effect e;
    e.kind    = upper (text (j, kindKey, 8));
    e.file    = fileNameOf (text (j, fileKey, 1024));
    e.name    = text (j, "name");
    e.vendor  = text (j, "vendor");
    e.uid     = text (j, "uid", 128);
    e.alias   = text (j, "alias", 40);
    e.enabled = flag (j, "enabled");
    e.state   = readState (j);
    if (e.name.empty())
        e.name = withoutExtension (e.file);
    static constexpr std::array known { "VST2", "VST3", "JS", "CLAP", "AU", "DX", "LV2" };
    if (std::ranges::find (known, e.kind) == known.end() || e.name.empty())
        return std::nullopt;
    return e;
}

// Rend le nombre d'effets illisibles.
int readEffects (const Json& list, const char* kindKey, const char* fileKey, std::vector<Effect>& out)
{
    int lost = 0;
    if (list.is_array())
        for (const auto& j : list)
        {
            auto effect = readEffect (j, kindKey, fileKey);
            if (! effect || out.size() == kMaxEffects)
                ++lost;
            else
                out.push_back (std::move (*effect));
        }
    return lost;
}

std::string plural (int count, const std::string& one, const std::string& many) { return std::to_string (count) + " " + (count > 1 ? many : one); }

struct Failure { std::string message; };

Json readJson (const ArchiveReader& archive, const char* name, std::size_t limit)
{
    const auto member = archive (name, limit);
    if (member.status == Member::Status::missing)
        throw Failure { "Ce fichier ne vient pas de REKA." };
    if (member.status == Member::Status::tooLarge)
        throw Failure { "Ce fichier est trop gros pour un fichier de REKA." };
    auto json = member.status == Member::Status::ok ? Json::parse (member.data, nullptr, false) : Json();
    if (! json.is_object())
        throw Failure { "Ce fichier de REKA est abîmé." };
    return json;
}

// Entrées de Voicemeeter montrées dans REKA, dans l'ordre, avec leurs noms.
struct Edition
{
    int physical, total;
    std::vector<int> strips;
};

Edition readEdition (const Json& config, const std::string& kind)
{
    Edition e { 5, 8, { 0, 1, 5, 6, 2, 7 } };
    if (kind == "banana")
        e = { 3, 5, { 0, 1, 3, 4, 2 } };
    const auto& section = child (config, "voicemeeter");
    const auto valid = [&e] (const Json& list)
    {
        std::vector<int> strips;
        if (list.is_array())
            for (const auto& s : list)
                if (s.is_number_integer() && s.get<std::int64_t>() >= 0 && s.get<std::int64_t>() < e.total && strips.size() < kMaxStrips)
                    strips.push_back (s.get<int>());
        return strips;
    };
    auto custom = valid (child (child (section, "strip_maps"), kind.c_str()));
    if (kind != "banana" && (custom.empty() || custom == e.strips)) // clé des premières versions de REKA
        if (auto legacy = valid (child (section, "strip_map")); ! legacy.empty())
            custom = std::move (legacy);
    if (! custom.empty())
        e.strips = std::move (custom);
    return e;
}

void readBackup (const ArchiveReader& archive, Document& doc, std::string kind)
{
    const auto config = readJson (archive, "config.json", kMaxConfig);
    if (kind != "potato" && kind != "banana")
        kind = text (child (config, "voicemeeter"), "kind") == "banana" ? "banana" : "potato";
    const auto edition = readEdition (config, kind);

    const auto& names = child (child (config, "ui"), "strip_names");
    for (std::size_t i = 0; i < edition.strips.size(); ++i)
    {
        Strip s;
        s.name = names.is_array() && i < names.size() && names[i].is_string() ? cleanText (names[i].get_ref<const std::string&>(), 60) : std::string();
        if (s.name.empty())
            s.name = "Entrée " + std::to_string (i + 1);
        const int strip = edition.strips[i];
        s.strip = strip < edition.physical ? strip : kNumHardwareStrips + strip - edition.physical; // Banana a moins d'entrées matérielles
        doc.strips.push_back (std::move (s));
    }

    // Les effets sont rangés selon le moteur. L'archive en porte parfois plusieurs : celui qui servait passe en premier.
    int lost = 0;
    const auto hasEffects = [&doc] { return doc.numEffects() > 0; };
    const auto large = [&archive, &doc] (const char* name) -> std::string
    {
        auto member = archive (name, kMaxLarge);
        if (member.status == Member::Status::tooLarge || member.status == Member::Status::damaged)
            doc.notes.push_back (std::string ("« ") + name + " » est illisible dans ce fichier.");
        return member.status == Member::Status::ok ? std::move (member.data) : std::string();
    };
    const auto fromEngine = [&]
    {
        const auto data = large ("chains.json");
        if (data.empty())
            return;
        const auto json = Json::parse (data, nullptr, false);
        const auto& version = child (json, "format");
        const auto& strips = child (json, "strips");
        if (! strips.is_array() || (version.is_number() && version.get<double>() > kFormatVersion))
            return (void) doc.notes.push_back ("Les chaînes d'effets de ce fichier sont illisibles.");
        for (std::size_t i = 0; i < std::min (strips.size(), doc.strips.size()); ++i)
        {
            doc.strips[i].enabled = flag (strips[i], "enabled");
            lost += readEffects (child (strips[i], "fx"), "format", "path", doc.strips[i].effects);
        }
    };
    const auto fromReaper = [&]
    {
        const auto data = large ("project.rpp");
        if (data.empty())
            return;
        auto tracks = readReaperProject (data);
        std::vector<bool> used (tracks.size());
        std::vector<int> chosen (doc.strips.size(), -1);
        for (std::size_t i = 0; i < doc.strips.size(); ++i) // la piste qui écoute les canaux de l'entrée
        {
            const int strip = edition.strips[i], channel = strip < edition.physical ? 2 * strip : 2 * edition.physical + 8 * (strip - edition.physical);
            const auto track = std::ranges::find (tracks, channel, &ReaperTrack::channel);
            if (track != tracks.end())
                used[(std::size_t) (chosen[i] = (int) (track - tracks.begin()))] = true;
        }
        for (std::size_t i = 0; i < doc.strips.size(); ++i) // sinon celle qui porte son nom
            for (std::size_t t = 0; t < tracks.size() && chosen[i] < 0; ++t)
                if (! used[t] && foldText (tracks[t].name) == foldText (doc.strips[i].name))
                    used[(std::size_t) (chosen[i] = (int) t)] = true;

        int unreadable = 0;
        for (std::size_t i = 0; i < doc.strips.size(); ++i)
        {
            if (chosen[i] < 0)
                continue;
            const auto& track = tracks[(std::size_t) chosen[i]];
            doc.strips[i].enabled = track.enabled;
            doc.strips[i].effects = track.effects;
            unreadable += track.unreadableStates;
        }
        // Une piste sans entrée correspondante garde ses effets : on les placera soi-même.
        for (std::size_t t = 0; t < tracks.size() && doc.strips.size() < kMaxStrips; ++t)
            if (! used[t] && ! tracks[t].effects.empty())
            {
                doc.strips.push_back ({ tracks[t].name, kUnassigned, tracks[t].enabled, std::move (tracks[t].effects), false });
                unreadable += tracks[t].unreadableStates;
            }
        for (auto& s : doc.strips)
            if (s.effects.size() > kMaxEffects)
            {
                lost += (int) (s.effects.size() - kMaxEffects);
                s.effects.resize (kMaxEffects);
            }
        if (unreadable > 0)
            doc.notes.push_back (plural (unreadable, "effet reprendra ses réglages d'origine", "effets reprendront leurs réglages d'origine") + " : ceux du projet REAPER sont illisibles.");
    };
    const auto fromApo = [&]
    {
        const auto& strips = child (child (config, "apo"), "strips");
        for (std::size_t i = 0; strips.is_array() && i < std::min (strips.size(), doc.strips.size()); ++i)
        {
            const auto& plugins = child (strips[i], "plugins");
            doc.strips[i].enabled = flag (strips[i], "enabled");
            for (std::size_t p = 0; plugins.is_array() && p < std::min (plugins.size(), kMaxEffects); ++p)
            {
                Effect e;
                e.kind    = "VST2"; // les seuls qu'Equalizer APO charge
                e.file    = fileNameOf (text (plugins[p], "path", 1024));
                e.name    = withoutExtension (e.file);
                e.alias   = text (plugins[p], "alias", 40);
                e.enabled = flag (plugins[p], "enabled");
                if (! e.name.empty())
                    doc.strips[i].effects.push_back (std::move (e));
            }
        }
        if (hasEffects())
            doc.notes.push_back ("Equalizer APO ne donne pas les réglages de ses effets : ils reprendront ceux d'origine.");
    };

    if (doc.host == "reaper")
        fromReaper();
    else if (doc.host == "apo")
        fromApo();
    if (! hasEffects())
        fromEngine();
    if (! hasEffects() && doc.host != "reaper")
        fromReaper();
    if (! hasEffects() && doc.host == "flstudio")
        doc.notes.push_back ("Les effets de cette sauvegarde sont dans un projet FL Studio, que REKA ne joint pas au fichier.");
    if (lost > 0)
        doc.notes.push_back (plural (lost, "effet n'a pas pu être lu.", "effets n'ont pas pu être lus."));
}

void readChain (const ArchiveReader& archive, Document& doc)
{
    const auto json = readJson (archive, "chain.json", kMaxLarge);
    Strip strip;
    strip.name = doc.name;
    const int lost = readEffects (child (json, "fx"), "kind", "file", strip.effects);
    if (strip.effects.empty())
        throw Failure { "Cette chaîne ne contient aucun effet utilisable." };
    const auto unreadable = std::ranges::count_if (strip.effects, [] (const Effect& e) { return e.isPlugin() && e.state.empty(); });
    if (unreadable > 0)
        doc.notes.push_back (plural ((int) unreadable, "effet est enregistré sans réglages : il reprendra ceux d'origine.", "effets sont enregistrés sans réglages : ils reprendront ceux d'origine."));
    if (lost > 0)
        doc.notes.push_back (plural (lost, "effet n'a pas pu être lu.", "effets n'ont pas pu être lus."));
    doc.strips.push_back (std::move (strip));
}
Json readManifest (const ArchiveReader& archive)
{
    auto manifest = readJson (archive, kManifestFile, kMaxManifest);
    const auto app = text (manifest, "app");
    if (app != "REKA" && app != kOurApp)
        throw Failure { "Ce fichier ne vient pas de REKA." };
    if (const auto& format = child (manifest, "format"); format.is_number() && format.get<double>() > kFormatVersion)
        throw Failure { "Ce fichier vient d'une version plus récente de " + app + " : mettez REKA Advanced à jour pour l'ouvrir." };
    return manifest;
}

ConsoleState sceneIn (const ArchiveReader& archive)
{
    const auto member = archive (kSceneFile, kMaxScene);
    if (member.status != Member::Status::ok)
        throw Failure { member.status == Member::Status::tooLarge ? "Cette scène est trop grosse." : "Cette scène est abîmée." };
    auto loaded = scene::fromJson (member.data);
    if (! loaded)
        throw Failure { loaded.error };
    return std::move (*loaded.state);
}

// Pour la bibliothèque : les VST de chaque voie qui en a.
std::vector<Strip> pluginsOf (const ConsoleState& s)
{
    std::vector<Strip> strips;
    const auto add = [&strips] (const std::string& name, int strip, std::initializer_list<const RackState*> racks)
    {
        Strip result { name, strip, true, {}, false };
        for (const auto* rack : racks)
            for (const auto& slot : rack->slots)
                if (slot.kind == SlotState::Kind::plugin)
                {
                    Effect e;
                    e.kind    = slot.plugin.format == "VST3" ? "VST3" : "VST2";
                    e.name    = cleanText (slot.plugin.name);
                    e.vendor  = cleanText (slot.plugin.manufacturer);
                    e.file    = fileNameOf (slot.plugin.windowsPath.empty() ? slot.plugin.linuxPath : slot.plugin.windowsPath);
                    e.enabled = ! slot.bypass && ! rack->bypass;
                    result.effects.push_back (std::move (e));
                }
        if (! result.effects.empty())
            strips.push_back (std::move (result));
    };
    for (std::size_t i = 0; i < s.channels.size(); ++i)
        add (s.channels[i].name.empty() ? std::string ("Voie ") + spec::kChannelNames[i] : cleanText (s.channels[i].name, 60), s.channels[i].strip, { &s.channels[i].preFaderInsert, &s.channels[i].postFaderInsert });
    add ("USB / 2-TRACK", s.usbReturn.strip, { &s.usbReturn.insert });
    for (std::size_t i = 0; i < s.fx.size(); ++i)
        add ("FX " + std::to_string (i + 1), kUnassigned, { &s.fx[i].rack });
    add ("L MIX R", kUnassigned, { &s.master.insert });
    return strips;
}
} // namespace

int Document::numEffects() const
{
    return std::accumulate (strips.begin(), strips.end(), 0, [] (int sum, const Strip& s) { return sum + (int) s.effects.size(); });
}

LoadResult read (const ArchiveReader& archive, const std::string& fileName)
{
    try
    {
        const auto manifest = readManifest (archive);
        Document doc;
        doc.isScene  = text (manifest, "app") == kOurApp;
        doc.isBackup = doc.isScene || text (manifest, "type") != "chain";
        doc.name     = doc.isBackup ? cleanText (fileName, 60) : text (manifest, "name", 60);
        doc.version  = text (manifest, "version", 20);
        doc.created  = text (manifest, "created", 40);
        doc.host     = text (manifest, "host", 20);
        if (doc.name.empty())
            doc.name = fileName.empty() ? "Chaîne d'effets" : cleanText (fileName, 60);
        if (doc.isScene)
            doc.strips = pluginsOf (sceneIn (archive));
        else if (doc.isBackup)
            readBackup (archive, doc, text (manifest, "kind", 20));
        else
            readChain (archive, doc);
        return { std::move (doc), {} };
    }
    catch (const Failure& failure)
    {
        return { {}, failure.message };
    }
    catch (const std::exception&) // mémoire épuisée par un fichier piégé
    {
        return { {}, "Ce fichier de REKA est abîmé." };
    }
}

LoadResult readProject (std::string_view text, const std::string& fileName)
{
    try
    {
        if (! isReaperProject (text))
            throw Failure { "Ce fichier n'est pas un projet REAPER, ou il est abîmé." };
        Document doc;
        doc.isBackup = doc.isProject = true;
        doc.name     = cleanText (fileName, 60);
        doc.host     = "reaper";
        int leftOut = 0, instruments = 0, unreadable = 0, lost = 0;
        for (auto& track : readReaperProject (text))
        {
            Strip strip { std::move (track.name), kUnassigned, track.enabled, {}, track.isMaster };
            for (auto& effect : track.effects)
                if (effect.instrument)
                    ++instruments;
                else if (! effect.isPlugin())
                    ++leftOut;
                else
                    strip.effects.push_back (std::move (effect));
            if (strip.effects.empty())
                continue;
            const auto room = doc.strips.size() < kMaxTracks ? kMaxEffects : 0;
            if (strip.effects.size() > room)
            {
                lost += (int) (strip.effects.size() - room);
                strip.effects.resize (room);
                if (room == 0)
                    continue;
            }
            unreadable += (int) std::ranges::count_if (strip.effects, [] (const Effect& e) { return e.state.empty(); });
            doc.strips.push_back (std::move (strip));
        }
        if (leftOut > 0)
            doc.notes.push_back (plural (leftOut, "effet laissé de côté, qui n'est pas un VST", "effets laissés de côté, qui ne sont pas des VST"));
        if (lost > 0)
            doc.notes.push_back (plural (lost, "VST en trop, laissé de côté", "VST en trop, laissés de côté") + " : " + std::to_string (kMaxEffects) + " par piste et " + std::to_string (kMaxTracks) + " pistes au plus");
        if (instruments > 0)
            doc.notes.push_back (plural (instruments, "instrument laissé de côté", "instruments laissés de côté"));
        if (unreadable > 0)
            doc.notes.push_back (plural (unreadable, "VST sans réglages lisibles : il reprendra ceux d'origine", "VST sans réglages lisibles : ils reprendront ceux d'origine"));
        return { std::move (doc), {} };
    }
    catch (const Failure& failure)
    {
        return { {}, failure.message };
    }
    catch (const std::exception&) // mémoire épuisée par un fichier piégé
    {
        return { {}, "Ce projet REAPER est abîmé." };
    }
}

scene::LoadResult readScene (const ArchiveReader& archive)
{
    try
    {
        if (text (readManifest (archive), "app") != kOurApp)
            throw Failure { "Ce fichier est une sauvegarde de REKA, pas une scène." };
        return { sceneIn (archive), {} };
    }
    catch (const Failure& failure)
    {
        return { {}, failure.message };
    }
    catch (const std::exception&) // mémoire épuisée par un fichier piégé
    {
        return { {}, "Cette scène est abîmée." };
    }
}

std::vector<NamedData> writeScene (const ConsoleState& state, const std::string& version, const std::string& created)
{
    const Json manifest { { "app", kOurApp }, { "type", "scene" }, { "format", kFormatVersion }, { "version", version }, { "created", created } };
    return { { kManifestFile, manifest.dump (2, ' ', false, Json::error_handler_t::replace) }, { kSceneFile, scene::toJson (state) } };
}

std::string cleanText (std::string_view input, std::size_t limit)
{
    std::u16string out;
    for (const char16_t c : utf8ToUtf16 (input.substr (0, limit * 8)))
    {
        const bool control = c < 0x20 || (c >= 0x7f && c < 0xa0) || (c >= 0x200b && c <= 0x200f) || (c >= 0x2028 && c <= 0x202e) || (c >= 0x2060 && c <= 0x206f) || c == 0xfeff;
        if (! control && (c != u' ' || ! out.empty()))
            out += c;
        else if (c == u'\t' && ! out.empty())
            out += u' ';
    }
    if (out.size() > limit)
        out.resize (limit);
    while (! out.empty() && (out.back() == u' ' || (out.back() >= 0xd800 && out.back() < 0xdc00))) // caractère coupé en deux
        out.pop_back();
    return utf16ToUtf8 (out);
}

std::string fileNameOf (std::string_view path)
{
    while (! path.empty() && (path.back() == '/' || path.back() == '\\'))
        path.remove_suffix (1);
    if (const auto slash = path.find_last_of ("/\\:"); slash != std::string_view::npos)
        path.remove_prefix (slash + 1);
    const auto name = cleanText (path);
    return name == "." || name == ".." ? std::string() : name;
}
} // namespace c1202::reka
