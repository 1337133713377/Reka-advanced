// Un vrai bus D-Bus et de faux lecteurs, qui répondent comme Spotify ou Firefox.
//
// À lancer par CTest, ou à la main :  dbus-run-session -- ./reka_advanced_nowplaying_tests
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include "TestHelpers.h"
#include "control/HeadphoneLibrary.h"
#include "nowplaying/DBus.h"
#include "nowplaying/NowPlaying.h"

#include <filesystem>
#include <fstream>

using namespace c1202;
using namespace std::chrono_literals;
using test::waitUntil;
using Command = INowPlayingSource::Command;

namespace
{
// Ce que libdbus offre à ceux qui répondent.
struct ServerApi
{
    const dbus::Api& api = *dbus::Api::load();
    int (*request_name) (dbus::Connection*, const char*, unsigned, dbus::Error*) = nullptr;
    unsigned (*read_write) (dbus::Connection*, int) = nullptr;
    const char* (*get_member) (dbus::Message*) = nullptr;
    dbus::Message* (*new_return) (dbus::Message*) = nullptr;
    unsigned (*send) (dbus::Connection*, dbus::Message*, std::uint32_t*) = nullptr;
    unsigned (*open) (dbus::Iterator*, int, const char*, dbus::Iterator*) = nullptr;
    unsigned (*close) (dbus::Iterator*, dbus::Iterator*) = nullptr;

    ServerApi()
    {
        REQUIRE (api.bind (request_name, "dbus_bus_request_name"));
        REQUIRE (api.bind (read_write, "dbus_connection_read_write"));
        REQUIRE (api.bind (get_member, "dbus_message_get_member"));
        REQUIRE (api.bind (new_return, "dbus_message_new_method_return"));
        REQUIRE (api.bind (send, "dbus_connection_send"));
        REQUIRE (api.bind (open, "dbus_message_iter_open_container"));
        REQUIRE (api.bind (close, "dbus_message_iter_close_container"));
    }
};

class FakePlayer
{
public:
    struct State
    {
        std::string status = "Playing", title, album, artUrl;
        std::vector<std::string> artists;
        bool canPrevious = true;
    };

    FakePlayer (const std::string& name, std::string id, State s) : identity (std::move (id)), state (std::move (s))
    {
        dbus::Error error;
        connection = bus.api.connection_open_private (dbus::sessionAddress().c_str(), &error);
        REQUIRE (connection != nullptr);
        bus.api.connection_set_exit_on_disconnect (connection, 0);
        REQUIRE (bus.api.bus_register (connection, &error) != 0);
        REQUIRE (bus.request_name (connection, ("org.mpris.MediaPlayer2." + name).c_str(), 0, &error) == 1);
        thread = std::thread ([this] { serve(); });
    }
    ~FakePlayer()
    {
        stopping.store (true);
        thread.join();
        bus.api.connection_close (connection);
        bus.api.connection_unref (connection);
    }

    void set (const std::function<void (State&)>& change) { const std::scoped_lock lock (mutex); change (state); }
    std::vector<std::string> received() { const std::scoped_lock lock (mutex); return calls; }

private:
    void serve()
    {
        while (! stopping.load())
        {
            bus.read_write (connection, 5);
            while (auto* message = bus.api.connection_pop_message (connection))
            {
                answer (message);
                bus.api.message_unref (message);
            }
        }
        bus.read_write (connection, 0);
    }

    void answer (dbus::Message* message)
    {
        const std::string member = bus.get_member (message) != nullptr ? bus.get_member (message) : "";
        if (member == "NameAcquired")
            return;
        auto* reply = bus.new_return (message);
        dbus::Iterator out;
        bus.api.message_iter_init_append (reply, &out);
        const std::scoped_lock lock (mutex);
        if (member == "Get")
            text (out, identity);
        else if (member == "GetAll")
        {
            dbus::Iterator fields;
            bus.open (&out, 'a', "{sv}", &fields);
            entry (fields, "PlaybackStatus", [&] (auto& at) { text (at, state.status); });
            entry (fields, "Volume", [&] (auto& at) { const double one = 1.0; basic (at, 'd', "d", &one); });
            for (const auto* name : { "CanGoNext", "CanPause", "CanPlay", "CanGoPrevious" })
                entry (fields, name, [&] (auto& at) { const std::uint32_t on = name != std::string ("CanGoPrevious") || state.canPrevious ? 1 : 0; basic (at, 'b', "b", &on); });
            entry (fields, "Metadata", [&] (auto& at)
            {
                dbus::Iterator variant, song;
                bus.open (&at, 'v', "a{sv}", &variant);
                bus.open (&variant, 'a', "{sv}", &song);
                entry (song, "mpris:length", [&] (auto& a) { const std::int64_t length = 180'000'000; basic (a, 'x', "x", &length); });
                if (! state.title.empty())
                    entry (song, "xesam:title", [&] (auto& a) { text (a, state.title); });
                entry (song, "xesam:album", [&] (auto& a) { text (a, state.album); });
                entry (song, "mpris:artUrl", [&] (auto& a) { text (a, state.artUrl); });
                entry (song, "xesam:artist", [&] (auto& a)
                {
                    dbus::Iterator inside, list;
                    bus.open (&a, 'v', "as", &inside);
                    bus.open (&inside, 'a', "s", &list);
                    for (const auto& artist : state.artists)
                    {
                        const auto* c = artist.c_str();
                        bus.api.message_iter_append_basic (&list, 's', &c);
                    }
                    bus.close (&inside, &list);
                    bus.close (&a, &inside);
                });
                bus.close (&variant, &song);
                bus.close (&at, &variant);
            });
            bus.close (&out, &fields);
        }
        else
        {
            calls.push_back (member);
            if (member == "PlayPause")
                state.status = state.status == "Playing" ? "Paused" : "Playing";
        }
        bus.send (connection, reply, nullptr);
        bus.api.message_unref (reply);
    }

