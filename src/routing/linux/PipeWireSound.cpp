#include "routing/SystemSound.h"

#if ! C1202_HAVE_PIPEWIRE

namespace c1202
{
std::unique_ptr<SystemSound> SystemSound::play (std::vector<float>, int) { return nullptr; }
}

#else

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wold-style-cast"
#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>

namespace c1202
{
namespace
{
class PipeWireSound final : public SystemSound
{
public:
    PipeWireSound (std::vector<float> s, int r) : stereo (std::move (s)), rate (r) {}
    ~PipeWireSound() override
    {
        if (loop != nullptr)
            pw_thread_loop_stop (loop);
        if (stream != nullptr)
            pw_stream_destroy (stream);
        if (loop != nullptr)
            pw_thread_loop_destroy (loop);
    }

    bool start()
    {
        pw_init (nullptr, nullptr); // compte ses appels : sans effet si la console l'a déjà fait
        loop = pw_thread_loop_new ("introduction", nullptr);
        if (loop == nullptr)
            return false;
        static const pw_stream_events events = []
        {
            pw_stream_events e {};
            e.version = PW_VERSION_STREAM_EVENTS;
            e.process = [] (void* self) { static_cast<PipeWireSound*> (self)->process(); };
            return e;
        }();
        stream = pw_stream_new_simple (pw_thread_loop_get_loop (loop), "Introduction",
                                       pw_properties_new (PW_KEY_APP_NAME, "REKA Advanced", PW_KEY_NODE_NAME, "reka-advanced-intro",
                                                          PW_KEY_MEDIA_TYPE, "Audio", PW_KEY_MEDIA_CATEGORY, "Playback", PW_KEY_MEDIA_ROLE, "Movie", nullptr),
                                       &events, this);
        if (stream == nullptr)
            return false;

        std::array<std::uint8_t, 1024> space;
        auto builder = SPA_POD_BUILDER_INIT (space.data(), (std::uint32_t) space.size());
        spa_audio_info_raw info {};
        info.format   = SPA_AUDIO_FORMAT_F32;
        info.rate     = (std::uint32_t) rate;
        info.channels = 2;
        info.position[0] = SPA_AUDIO_CHANNEL_FL;
        info.position[1] = SPA_AUDIO_CHANNEL_FR;
        const spa_pod* format = spa_format_audio_raw_build (&builder, SPA_PARAM_EnumFormat, &info);
        const auto flags = (pw_stream_flags) (PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS | PW_STREAM_FLAG_RT_PROCESS);
        return pw_stream_connect (stream, PW_DIRECTION_OUTPUT, PW_ID_ANY, flags, &format, 1) >= 0 && pw_thread_loop_start (loop) >= 0;
    }

private:
    void process() noexcept // thread temps réel
    {
        auto* buffer = pw_stream_dequeue_buffer (stream);
        if (buffer == nullptr)
            return;
        auto& data = buffer->buffer->datas[0];
        constexpr auto kFrameBytes = (std::uint32_t) (2 * sizeof (float));
        if (auto* out = static_cast<float*> (data.data))
        {
            auto frames = data.maxsize / kFrameBytes;
            if (buffer->requested > 0)
                frames = (std::uint32_t) std::min<std::uint64_t> (frames, buffer->requested);
            const auto count = std::min<std::size_t> (frames * std::size_t { 2 }, stereo.size() - next);
            std::copy_n (stereo.begin() + (std::ptrdiff_t) next, count, out);
            std::fill (out + count, out + frames * std::size_t { 2 }, 0.0f); // puis le silence
            next += count;
            data.chunk->offset = 0;
            data.chunk->stride = (std::int32_t) kFrameBytes;
            data.chunk->size   = frames * kFrameBytes;
        }
        pw_stream_queue_buffer (stream, buffer);
    }

    const std::vector<float> stereo;
    const int rate;
    std::size_t next = 0;
    pw_thread_loop* loop = nullptr;
    pw_stream* stream = nullptr;
};
} // namespace

std::unique_ptr<SystemSound> SystemSound::play (std::vector<float> stereo, int sampleRate)
{
    if (stereo.empty() || sampleRate <= 0)
        return nullptr;
    auto sound = std::make_unique<PipeWireSound> (std::move (stereo), sampleRate);
    return sound->start() ? std::move (sound) : nullptr;
}
} // namespace c1202

#pragma GCC diagnostic pop
#endif
