// Windows 10 (1809) et suivants : contrôles média du système, GlobalSystemMediaTransportControls.
#include "NowPlaying.h"

#include "control/HeadphoneLibrary.h"

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#pragma warning(push, 0)
#include <windows.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>
#pragma warning(pop)

#include <stdexcept>
#include <string_view>

namespace c1202
{
namespace
{
using winrt::Windows::Foundation::AsyncStatus;
using namespace winrt::Windows::Media::Control;
using namespace winrt::Windows::Storage::Streams;
constexpr std::chrono::seconds kTimeout { 3 }; // Windows ne répond pas : on n'attend pas plus

// Résultat d'une opération asynchrone de Windows.
template <typename Operation>
auto finish (const Operation& operation)
{
    if (operation.wait_for (kTimeout) == AsyncStatus::Started)
    {
        operation.Cancel();
        throw std::runtime_error ("Windows ne répond pas (contrôles média)");
    }
    return operation.GetResults(); // lève l'erreur de Windows si l'opération a échoué
}

std::string trimmed (const winrt::hstring& text)
{
    const auto s = winrt::to_string (text);
    const auto first = s.find_first_not_of (" \t\r\n");
    return first == std::string::npos ? std::string() : s.substr (first, s.find_last_not_of (" \t\r\n") - first + 1);
}

class WindowsMediaSession final : public INowPlayingSource
{
public:
    bool open() override
    {
        return translated ([this]
        {
            if (! initialised)
                winrt::init_apartment (winrt::apartment_type::multi_threaded);
            initialised = true;
            try
            {
                manager = finish (GlobalSystemMediaTransportControlsSessionManager::RequestAsync());
            }
            catch (const winrt::hresult_error& e)
            {
                if (e.code() == winrt::hresult (REGDB_E_CLASSNOTREG)) // Windows trop ancien
                    return false;
                throw;
            }
            return manager != nullptr;
        });
    }

    void close() override // dans le thread qui a ouvert, avant qu'il ne finisse
    {
        thumbnail = nullptr;
        session   = nullptr;
        manager   = nullptr;
        if (initialised)
            winrt::uninit_apartment();
        initialised = false;
    }

    std::optional<PlayingTrack> read() override
    {
        return translated ([this] () -> std::optional<PlayingTrack>
        {
            thumbnail = nullptr;
            session   = manager.GetCurrentSession();
            if (session == nullptr)
                return std::nullopt;
            const auto song = finish (session.TryGetMediaPropertiesAsync());
            if (song == nullptr || trimmed (song.Title()).empty())
                return std::nullopt;
            PlayingTrack track;
            track.title  = trimmed (song.Title());
            track.artist = trimmed (song.Artist());
            track.album  = trimmed (song.AlbumTitle());
            track.app    = playerName (winrt::to_string (session.SourceAppUserModelId()));
            if (const auto playback = session.GetPlaybackInfo())
            {
                track.playing = playback.PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
                if (const auto controls = playback.Controls())
                {
                    track.canPrevious  = controls.IsPreviousEnabled();
                    track.canNext      = controls.IsNextEnabled();
                    track.canPlayPause = controls.IsPlayPauseToggleEnabled() || controls.IsPlayEnabled() || controls.IsPauseEnabled();
                }
            }
            thumbnail = song.Thumbnail();
            return track;
        });
    }

    std::string readCover() override
    {
        if (thumbnail == nullptr)
            return {};
        try
        {
            const auto stream = finish (thumbnail.OpenReadAsync());
            const auto size   = stream.Size();
            if (size == 0 || size > kMaxCoverBytes)
                return {};
            const Buffer buffer ((std::uint32_t) size);
            const auto data = finish (stream.ReadAsync (buffer, (std::uint32_t) size, InputStreamOptions::ReadAhead));
            return { reinterpret_cast<const char*> (data.data()), data.Length() };
        }
        catch (const winrt::hresult_error&) // sans pochette : le titre reste
        {
            return {};
        }
    }

    void send (Command command) override
    {
        translated ([this, command]
        {
            session = manager.GetCurrentSession();
            if (session == nullptr)
                return;
            if (command == Command::playPause)
                finish (session.TryTogglePlayPauseAsync());
            else if (command == Command::next)
                finish (session.TrySkipNextAsync());
            else
                finish (session.TrySkipPreviousAsync());
        });
    }

private:
    template <typename Function>
    auto translated (Function&& function) -> decltype (function())
    {
        try
        {
            return function();
        }
        catch (const winrt::hresult_error& e)
        {
            throw std::runtime_error (winrt::to_string (e.message()));
        }
    }

    bool initialised = false;
    GlobalSystemMediaTransportControlsSessionManager manager { nullptr };
    GlobalSystemMediaTransportControlsSession session { nullptr };
    IRandomAccessStreamReference thumbnail { nullptr };
};
} // namespace

std::unique_ptr<INowPlayingSource> createNowPlayingSource (std::unique_ptr<IWebFetcher>) { return std::make_unique<WindowsMediaSession>(); }
} // namespace c1202
