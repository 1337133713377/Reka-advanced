#include "ReaperProject.h"

#include "core/util/Base64.h"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <map>
#include <optional>
#include <utility>

namespace c1202::reka
{
namespace
{
constexpr std::size_t kMaxState = 16 << 20;
constexpr int kDeepestContainer = 16;
constexpr std::string_view kBlank = " \t\r\n\f\v";

std::string_view trim (std::string_view text)
{
    const auto start = text.find_first_not_of (kBlank);
    return start == std::string_view::npos ? std::string_view() : text.substr (start, text.find_last_not_of (kBlank) - start + 1);
}

// Lignes utiles du projet, une par une.
class Lines
{
public:
    explicit Lines (std::string_view t) : text (t) {}

    std::optional<std::string_view> next()
    {
        while (! text.empty())
        {
            const auto end = text.find ('\n');
            const auto line = trim (text.substr (0, end));
            text.remove_prefix (end == std::string_view::npos ? text.size() : end + 1);
            if (! line.empty())
                return line;
        }
        return std::nullopt;
    }
    void skipBlock() // celui dont la première ligne vient d'être lue
    {
        for (int depth = 1; depth > 0;)
        {
            const auto line = next();
            if (! line)
                return;
            depth += line->front() == '<' ? 1 : *line == ">" ? -1 : 0;
        }
    }

private:
    std::string_view text;
};

// Mots séparés par des espaces ; un mot qui commence par " ' ou ` va jusqu'au même caractère.
std::vector<std::string_view> words (std::string_view line)
{
    std::vector<std::string_view> out;
    for (std::size_t i = 0; (i = line.find_first_not_of (kBlank, i)) != std::string_view::npos;)
    {
        const bool quoted = line[i] == '"' || line[i] == '\'' || line[i] == '`';
        const auto start = quoted ? i + 1 : i;
        const auto end = std::min (quoted ? line.find (line[i], start) : line.find_first_of (kBlank, start), line.size());
        out.push_back (line.substr (start, end - start));
        i = quoted ? end + 1 : end;
        if (i >= line.size())
            break;
    }
    return out;
}

std::string_view word (const std::vector<std::string_view>& list, std::size_t i) { return i < list.size() ? list[i] : std::string_view(); }

int number (std::string_view text, int fallback)
{
    std::from_chars (text.data(), text.data() + text.size(), fallback);
    return fallback;
}

std::uint32_t u32 (std::string_view data, std::size_t at) // l'appelant a vérifié la place
{
    std::uint32_t value = 0;
    std::memcpy (&value, data.data() + at, 4);
    return value;
}

std::string sized (std::string_view data)
{
    const auto size = (std::uint32_t) data.size();
    std::string out (4, 0);
    std::memcpy (out.data(), &size, 4);
    return out.append (data);
}

// REAPER encode souvent chaque ligne à part, avec son remplissage ; sinon un seul flux, coupé en lignes.
std::optional<std::string> decodeLines (const std::vector<std::string_view>& lines)
{
    std::string joined;
    bool separate = true;
    for (const auto line : lines)
    {
        const auto part = fromBase64 (line);
        separate = part.has_value();
        if (! separate)
            break;
        joined += *part;
    }
    if (separate)
        return joined;
    joined.clear();
    for (const auto line : lines)
        joined += line;
    return fromBase64 (joined);
}

// En-tête de REAPER : identifiant, marque, entrées et sorties (8 octets chacune), taille, deux entiers ; puis les réglages.
std::optional<std::string_view> pluginData (std::string_view blob)
{
    if (blob.size() < 12 || (u32 (blob, 4) != 0xFEED5EEE && u32 (blob, 4) != 0xFEED5EEF))
        return std::nullopt;
    std::size_t at = 8;
    for (int side = 0; side < 2; ++side)
    {
        if (at + 4 > blob.size())
            return std::nullopt;
        const auto pins = u32 (blob, at);
        if (pins > 256)
            return std::nullopt;
        at += 4 + 8 * std::size_t { pins };
    }
    if (at + 12 > blob.size())
        return std::nullopt;
    const std::size_t size = u32 (blob, at);
    at += 12;
    if (size > kMaxState || size > blob.size() - at)
        return std::nullopt;
    return blob.substr (at, size);
}

// VST3 : l'état du composant puis celui du contrôleur, chacun précédé de sa taille et, d'ordinaire, d'un indicateur.
// La bonne disposition est celle dont les tailles tombent juste sur la fin.
std::optional<std::string> vst3State (std::string_view data)
{
    if (data.size() < 8 || u32 (data, 0) == 0)
        return std::nullopt;
    const std::size_t size = u32 (data, 0);
    std::string_view component, controller;
    for (const std::size_t extra : { 4, 0 })
    {
        const auto start = 4 + extra, second = start + size;
        if (second + 4 + extra <= data.size() && second + 4 + extra + u32 (data, second) == data.size())
        {
            component  = data.substr (start, size);
            controller = data.substr (second + 4 + extra);
            return "RK31" + sized (component) + sized (controller);
        }
    }
    const std::size_t start = u32 (data, 4) <= 1 && 8 + size <= data.size() ? 8 : 4;
    if (start + size > data.size())
        return std::nullopt;
    return "RK31" + sized (data.substr (start, size)) + sized ({});
}

// « VST3: Pro-Q 3 (FabFilter) » : le nom, l'éditeur, et s'il s'agit d'un instrument (« VST3i »).
void readDisplayName (std::string_view text, Effect& effect)
{
    if (const auto colon = text.find (':'); colon != std::string_view::npos)
    {
        const auto prefix = trim (text.substr (0, colon));
        if (prefix.size() >= 2 && prefix.size() <= 6 && std::ranges::all_of (prefix, [] (char c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }))
        {
            effect.instrument = prefix.back() == 'i' || prefix.back() == 'I';
            text = trim (text.substr (colon + 1));
        }
    }
    text = trim (text);
    if (const auto open = text.rfind ('('); open != std::string_view::npos && open > 0 && text.back() == ')' && ! trim (text.substr (0, open)).empty())
    {
        effect.vendor = cleanText (text.substr (open + 1, text.size() - open - 2));
        text = trim (text.substr (0, open));
    }
    effect.name = cleanText (text);
}

std::string stemOf (std::string_view file)
{
    const auto name = fileNameOf (file);
    const auto dot = name.rfind ('.');
    return dot == std::string::npos || dot == 0 ? name : name.substr (0, dot);
}

bool startsWithVst3 (std::string_view text)
{
    constexpr std::string_view wanted = "VST3";
    return text.size() >= 4 && std::equal (wanted.begin(), wanted.end(), text.begin(), [] (char a, char b) { return a == b || a + ('a' - 'A') == b; });
}

struct Found
{
    Effect effect;
    std::string id; // FXID du projet, pour retrouver son surnom
};

class ProjectReader
{
public:
    explicit ProjectReader (std::string_view text) : lines (text) {}

