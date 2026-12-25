#include "SystemSound.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#endif

namespace c1202
{
std::vector<char> wavInMemory (const std::vector<float>& stereo, int sampleRate)
{
    constexpr std::uint32_t kHeader = 44, kFrameBytes = 4;
    const auto dataBytes = (std::uint32_t) (stereo.size() / 2 * kFrameBytes);
    std::vector<char> wav;
    wav.reserve (kHeader + dataBytes);
    const auto text = [&wav] (std::string_view t) { wav.insert (wav.end(), t.begin(), t.end()); };
    const auto number = [&wav] (std::uint32_t value, int bytes) { for (int i = 0; i < bytes; ++i) wav.push_back ((char) (value >> (8 * i) & 0xff)); };
    text ("RIFF"); number (kHeader - 8 + dataBytes, 4); text ("WAVE");
    text ("fmt "); number (16, 4); number (1, 2); number (2, 2);
    number ((std::uint32_t) sampleRate, 4); number ((std::uint32_t) sampleRate * kFrameBytes, 4); number (kFrameBytes, 2); number (16, 2);
    text ("data"); number (dataBytes, 4);
    for (std::size_t i = 0; i < stereo.size() / 2 * 2; ++i)
        number ((std::uint32_t) (std::int32_t) std::lround (std::clamp (stereo[i], -1.0f, 1.0f) * 32767.0f), 2);
    return wav;
}

#ifdef _WIN32
namespace
{
class WindowsSound final : public SystemSound
{
public:
    explicit WindowsSound (std::vector<char> w) : wav (std::move (w)) {}
    ~WindowsSound() override { PlaySoundW (nullptr, nullptr, 0); } // avant que `wav` ne disparaisse
    bool start() const { return PlaySoundW (reinterpret_cast<LPCWSTR> (wav.data()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT) != FALSE; }

private:
    const std::vector<char> wav; // lu pendant toute la lecture
};
} // namespace

std::unique_ptr<SystemSound> SystemSound::play (std::vector<float> stereo, int sampleRate)
{
    if (stereo.empty() || sampleRate <= 0)
        return nullptr;
    auto sound = std::make_unique<WindowsSound> (wavInMemory (stereo, sampleRate));
    return sound->start() ? std::move (sound) : nullptr;
}
#endif
} // namespace c1202
