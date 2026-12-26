// Les vrais contrôles média de Windows : ce programme s'y annonce comme le ferait Spotify, puis se relit.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include "TestHelpers.h"
#include "control/HeadphoneLibrary.h"
#include "nowplaying/NowPlaying.h"

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#pragma warning(push, 0)
#include <windows.h>
#include <systemmediatransportcontrolsinterop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Storage.Streams.h>
#pragma warning(pop)

#include <fstream>
#include <iterator>

using namespace c1202;
using namespace std::chrono_literals;
using namespace winrt::Windows::Media;
using namespace winrt::Windows::Storage::Streams;
using test::waitUntil;

namespace
{
// Une application qui joue de la musique : une fenêtre cachée, et sa boucle de messages.
class FakePlayer
{
public:
    explicit FakePlayer (const std::string& cover)
    {
        std::atomic<bool> ready { false };
        thread = std::thread ([this, &cover, &ready]
        {
            winrt::init_apartment (winrt::apartment_type::single_threaded);
            try
            {
                announce (cover);
            }
            catch (const winrt::hresult_error& e)
            {
                problem = winrt::to_string (e.message());
            }
            ready.store (true);
            MSG message;
            while (! stopping.load())
            {
                while (PeekMessageW (&message, nullptr, 0, 0, PM_REMOVE))
                    DispatchMessageW (&message);
                Sleep (5);
            }
            controls = nullptr;
            if (window != nullptr)
                DestroyWindow (window);
            winrt::uninit_apartment();
        });
        waitUntil ([&ready] { return ready.load(); }, 20s);
    }
    ~FakePlayer()
    {
        stopping.store (true);
        thread.join();
    }

    std::string problem; // vide : annoncé
    std::atomic<int> plays { 0 }, pauses { 0 }, nexts { 0 }, previous { 0 };

private:
    void announce (const std::string& cover)
    {
        window = CreateWindowExW (0, L"STATIC", L"Lecteur d'essai", WS_OVERLAPPED, 0, 0, 10, 10, nullptr, nullptr, GetModuleHandleW (nullptr), nullptr);
        const auto interop = winrt::get_activation_factory<SystemMediaTransportControls, ISystemMediaTransportControlsInterop>();
        winrt::check_hresult (interop->GetForWindow (window, winrt::guid_of<SystemMediaTransportControls>(), winrt::put_abi (controls)));
        controls.IsPlayEnabled (true);
        controls.IsPauseEnabled (true);
        controls.IsNextEnabled (true);
        controls.IsPreviousEnabled (false);
        controls.ButtonPressed ([this] (const SystemMediaTransportControls& c, const SystemMediaTransportControlsButtonPressedEventArgs& e)
        {
            const auto button = e.Button();
            plays    += button == SystemMediaTransportControlsButton::Play ? 1 : 0;
            pauses   += button == SystemMediaTransportControlsButton::Pause ? 1 : 0;
            nexts    += button == SystemMediaTransportControlsButton::Next ? 1 : 0;
            previous += button == SystemMediaTransportControlsButton::Previous ? 1 : 0;
            if (button == SystemMediaTransportControlsButton::Pause)
                c.PlaybackStatus (MediaPlaybackStatus::Paused);
        });

        InMemoryRandomAccessStream image;
        DataWriter writer (image);
        writer.WriteBytes ({ reinterpret_cast<const std::uint8_t*> (cover.data()), (std::uint32_t) cover.size() });
        writer.StoreAsync();
        Sleep (100);
        writer.DetachStream();

        const auto display = controls.DisplayUpdater();
        display.Type (MediaPlaybackType::Music);
        display.MusicProperties().Title (L"C'est pas bien");
        display.MusicProperties().Artist (L"Spider ZED");
        display.MusicProperties().AlbumTitle (L"Boîte à rythme");
        display.Thumbnail (RandomAccessStreamReference::CreateFromStream (image));
        display.Update();
        controls.IsEnabled (true);
        controls.PlaybackStatus (MediaPlaybackStatus::Playing);
    }

    HWND window = nullptr;
    SystemMediaTransportControls controls { nullptr };
    std::atomic<bool> stopping { false };
    std::thread thread;
};

// Ce que Windows répond, étape par étape, quand la pochette manque.
std::string whyNoCover()
{
    using namespace winrt::Windows::Media::Control;
    std::string step = "ouverture";
    try
    {
        const auto session = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get().GetCurrentSession();
        if (session == nullptr)
            return "aucune session";
        step = "morceau";
        const auto thumbnail = session.TryGetMediaPropertiesAsync().get().Thumbnail();
        if (thumbnail == nullptr)
            return "Windows ne donne pas de pochette";
        step = "flux";
        const auto stream = thumbnail.OpenReadAsync().get();
        const auto size   = (std::uint32_t) stream.Size();
        step = "lecture de " + std::to_string (size) + " octets, " + winrt::to_string (stream.ContentType());
        const auto data = stream.ReadAsync (Buffer (size), size, InputStreamOptions::ReadAhead).get();
        return step + " : " + std::to_string (data.Length()) + " lus";
    }
    catch (const winrt::hresult_error& e)
    {
        return step + " : " + winrt::to_string (e.message()) + " (" + std::to_string ((std::uint32_t) e.code().value) + ")";
    }
}
} // namespace

TEST_CASE ("les contrôles média de Windows : morceau, pochette et commandes")
{
    std::ifstream file (REKA_ADVANCED_TEST_COVER, std::ios::binary);
    const std::string cover { std::istreambuf_iterator<char> (file), {} };
    REQUIRE (cover.size() > 1000);
    FakePlayer player (cover);
    REQUIRE (player.problem == "");

    NowPlaying playing (createNowPlayingSource (nullptr), { 400ms, 50ms, 200ms });
    playing.setWatching (true);
    REQUIRE (waitUntil ([&] { return playing.track().has_value(); }, 15s));
    const auto track = *playing.track();
    MESSAGE ("lu : ", track.title, " / ", track.artist, " / ", track.album, " / ", track.app);
    CHECK (track.title == "C'est pas bien");
    CHECK (track.artist == "Spider ZED");
    CHECK (track.album == "Boîte à rythme");
    CHECK (track.playing);
    CHECK (track.canNext);
    CHECK_FALSE (track.canPrevious);
    if (! waitUntil ([&] { return playing.track()->cover != nullptr; }, 10s))
    {
        winrt::init_apartment();
        FAIL_CHECK ("pochette absente, ", whyNoCover());
    }
    else
        CHECK (*playing.track()->cover == cover);

    playing.send (NowPlaying::Command::next);
    CHECK (waitUntil ([&] { return player.nexts.load() == 1; }));
    playing.send (NowPlaying::Command::playPause);
    CHECK (waitUntil ([&] { return player.pauses.load() == 1; }));
    CHECK (waitUntil ([&] { return ! playing.track()->playing; }));
    playing.send (NowPlaying::Command::playPause);
    CHECK (waitUntil ([&] { return player.plays.load() == 1; }));
    CHECK (player.previous.load() == 0);
}
