#include "IntroView.h"

namespace c1202::ui
{
namespace
{
constexpr double kFadeSeconds = 0.5; // vers la couleur de la console
constexpr double kHintFrom = 1.0, kHintTo = 5.0;
} // namespace

IntroView::IntroView (const void* movie, std::size_t size) : clip (movie, size)
{
    setOpaque (true);
    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    if (! isPlayable())
        return;
    track   = clip.decodeSound();
    picture = juce::Image (juce::Image::RGB, clip.width(), clip.height(), true);
    startTimerHz (60);
}

void IntroView::timerCallback()
{
    if (! isShowing())
        return;
    if (! started)
    {
        started = true;
        grabKeyboardFocus();
        sound   = SystemSound::play (std::move (track.stereo), track.sampleRate);
        startMs = juce::Time::getMillisecondCounterHiRes();
    }
    // L'horloge commande, pas le nombre d'images : si un plugin se charge longuement, on saute au bon endroit.
    elapsed = (juce::Time::getMillisecondCounterHiRes() - startMs) / 1000.0;
    if (clip.advanceTo (elapsed))
    {
        juce::Image::BitmapData pixels (picture, juce::Image::BitmapData::writeOnly);
        clip.copyFrame (pixels.data, pixels.lineStride, pixels.pixelStride);
        repaint();
    }
    if (clip.isFinished() || elapsed >= clip.seconds())
        finish();
}

void IntroView::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black);
    if (! started)
        return;
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
    g.drawImage (picture, getLocalBounds().toFloat(), juce::RectanglePlacement::centred);

    if (elapsed > kHintFrom && elapsed < kHintTo)
    {
        g.setFont (font (13.0f));
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawText (utf8 ("Cliquez ou appuyez sur une touche pour passer"), getLocalBounds().reduced (18, 12), juce::Justification::bottomRight);
    }
    if (const double left = clip.seconds() - elapsed; left < kFadeSeconds)
        g.fillAll (colour::chassis.withAlpha ((float) juce::jlimit (0.0, 1.0, 1.0 - left / kFadeSeconds)));
}

bool IntroView::keyPressed (const juce::KeyPress& key)
{
    finish (key);
    return true;
}

void IntroView::finish (std::optional<juce::KeyPress> key)
{
    if (std::exchange (done, true))
        return;
    stopTimer();
    sound.reset();
    juce::MessageManager::callAsync ([safe = SafePointer (this), key] { if (safe != nullptr && safe->onFinished) safe->onFinished (key); });
}
} // namespace c1202::ui