    std::vector<ReaperTrack> run()
    {
        lines.next(); // <REAPER_PROJECT
        while (const auto line = lines.next())
        {
            if (*line == ">")
                break;
            if (line->front() != '<')
            {
                if (const auto parts = words (*line); word (parts, 0) == "MASTER_FX")
                    master.track.enabled = word (parts, 1) != "0";
                continue;
            }
            const auto name = word (words (line->substr (1)), 0);
            if (name == "TRACK")
                readTrack();
            else if (name == "MASTERFXLIST")
                readChain (master.main, true, master.track.unreadableStates, 0);
            else if (name == "EXTSTATE")
                readLabels();
            else
                lines.skipBlock();
        }
        if (! master.main.empty())
        {
            master.track.name     = "Master";
            master.track.isMaster = true;
            tracks.push_back (std::move (master));
        }
        std::vector<ReaperTrack> result;
        for (auto& t : tracks)
        {
            for (auto* list : { &t.input, &t.main }) // effets d'entrée d'abord
                for (auto& found : *list)
                {
                    if (const auto label = labels.find (found.id); label != labels.end())
                        found.effect.alias = label->second;
                    t.track.effects.push_back (std::move (found.effect));
                }
            result.push_back (std::move (t.track));
        }
        return result;
    }

private:
    struct Pending
    {
        ReaperTrack track;
        std::vector<Found> input, main;
    };

