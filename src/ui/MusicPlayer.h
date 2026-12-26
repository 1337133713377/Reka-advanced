// Le lecteur du mixeur, comme dans REKA : la pochette du morceau en cours, son titre, son artiste, et trois boutons qui
// commandent l'application qui joue.
#pragma once

#include "Theme.h"
#include "nowplaying/NowPlaying.h"

namespace c1202::ui
{
class MusicPlayer final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit MusicPlayer (NowPlaying&);
    ~MusicPlayer() override;

    void refresh(); // à appeler souvent : ne coûte rien tant que le morceau ne change pas
    void resized() override;
    void paint (juce::Graphics&) override;

    // Hauteurs pour une largeur donnée : la pochette entière, ou la plus petite encore lisible.
    static int fullHeight (int width) { return kText + std::min (kMaxCover, width - 2 * kPadding); }
    static constexpr int kMinHeight = 118;

private:
    class Button;
    static constexpr int kPadding = 6, kText = 82, kMaxCover = 96; // kText : tout sauf la pochette
    void press (NowPlaying::Command);
    void showTrack();

    NowPlaying& music;
    std::unique_ptr<Button> previous, play, next;
    juce::Rectangle<int> coverArea, titleArea, artistArea;
    std::optional<PlayingTrack> track;
    juce::Image cover, scaled; // `scaled` : à la taille et à la finesse de l'écran
    std::uint32_t seen = 0;
    juce::uint32 pressedAt = 0; // le bouton répond avant l'application ; 0 : rien en attente
};
} // namespace c1202::ui
