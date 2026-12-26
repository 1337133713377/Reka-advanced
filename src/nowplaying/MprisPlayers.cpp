// Linux : les lecteurs s'annoncent sur le bus de la session, selon MPRIS 2 (Spotify, Firefox, Chrome, VLC, mpv...).
// https://specifications.freedesktop.org/mpris-spec/latest/
#include "DBus.h"
#include "NowPlaying.h"

#include "control/HeadphoneLibrary.h"
#include "core/util/Base64.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>
#include <string_view>

namespace c1202
{
namespace
{
constexpr std::string_view kPrefix = "org.mpris.MediaPlayer2.";
constexpr const char *kPath = "/org/mpris/MediaPlayer2", *kRoot = "org.mpris.MediaPlayer2", *kPlayer = "org.mpris.MediaPlayer2.Player";

std::string percentDecoded (std::string_view text)
{
    const auto digit = [] (char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i)
        if (text[i] == '%' && i + 2 < text.size() && digit (text[i + 1]) >= 0 && digit (text[i + 2]) >= 0)
        {
            out += (char) (digit (text[i + 1]) * 16 + digit (text[i + 2]));
            i += 2;
        }
        else
            out += text[i];
    return out;
}

std::string readFile (const std::string& path)
{
    std::error_code error;
    if (const auto size = std::filesystem::is_regular_file (path, error) ? std::filesystem::file_size (path, error) : 0; error || size == 0 || size > kMaxCoverBytes)
        return {};
    std::ifstream in (path, std::ios::binary);
    std::string data { std::istreambuf_iterator<char> (in), {} };
    return data.size() <= kMaxCoverBytes ? data : std::string();
}

class MprisPlayers final : public INowPlayingSource
{
public:
    explicit MprisPlayers (std::unique_ptr<IWebFetcher> w) : web (std::move (w)) {}

    bool open() override
    {
        const auto* api = dbus::Api::load();
        const auto address = dbus::sessionAddress();
        if (api == nullptr || address.empty())
            return false;
        bus = std::make_unique<dbus::Bus> (*api, address);
        return true;
    }
    void close() override { bus.reset(); }
    void cancel() override { if (web != nullptr) web->cancel(); }

    std::optional<PlayingTrack> read() override
    {
        // Celui qui joue l'emporte ; à égalité, celui qu'on suivait déjà.
        struct Candidate { std::string name; dbus::Value state; int rank; };
        std::optional<Candidate> best;
        for (const auto& name : bus->call ("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "ListNames").list)
        {
            if (! name.text.starts_with (kPrefix) || name.text == "org.mpris.MediaPlayer2.playerctld") // un relais, qui montrerait le même deux fois
                continue;
            try
            {
                auto state = bus->call (name.text, kPath, "org.freedesktop.DBus.Properties", "GetAll", { kPlayer });
                const auto& status = state["PlaybackStatus"].text;
                if (state["Metadata"]["xesam:title"].text.empty() || status == "Stopped")
                    continue;
                const int rank = (status == "Playing" ? 2 : 0) + (name.text == followed ? 1 : 0);
                if (! best || rank > best->rank)
                    best = Candidate { name.text, std::move (state), rank };
            }
            catch (const dbus::Failure&) {} // il vient de se fermer, ou il est figé : les autres répondent
        }
        followed = best ? best->name : std::string();
        art      = best ? best->state["Metadata"]["mpris:artUrl"].text : std::string();
        if (! best)
            return std::nullopt;

        const auto& song = best->state["Metadata"];
        PlayingTrack track;
        track.title = song["xesam:title"].text;
        for (const auto& artist : song["xesam:artist"].list)
            track.artist += (track.artist.empty() ? "" : ", ") + artist.text;
        track.album   = song["xesam:album"].text;
        track.app     = identityOf (best->name);
        track.playing = best->state["PlaybackStatus"].text == "Playing";
        track.canPrevious  = best->state["CanGoPrevious"].flag;
        track.canNext      = best->state["CanGoNext"].flag;
        track.canPlayPause = best->state[track.playing ? "CanPause" : "CanPlay"].flag;
        return track;
    }

    std::string readCover() override
    {
        if (art == coverUrl)
            return cover;
        if (web != nullptr && (art.starts_with ("https://") || art.starts_with ("http://")))
        {
            // À part : pendant ce temps, « pause » doit répondre.
            if (! download.valid())
            {
                downloadUrl = art;
                download    = std::async (std::launch::async, [this, url = art] { std::string error; return web->get (url, kMaxCoverBytes, error).value_or (std::string()); });
            }
            if (download.wait_for (std::chrono::milliseconds (400)) != std::future_status::ready)
                return {};
            keep (downloadUrl, download.get());
        }
        else
            keep (art, load (art));
        return art == coverUrl ? cover : std::string();
    }

    void send (Command command) override
    {
        if (! followed.empty())
            bus->call (followed, kPath, kPlayer, command == Command::playPause ? "PlayPause" : command == Command::next ? "Next" : "Previous");
    }

private:
    std::string identityOf (const std::string& name)
    {
        if (name != identified)
        {
            identified = name;
            try
            {
                identity = bus->call (name, kPath, "org.freedesktop.DBus.Properties", "Get", { kRoot, "Identity" }).text;
            }
            catch (const dbus::Failure&)
            {
                identity = playerName (name.substr (kPrefix.size()));
            }
        }
        return identity;
    }

    void keep (const std::string& url, std::string image)
    {
        cover    = std::move (image);
        coverUrl = cover.empty() ? std::string() : url; // une image qui manque sera redemandée
    }

    static std::string load (const std::string& url)
    {
        if (url.starts_with ("file://"))
            return readFile (percentDecoded (std::string_view (url).substr (7)));
        if (const auto comma = url.find (";base64,"); url.starts_with ("data:image/") && comma != std::string::npos && url.size() < 2 * kMaxCoverBytes)
            return fromBase64 (std::string_view (url).substr (comma + 8)).value_or (std::string());
        return {};
    }

    const std::unique_ptr<IWebFetcher> web;
    std::unique_ptr<dbus::Bus> bus;
    std::string followed, art;          // le lecteur montré, et l'adresse de sa pochette
    std::string cover, coverUrl;        // la dernière chargée
    std::string identified, identity;   // le dernier lecteur nommé
    std::string downloadUrl;
    std::future<std::string> download;  // en dernier : attendu avant que le reste ne disparaisse
};
} // namespace

std::unique_ptr<INowPlayingSource> createNowPlayingSource (std::unique_ptr<IWebFetcher> web) { return std::make_unique<MprisPlayers> (std::move (web)); }
} // namespace c1202