    void readTrack()
    {
        Pending t;
        t.track.name = "Piste " + std::to_string (tracks.size() + 1);
        bool named = false, armed = false, switched = false;
        while (const auto line = lines.next())
        {
            if (*line == ">")
                break;
            const bool block = line->front() == '<';
            const auto parts = words (block ? line->substr (1) : *line);
            const auto key = word (parts, 0);
            if (block && (key == "FXCHAIN" || key == "FXCHAIN_REC"))
                readChain (key == "FXCHAIN" ? t.main : t.input, true, t.track.unreadableStates, 0);
            else if (block)
                lines.skipBlock();
            else if (key == "NAME" && ! std::exchange (named, true))
            {
                std::string name;
                for (std::size_t i = 1; i < parts.size(); ++i)
                    name.append (i > 1 ? " " : "").append (parts[i]);
                if (name = cleanText (name); ! name.empty())
                    t.track.name = name;
            }
            else if (key == "REC" && ! std::exchange (armed, true))
            {
                const int input = number (word (parts, 2), -1);
                t.track.channel = input < 0 || (input & 4096) != 0 ? -1 : input & 1023; // 4096 : une entrée MIDI
            }
            else if (key == "FX" && ! std::exchange (switched, true))
                t.track.enabled = word (parts, 1) != "0";
        }
        tracks.push_back (std::move (t));
    }

    // « BYPASS bypass hors-ligne » précède chaque effet, « FXID {...} » le suit.
    void readChain (std::vector<Found>& out, bool enclosingOn, int& unreadable, int depth)
    {
        bool on = true, single = false;
        while (const auto line = lines.next())
        {
            if (*line == ">")
                return;
            if (line->front() != '<')
            {
                const auto parts = words (*line);
                if (word (parts, 0) == "BYPASS")
                    on = word (parts, 1) != "1" && word (parts, 2) != "1";
                else if (word (parts, 0) == "FXID" && single)
                    out.back().id = upper (word (parts, 1));
                continue;
            }
            const auto parts = words (line->substr (1));
            const auto name = word (parts, 0);
            const bool enabled = std::exchange (on, true) && enclosingOn;
            single = false;
            if (name == "CONTAINER" && depth < kDeepestContainer) // effets regroupés : mis à plat
            {
                readChain (out, enabled, unreadable, depth + 1);
                continue;
            }
            Effect effect;
            effect.enabled = enabled;
            if (name == "VST")
            {
                readPlugin (parts, effect, unreadable);
                single = true;
            }
            else
            {
                lines.skipBlock();
                static constexpr std::pair<std::string_view, const char*> others[] { { "JS", "JS" }, { "CLAP", "CLAP" }, { "AU", "AU" }, { "DX", "DX" }, { "LV2", "LV2" }, { "VIDEO_EFFECT", "vidéo" } };
                const auto kind = std::ranges::find (others, name, &std::pair<std::string_view, const char*>::first);
                const auto label = word (parts, 1);
                if (kind == std::end (others) || label.find ("reka_spectrum") != std::string_view::npos || label.find ("REKA Spectrum") != std::string_view::npos)
                    continue; // l'analyseur de REKA n'est pas un effet
                effect.kind = kind->second;
                if (label.find (':') != std::string_view::npos)
                    readDisplayName (label, effect);
                else
                    effect.name = stemOf (label);
                if (effect.name.empty())
                    effect.name = effect.kind;
                single = true;
            }
            out.push_back ({ std::move (effect), {} });
        }
    }

