#include "DemoPlayer.h"

#include <juce_graphics/juce_graphics.h>

#include <array>

namespace c1202
{
namespace
{
struct Song
{
    const char *title, *artist, *album;
    juce::uint32 from, to;
};
constexpr std::array<Song, 3> kSongs { { { "Néons de minuit", "Les Ondes", "Nuit blanche", 0xff3b82f6, 0xffa66bff },
                                         { "Ligne de basse", "Studio 206", "Sessions", 0xffff4fb8, 0xffff9a1f },
                                         { "Retour au calme", "Regrettable", "REKA", 0xff00b8d4, 0xff00c776 } } };

class DemoPlayer final : public INowPlayingSource
{
public:
    bool open() override { return true; }

    std::optional<PlayingTrack> read() override
    {
        const auto& song = kSongs[index];
        PlayingTrack track;
        track.title   = song.title;
        track.artist  = song.artist;
        track.album   = song.album;
        track.app     = "Spotify";
        track.playing = playing;
        return track;
    }

    // Un disque sur un dégradé, en PNG comme une vraie pochette.
    std::string readCover() override
    {
        const auto& song = kSongs[index];
        juce::Image image (juce::Image::RGB, 300, 300, false, juce::SoftwareImageType());
        {
            juce::Graphics g (image);
            g.setGradientFill ({ juce::Colour (song.from), 0.0f, 0.0f, juce::Colour (song.to), 300.0f, 300.0f, false });
            g.fillAll();
            for (const auto& [size, colour] : { std::pair { 210.0f, 0xdd101218u }, { 80.0f, (unsigned) song.to }, { 14.0f, 0xff101218u } })
            {
                g.setColour (juce::Colour (colour));
                g.fillEllipse (juce::Rectangle<float> (size, size).withCentre ({ 150.0f, 150.0f }));
            }
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            for (float size = 100.0f; size < 205.0f; size += 18.0f)
                g.drawEllipse (juce::Rectangle<float> (size, size).withCentre ({ 150.0f, 150.0f }), 1.5f);
        }
        juce::MemoryOutputStream out;
        juce::PNGImageFormat().writeImageToStream (image, out);
        return { static_cast<const char*> (out.getData()), out.getDataSize() };
    }

    void send (Command command) override
    {
        if (command == Command::playPause)
            playing = ! playing;
        else
            index = (index + (command == Command::next ? 1 : kSongs.size() - 1)) % kSongs.size();
    }

private:
    std::size_t index = 0;
    bool playing = true;
};
} // namespace

std::unique_ptr<INowPlayingSource> createDemoPlayer() { return std::make_unique<DemoPlayer>(); }
} // namespace c1202
