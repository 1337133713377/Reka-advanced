// La vidéo d'ouverture. Elle occupe la fenêtre pendant que la console, déjà en marche derrière, finit de
// s'installer. Un clic ou une touche la passe.
#pragma once

#include "Theme.h"
#include "core/media/MpegClip.h"
#include "routing/SystemSound.h"

#include <optional>

namespace c1202::ui
{
class IntroView final : public juce::Component, private juce::Timer
{
public:
    IntroView (const void* movie, std::size_t size);

    bool isPlayable() const { return clip.isValid(); }
    // Fin de la vidéo, ou passée ; la touche qui l'a passée, s'il y en a une. Appelé une fois, hors de tout
    // rappel de cette vue : elle peut y être détruite.
    std::function<void (std::optional<juce::KeyPress>)> onFinished;

    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override { finish(); }
    bool keyPressed (const juce::KeyPress&) override;

private:
    void timerCallback() override;
    void finish (std::optional<juce::KeyPress> = {});

    MpegClip clip;
    MpegClip::Sound track;
    juce::Image picture;
    std::unique_ptr<SystemSound> sound;
    double startMs = 0.0, elapsed = 0.0; // secondes
    bool started = false, done = false;
};
} // namespace c1202::ui
