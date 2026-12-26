#include "TestHelpers.h"
#include "nowplaying/NowPlaying.h"

#include <doctest/doctest.h>

#include <stdexcept>

using namespace c1202;
using namespace std::chrono_literals;
using test::waitUntil;

namespace
{
// Le système, vu du thread qui l'interroge.
struct FakeSystem
{
    std::mutex mutex;
    std::optional<PlayingTrack> track;
    std::string cover;
    std::vector<INowPlayingSource::Command> received;
    bool exists = true, failing = false, closed = false;
    int opens = 0, reads = 0, coverReads = 0;
};

class FakeSource final : public INowPlayingSource
{
public:
    explicit FakeSource (FakeSystem& s) : system (s) {}
    bool open() override { const std::scoped_lock lock (system.mutex); ++system.opens; return system.exists; }
    std::optional<PlayingTrack> read() override
    {
        const std::scoped_lock lock (system.mutex);
        ++system.reads;
        if (system.failing)
            throw std::runtime_error ("panne");
        return system.track;
    }
    std::string readCover() override { const std::scoped_lock lock (system.mutex); ++system.coverReads; return system.cover; }
    void send (Command c) override
    {
        const std::scoped_lock lock (system.mutex);
        system.received.push_back (c);
        if (c == Command::playPause && system.track)
            system.track->playing = ! system.track->playing;
    }
    void close() override { const std::scoped_lock lock (system.mutex); system.closed = true; }

private:
    FakeSystem& system;
};

constexpr NowPlaying::Pace kFast { 5ms, 1ms, 5ms };
} // namespace

TEST_SUITE_BEGIN ("nowplaying");

TEST_CASE ("le morceau en cours, sa pochette et ses commandes")
{
    FakeSystem system;
    system.track = PlayingTrack { "C'est pas bien", "Spider ZED", "Boite à rythme", "Spotify", true };
    {
        NowPlaying playing (std::make_unique<FakeSource> (system), kFast);
        std::this_thread::sleep_for (20ms);
        CHECK (system.opens == 0); // personne ne regarde : rien n'est demandé au système
        CHECK (playing.isAvailable());

        playing.setWatching (true);
        REQUIRE (waitUntil ([&] { return playing.track().has_value(); }));
        CHECK (playing.track()->artist == "Spider ZED");
        CHECK (playing.track()->cover == nullptr); // le titre n'attend pas la pochette

        { const std::scoped_lock lock (system.mutex); system.cover = "image"; }
        REQUIRE (waitUntil ([&] { return playing.track()->cover != nullptr; }));
        CHECK (*playing.track()->cover == "image");
        const auto settled = playing.revision();
        const auto image   = playing.track()->cover;
        std::this_thread::sleep_for (40ms);
        CHECK (playing.revision() == settled); // rien ne change : rien à redessiner
        { const std::scoped_lock lock (system.mutex); CHECK (system.coverReads <= 9); } // elle n'est pas relue sans fin

        playing.send (NowPlaying::Command::playPause);
        REQUIRE (waitUntil ([&] { return ! playing.track()->playing; }));
        CHECK (playing.track()->cover == image);
        playing.send (NowPlaying::Command::next);
        REQUIRE (waitUntil ([&] { const std::scoped_lock lock (system.mutex); return system.received.size() == 2; }));

        // Morceau suivant : la pochette du précédent ne reste pas dessus.
        { const std::scoped_lock lock (system.mutex); system.track->title = "Autre"; system.cover.clear(); }
        REQUIRE (waitUntil ([&] { return playing.track()->title == "Autre"; }));
        CHECK (playing.track()->cover == nullptr);

        { const std::scoped_lock lock (system.mutex); system.track.reset(); }
        CHECK (waitUntil ([&] { return ! playing.track().has_value(); }));

        playing.setWatching (false);
        std::this_thread::sleep_for (30ms);
        const auto reads = [&] { const std::scoped_lock lock (system.mutex); return system.reads; };
        const auto before = reads();
        std::this_thread::sleep_for (40ms);
        CHECK (reads() == before);
    }
    CHECK (system.closed);
}

TEST_CASE ("un système en panne est réessayé, un système sans contrôles est laissé tranquille")
{
    FakeSystem system;
    system.track   = PlayingTrack { "Titre", {}, {}, {}, true };
    system.failing = true;
    {
        NowPlaying playing (std::make_unique<FakeSource> (system), kFast);
        playing.setWatching (true);
        REQUIRE (waitUntil ([&] { const std::scoped_lock lock (system.mutex); return system.opens >= 3; }));
        CHECK (playing.isAvailable());
        { const std::scoped_lock lock (system.mutex); system.failing = false; }
        CHECK (waitUntil ([&] { return playing.track().has_value(); }));
    }
    FakeSystem old;
    old.exists = false;
    {
        NowPlaying playing (std::make_unique<FakeSource> (old), kFast);
        playing.setWatching (true);
        REQUIRE (waitUntil ([&] { return ! playing.isAvailable(); }));
        std::this_thread::sleep_for (30ms);
        const std::scoped_lock lock (old.mutex);
        CHECK (old.opens == 1);
    }
    NowPlaying none (nullptr);
    none.setWatching (true);
    CHECK_FALSE (none.isAvailable());
}

TEST_CASE ("le nom des lecteurs")
{
    CHECK (playerName ("Spotify.exe") == "Spotify");
    CHECK (playerName ("SpotifyAB.SpotifyMusic_zpdnekdrzrea0!Spotify") == "Spotify");
    CHECK (playerName ("MSEdge") == "Edge");
    CHECK (playerName ("308046B0AF4A39CB") == "Firefox");
    CHECK (playerName ("Microsoft.ZuneMusic_8wekyb3d8bbwe!Microsoft.ZuneMusic") == "Lecteur multimédia");
    CHECK (playerName ("C:\\Programmes\\Foobar2000.exe") == "Foobar2000");
    CHECK (playerName ("firefox.instance_1_42") == "Firefox");
    CHECK (playerName ("").empty());
}
