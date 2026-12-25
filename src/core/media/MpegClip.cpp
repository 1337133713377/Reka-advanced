#include "MpegClip.h"

#include <pl_mpeg.h>

namespace c1202
{
struct MpegClip::Decoder
{
    // Il ne fait que lire `data`, mais son interface en C ne le dit pas.
    Decoder (const void* data, std::size_t size) : plm (plm_create_with_memory (const_cast<std::uint8_t*> (static_cast<const std::uint8_t*> (data)), size, 0)) {}
    ~Decoder() { plm_destroy (plm); }
    Decoder (const Decoder&) = delete;
    Decoder& operator= (const Decoder&) = delete;

    plm_t* const plm;
    plm_frame_t* frame = nullptr; // l'image courante, qui lui appartient
};

MpegClip::MpegClip (const void* data, std::size_t size) : source (data), sourceSize (size), movie (std::make_unique<Decoder> (data, size))
{
    auto* plm = movie->plm;
    if (! plm_has_headers (plm) || plm_get_num_video_streams (plm) == 0)
        return;
    plm_set_audio_enabled (plm, 0);
    frameWidth  = plm_get_width (plm);
    frameHeight = plm_get_height (plm);
    rate        = plm_get_framerate (plm);
    length      = plm_get_duration (plm);
}

MpegClip::~MpegClip() = default;

MpegClip::Sound MpegClip::decodeSound() const
{
    Sound sound;
    const Decoder track (source, sourceSize);
    if (! plm_has_headers (track.plm) || plm_get_num_audio_streams (track.plm) == 0)
        return sound;
    plm_set_video_enabled (track.plm, 0);
    sound.sampleRate = plm_get_samplerate (track.plm);
    while (const auto* part = plm_decode_audio (track.plm))
        sound.stereo.insert (sound.stereo.end(), part->interleaved, part->interleaved + part->count * 2);
    return sound;
}

bool MpegClip::advanceTo (double time)
{
    bool changed = false;
    // Une image prédite dépend des précédentes : en cas de retard, on les décode toutes, sans les montrer.
    while (isValid() && ! finished && (double) shown <= time * rate)
    {
        if (auto* next = plm_decode_video (movie->plm))
        {
            movie->frame = next;
            changed      = true;
            ++shown;
        }
        else
            finished = true;
    }
    return changed;
}

void MpegClip::copyFrame (std::uint8_t* destination, int bytesPerLine, int bytesPerPixel) const
{
    if (movie->frame != nullptr)
        (bytesPerPixel == 4 ? plm_frame_to_bgra : plm_frame_to_bgr) (movie->frame, destination, bytesPerLine);
}
} // namespace c1202