    void basic (dbus::Iterator& at, int type, const char* signature, const void* value)
    {
        dbus::Iterator variant;
        bus.open (&at, 'v', signature, &variant);
        bus.api.message_iter_append_basic (&variant, type, value);
        bus.close (&at, &variant);
    }
    void text (dbus::Iterator& at, const std::string& value) { const auto* c = value.c_str(); basic (at, 's', "s", &c); }
    template <typename Write>
    void entry (dbus::Iterator& fields, const char* name, Write&& write)
    {
        dbus::Iterator pair;
        bus.open (&fields, 'e', nullptr, &pair);
        bus.api.message_iter_append_basic (&pair, 's', &name);
        write (pair);
        bus.close (&fields, &pair);
    }

    ServerApi bus;
    const std::string identity;
    std::mutex mutex;
    State state;
    std::vector<std::string> calls;
    dbus::Connection* connection = nullptr;
    std::atomic<bool> stopping { false };
    std::thread thread;
};

struct FakeWeb final : IWebFetcher
{
    std::optional<std::string> get (const std::string& url, std::size_t, std::string&) override { ++requests; return "image de " + url; }
    void cancel() override {}
    static inline std::atomic<int> requests { 0 };
};
} // namespace

TEST_CASE ("les lecteurs du bus de session")
{
    REQUIRE (dbus::Api::load() != nullptr);
    const auto source = createNowPlayingSource (std::make_unique<FakeWeb>());
    REQUIRE (source->open());
    CHECK_FALSE (source->read()); // personne

    const auto image = std::filesystem::temp_directory_path() / "reka advanced é.jpg";
    std::ofstream (image, std::ios::binary) << "JPEG";

    FakePlayer firefox ("firefox.instance_1_42", "Mozilla Firefox", { "Paused", "Une vidéo", {}, "file://" + (image.parent_path() / "reka%20advanced%20%C3%A9.jpg").string(), { "Quelqu'un" }, false });
    auto track = source->read();
    REQUIRE (track);
    CHECK (track->title == "Une vidéo");
    CHECK (track->artist == "Quelqu'un");
    CHECK (track->app == "Mozilla Firefox");
    CHECK_FALSE (track->playing);
    CHECK_FALSE (track->canPrevious);
    CHECK (track->canNext);
    CHECK (track->canPlayPause);
    CHECK (source->readCover() == "JPEG");

    // Celui qui joue passe devant celui qui est en pause.
    FakePlayer spotify ("spotify", "Spotify", { "Playing", "C'est pas bien", "Boite à rythme", "https://i.scdn.co/image/1", { "Spider ZED", "Invité" } });
    track = source->read();
    REQUIRE (track);
    CHECK (track->title == "C'est pas bien");
    CHECK (track->artist == "Spider ZED, Invité");
    CHECK (track->album == "Boite à rythme");
    CHECK (track->app == "Spotify");
    CHECK (track->playing);
    std::string cover;
    CHECK (waitUntil ([&] { return ! (cover = source->readCover()).empty(); }));
    CHECK (cover == "image de https://i.scdn.co/image/1");
    CHECK (source->readCover() == cover);
    CHECK (FakeWeb::requests == 1); // une seule fois par pochette

    // Les commandes vont au lecteur montré, qui reste affiché une fois en pause.
    source->send (Command::next);
    source->send (Command::previous);
    source->send (Command::playPause);
    CHECK (spotify.received() == std::vector<std::string> { "Next", "Previous", "PlayPause" });
    CHECK (firefox.received().empty());
    track = source->read();
    REQUIRE (track);
    CHECK (track->app == "Spotify");
    CHECK_FALSE (track->playing);

    // Arrêté, ou sans titre : il ne compte plus.
    spotify.set ([] (auto& s) { s.status = "Stopped"; });
    CHECK (source->read()->app == "Mozilla Firefox");
    firefox.set ([] (auto& s) { s.title.clear(); });
    CHECK_FALSE (source->read());
    firefox.set ([] (auto& s) { s.title = "Image dans l'adresse"; s.artUrl = "data:image/png;base64,UE5H"; });
    REQUIRE (source->read());
    CHECK (source->readCover() == "PNG");
    firefox.set ([] (auto& s) { s.artUrl = "file:///dev/zero"; });
    REQUIRE (source->read());
    CHECK (source->readCover().empty());

    std::filesystem::remove (image);
    source->close();
}

TEST_CASE ("de bout en bout, avec le thread de l'application")
{
    FakePlayer player ("vlc", "Lecteur multimédia VLC", { "Playing", "Titre", "Album", {}, { "Artiste" } });
    NowPlaying playing (createNowPlayingSource (nullptr), { 20ms, 10ms, 20ms });
    playing.setWatching (true);
    REQUIRE (waitUntil ([&] { return playing.track().has_value(); }));
    CHECK (playing.track()->playing);
    playing.send (Command::playPause);
    CHECK (waitUntil ([&] { return ! playing.track()->playing; }));
    CHECK (player.received() == std::vector<std::string> { "PlayPause" });
}