    // <VST "VST3: Nom (Éditeur)" fichier 0 "nom donné" id{classe} ...>, puis les réglages en base64.
    void readPlugin (const std::vector<std::string_view>& parts, Effect& effect, int& unreadable)
    {
        const auto display = word (parts, 1);
        readDisplayName (display, effect);
        effect.file = fileNameOf (word (parts, 2));
        effect.kind = startsWithVst3 (display) || endsWithVst3 (effect.file) ? "VST3" : "VST2";
        if (const auto custom = cleanText (word (parts, 4)); ! custom.empty())
            effect.name = custom;
        if (effect.name.empty())
            effect.name = stemOf (effect.file);
        const auto id = word (parts, 5);
        if (effect.kind == "VST3")
        {
            if (const auto open = id.find ('{'); open != std::string_view::npos && id.size() >= open + 34 && id[open + 33] == '}')
                effect.uid = upper (id.substr (open + 1, 32));
        }
        else if (const auto end = std::min (id.find_first_not_of ("0123456789", id.starts_with ('-') ? 1 : 0), id.size()); id.substr (0, end) != "0")
            effect.uid = id.substr (0, end);

        std::vector<std::string_view> data;
        while (const auto line = lines.next())
        {
            if (*line == ">")
                break;
            if (line->front() == '<') // jamais dans un vrai projet
                lines.skipBlock();
            else
                data.push_back (*line);
        }
        if (data.empty())
            return;
        std::optional<std::string> state;
        if (const auto blob = decodeLines (data))
            if (const auto inside = pluginData (*blob); inside && ! inside->empty())
                state = effect.kind == "VST3" ? vst3State (*inside) : std::optional ("RKC2" + std::string (*inside));
        if (state)
            effect.state = toBase64 (*state);
        else
            ++unreadable;
    }

    // Surnoms donnés dans REKA, rangés par identifiant d'effet : « rrggbb_surnom », le surnom en hexadécimal.
    void readLabels()
    {
        for (int depth = 1; depth > 0;)
        {
            const auto line = lines.next();
            if (! line)
                return;
            if (*line == ">")
                --depth;
            else if (line->front() == '<' && line->substr (1) != "REKA_FX")
                lines.skipBlock();
            else if (line->front() == '<')
                ++depth;
            else if (const auto parts = words (*line); depth == 2 && parts.size() == 2)
            {
                std::string alias;
                const auto hex = parts[1].substr (std::min (parts[1].find ('_'), parts[1].size() - 1) + 1);
                for (std::size_t i = 0; i + 1 < hex.size(); i += 2)
                {
                    int byte = 0;
                    std::from_chars (hex.data() + i, hex.data() + i + 2, byte, 16);
                    alias += (char) byte;
                }
                labels[upper (parts[0])] = cleanText (alias, 40);
            }
        }
    }

    static bool endsWithVst3 (const std::string& file)
    {
        return file.size() > 5 && file[file.size() - 5] == '.' && startsWithVst3 (std::string_view (file).substr (file.size() - 4));
    }
    static std::string upper (std::string_view text)
    {
        std::string out (text);
        std::ranges::transform (out, out.begin(), [] (char c) { return c >= 'a' && c <= 'z' ? (char) (c - ('a' - 'A')) : c; });
        return out;
    }

    Lines lines;
    std::vector<Pending> tracks;
    Pending master;
    std::map<std::string, std::string> labels;
};
} // namespace

bool isReaperProject (std::string_view text) { return trim (text.substr (0, 4096)).starts_with ("<REAPER_PROJECT"); }

std::vector<ReaperTrack> readReaperProject (std::string_view text) { return isReaperProject (text) ? ProjectReader (text).run() : std::vector<ReaperTrack>(); }
} // namespace c1202::reka
