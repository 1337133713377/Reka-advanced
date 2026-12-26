#include "NowPlaying.h"

#include <algorithm>
#include <array>
#include <exception>
#include <utility>

namespace c1202
{
namespace
{
constexpr int kCoverReads = 8; // la pochette arrive souvent un peu après le titre
} // namespace

NowPlaying::NowPlaying (std::unique_ptr<INowPlayingSource> s) : NowPlaying (std::move (s), Pace {}) {}
NowPlaying::NowPlaying (std::unique_ptr<INowPlayingSource> s, Pace p) : source (std::move (s)), pace (p), available (source != nullptr) {}

NowPlaying::~NowPlaying()
{
    {
        const std::scoped_lock lock (mutex);
        stopping = true;
    }
    wake.notify_all();
    if (thread.joinable())
    {
        source->cancel();
        thread.join();
    }
}

void NowPlaying::setWatching (bool on)
{
    if (source == nullptr)
        return;
    {
        const std::scoped_lock lock (mutex);
        if (watching == on)
            return;
        watching = on;
    }
    if (! thread.joinable())
        thread = std::thread ([this] { run(); });
    wake.notify_all();
}

std::optional<PlayingTrack> NowPlaying::track() const
{
    const std::scoped_lock lock (mutex);
    return current;
}

void NowPlaying::send (Command command)
{
    {
        const std::scoped_lock lock (mutex);
        if (commands.size() < 8) // des clics en rafale pendant que le système ne répond pas
            commands.push_back (command);
    }
    wake.notify_all();
}

void NowPlaying::publish (std::optional<PlayingTrack> track)
{
    const std::scoped_lock lock (mutex);
    if (track == current)
        return;
    current = std::move (track);
    changes.fetch_add (1);
}

void NowPlaying::run()
{
    bool opened = false;
    int coverReads = 0;
    std::optional<PlayingTrack> last;
    const auto sameSong = [] (const PlayingTrack& a, const PlayingTrack& b) { return a.title == b.title && a.artist == b.artist && a.album == b.album && a.app == b.app; };

    std::unique_lock lock (mutex);
    while (! stopping)
    {
        if (! watching)
        {
            wake.wait (lock, [this] { return stopping || watching; });
            continue;
        }
        const auto asked = std::exchange (commands, {});
        lock.unlock();
        auto pause = asked.empty() ? pace.poll : pace.afterCommand;
        try
        {
            if (! opened && ! (opened = source->open()))
            {
                available.store (false);
                break;
            }
            for (const auto command : asked)
                source->send (command);
            auto track = source->read();
            if (track && last && sameSong (*track, *last))
                track->cover = last->cover;
            else
                coverReads = kCoverReads;
            publish (track); // le titre n'attend pas l'image
            if (track && coverReads > 0)
            {
                --coverReads;
                if (auto cover = source->readCover(); ! cover.empty() && (track->cover == nullptr || *track->cover != cover))
                {
                    track->cover = std::make_shared<const std::string> (std::move (cover));
                    publish (track);
                }
            }
            last = std::move (track);
        }
        catch (const std::exception&) // le système ne répond pas : on garde ce qui est affiché, puis on réessaie
        {
            opened = false;
            pause  = pace.retry;
        }
        lock.lock();
        wake.wait_for (lock, pause, [this] { return stopping || ! watching || ! commands.empty(); });
    }
    if (lock.owns_lock())
        lock.unlock();
    source->close();
}

std::string playerName (const std::string& appId)
{
    struct Known { const char *id, *name; };
    static constexpr std::array<Known, 17> known { {
        { "spotify", "Spotify" }, { "deezer", "Deezer" }, { "chrome", "Chrome" }, { "msedge", "Edge" }, { "firefox", "Firefox" }, { "308046b0af4a39cb", "Firefox" },
        { "opera", "Opera" }, { "brave", "Brave" }, { "vivaldi", "Vivaldi" }, { "vlc", "VLC" }, { "itunes", "iTunes" }, { "applemusic", "Apple Music" },
        { "microsoft.zunemusic", "Lecteur multimédia" }, { "tidal", "TIDAL" }, { "amazon music", "Amazon Music" }, { "discord", "Discord" }, { "youtube music", "YouTube Music" } } };

    auto name = appId.substr (appId.rfind ('!') + 1); // « Paquet_abc!Application »
    name = name.substr (name.find_last_of ("/\\") + 1);
    const auto lower = [] (std::string s)
    {
        std::ranges::transform (s, s.begin(), [] (char c) { return c >= 'A' && c <= 'Z' ? (char) (c + ('a' - 'A')) : c; });
        return s;
    };
    if (name.size() > 4 && lower (name).ends_with (".exe"))
        name.resize (name.size() - 4);
    const auto key = lower (name);
    for (const auto& k : known)
        if (key.starts_with (k.id))
            return k.name;
    return name;
}
} // namespace c1202
