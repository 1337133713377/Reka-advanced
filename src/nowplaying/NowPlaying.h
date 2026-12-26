// Musique en cours sur l'ordinateur : titre, artiste, pochette, et commandes précédent, lecture ou pause, suivant de
// l'application qui joue (Spotify, Deezer, un navigateur...). Rien à régler dans ces applications : elles l'annoncent
// déjà au système. Windows : contrôles média, ceux du volume et de l'écran de verrouillage. Linux : MPRIS, par D-Bus.
//
// Tout se passe dans un thread à part, qui dort entre deux lectures : ni l'interface ni le son n'attendent jamais.
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace c1202
{
class IWebFetcher;

struct PlayingTrack
{
    std::string title, artist, album;
    std::string app; // « Spotify »
    bool playing = false;
    bool canPrevious = true, canNext = true, canPlayPause = true;
    std::shared_ptr<const std::string> cover {}; // image telle que l'application la donne (JPEG, PNG...) ; nullptr : aucune

    bool operator== (const PlayingTrack&) const = default;
};

// Ce que le système en dit. Appelé d'un seul thread, sauf cancel(). Une exception : à rouvrir un peu plus tard.
class INowPlayingSource
{
public:
    enum class Command { playPause, next, previous };

    virtual ~INowPlayingSource() = default;
    virtual bool open() = 0;                          // false : ce système n'offre rien, inutile d'insister
    virtual std::optional<PlayingTrack> read() = 0;   // sans la pochette ; vide si rien ne joue
    virtual std::string readCover() = 0;              // du dernier morceau lu ; vide si elle manque encore
    virtual void send (Command) = 0;
    virtual void close() {}                           // plus rien ne sera demandé
    virtual void cancel() {}                          // d'un autre thread : interrompt ce qui est long, pour de bon
};

// `web` sert aux pochettes données par une adresse (Linux) ; nullptr : elles manqueront.
std::unique_ptr<INowPlayingSource> createNowPlayingSource (std::unique_ptr<IWebFetcher> web);

class NowPlaying
{
public:
    using Command = INowPlayingSource::Command;
    struct Pace { std::chrono::milliseconds poll { 1000 }, afterCommand { 250 }, retry { 3000 }; };

    explicit NowPlaying (std::unique_ptr<INowPlayingSource>); // nullptr : indisponible
    NowPlaying (std::unique_ptr<INowPlayingSource>, Pace);
    ~NowPlaying();
    NowPlaying (const NowPlaying&) = delete;
    NowPlaying& operator= (const NowPlaying&) = delete;

    void setWatching (bool); // rien n'est lu tant que personne ne regarde
    bool isAvailable() const noexcept { return available.load(); }
    std::uint32_t revision() const noexcept { return changes.load(); } // augmente quand le morceau ou son état change
    std::optional<PlayingTrack> track() const;
    void send (Command);

private:
    void run();
    void publish (std::optional<PlayingTrack>);

    const std::unique_ptr<INowPlayingSource> source;
    const Pace pace;
    mutable std::mutex mutex;
    std::condition_variable wake;
    std::vector<Command> commands;
    std::optional<PlayingTrack> current;
    bool watching = false, stopping = false;
    std::atomic<bool> available;
    std::atomic<std::uint32_t> changes { 0 };
    std::thread thread; // démarré à la première demande
};

// Nom affiché de l'application, d'après son identifiant Windows : « Spotify.exe », « MSEdge »...
std::string playerName (const std::string& appId);

inline constexpr std::size_t kMaxCoverBytes = 4 << 20;
} // namespace c1202
