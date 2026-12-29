#include "MusicPlayer.h"

namespace c1202::ui
{
namespace
{
constexpr int kPlaySize = 30, kSkipSize = 26;
constexpr juce::uint32 kConfirmMs = 1500; // au-delà, l'application n'a pas suivi : on montre son vrai état

// Deux croches : pas de pochette.
void drawNote (juce::Graphics& g, juce::Rectangle<float> area)
{
    const float size = std::min (area.getWidth(), area.getHeight()) * 0.42f, x = area.getCentreX() - size * 0.42f, y = area.getCentreY() - size * 0.5f;
    g.setColour (colour::dim.withAlpha (0.8f));
    g.fillEllipse (x - size * 0.12f, y + size * 0.78f, size * 0.32f, size * 0.24f);
    g.fillEllipse (x + size * 0.58f, y + size * 0.66f, size * 0.32f, size * 0.24f);
    juce::Path stems;
    stems.startNewSubPath (x + size * 0.17f, y + size * 0.9f);
    stems.lineTo (x + size * 0.17f, y + size * 0.16f);
    stems.lineTo (x + size * 0.87f, y + size * 0.04f);
    stems.lineTo (x + size * 0.87f, y + size * 0.78f);
    g.strokePath (stems, juce::PathStrokeType (std::max (1.5f, size * 0.07f), juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}
} // namespace

// Bouton rond : précédent, lecture ou pause, suivant.
class MusicPlayer::Button final : public juce::Button
{
public:
    enum class Kind { previous, play, next };
    Button (Kind k, const juce::String& description) : juce::Button (description), kind (k)
    {
        setTitle (description);
        setTooltip (description);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus (false); // la barre d'espace appartient au studio et aux platines
    }

    void setPlaying (bool on)
    {
        if (on == playing)
            return;
        playing = on;
        setTitle (on ? "Pause" : "Lecture");
        setTooltip (getTitle());
        repaint();
    }
    bool isPlaying() const noexcept { return playing; }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto area = getLocalBounds().toFloat().reduced (0.5f);
        const bool main = kind == Kind::play;
        auto fill = main && isEnabled() ? (juce::Colour) colour::accent : (juce::Colour) colour::button;
        if (isEnabled() && (over || down))
            fill = down ? fill.darker (0.2f) : fill.brighter (0.15f);
        g.setColour (fill);
        g.fillEllipse (area);
        g.setColour (colour::line);
        if (! main || ! isEnabled())
            g.drawEllipse (area, 1.0f);

        g.setColour (! isEnabled() ? colour::dim.withAlpha (0.5f) : main ? colour::readable (colour::accent, colour::ink) : (juce::Colour) colour::silkscreen);
        const auto c = area.getCentre();
        juce::Path symbol;
        if (main && playing)
        {
            symbol.addRoundedRectangle (c.x - 5.0f, c.y - 6.0f, 3.6f, 12.0f, 1.0f);
            symbol.addRoundedRectangle (c.x + 1.4f, c.y - 6.0f, 3.6f, 12.0f, 1.0f);
        }
        else if (main)
            symbol.addTriangle (c.x - 3.5f, c.y - 6.5f, c.x + 6.5f, c.y, c.x - 3.5f, c.y + 6.5f);
        else
        {
            const float way = kind == Kind::next ? 1.0f : -1.0f, tip = c.x + 3.0f * way;
            symbol.addTriangle (tip - 7.0f * way, c.y - 5.0f, tip, c.y, tip - 7.0f * way, c.y + 5.0f);
            symbol.addRoundedRectangle (way > 0.0f ? tip : tip - 2.0f, c.y - 5.0f, 2.0f, 10.0f, 0.8f);
        }
        g.fillPath (symbol);
    }

private:
    const Kind kind;
    bool playing = false;
};

MusicPlayer::MusicPlayer (NowPlaying& m)
    : music (m),
      previous (std::make_unique<Button> (Button::Kind::previous, utf8 ("Morceau précédent"))),
      play (std::make_unique<Button> (Button::Kind::play, "Lecture")),
      next (std::make_unique<Button> (Button::Kind::next, "Morceau suivant"))
{
    setTitle ("Lecteur de musique");
    previous->onClick = [this] { press (NowPlaying::Command::previous); };
    next->onClick     = [this] { press (NowPlaying::Command::next); };
    play->onClick     = [this]
    {
        play->setPlaying (! play->isPlaying());
        pressedAt = std::max<juce::uint32> (1, juce::Time::getMillisecondCounter());
        press (NowPlaying::Command::playPause);
    };
    for (auto* button : { previous.get(), play.get(), next.get() })
        addAndMakeVisible (button);
    showTrack();
}

MusicPlayer::~MusicPlayer() = default;

void MusicPlayer::press (NowPlaying::Command command) { music.send (command); }

void MusicPlayer::refresh()
{
    if (pressedAt != 0 && juce::Time::getMillisecondCounter() - pressedAt > kConfirmMs)
    {
        pressedAt = 0;
        play->setPlaying (track && track->playing);
    }
    const auto revision = music.revision();
    if (revision == seen)
        return;
    seen = revision;
    auto now = music.track();
    if ((now ? now->cover : nullptr) != (track ? track->cover : nullptr))
    {
        cover  = now && now->cover != nullptr ? juce::ImageFileFormat::loadFrom (now->cover->data(), now->cover->size()) : juce::Image();
        scaled = {};
    }
    track     = std::move (now);
    pressedAt = 0;
    showTrack();
}

void MusicPlayer::showTrack()
{
    play->setPlaying (track && track->playing);
    play->setEnabled (track && track->canPlayPause);
    previous->setEnabled (track && track->canPrevious);
    next->setEnabled (track && track->canNext);

    juce::StringArray lines;
    if (track)
    {
        lines.add (utf8 (track->title) + (track->artist.empty() ? juce::String() : utf8 (" — ") + utf8 (track->artist)));
        lines.add (utf8 (track->album));
        lines.add (track->app.empty() ? juce::String() : "Dans : " + utf8 (track->app));
        lines.removeEmptyStrings();
    }
    else
        lines.add (utf8 ("Lancez de la musique (Spotify, Deezer, navigateur...) : elle s'affiche ici."));
    setTooltip (lines.joinIntoString ("\n"));
    repaint();
}

void MusicPlayer::resized()
{
    auto area = getLocalBounds().reduced (kPadding);
    auto buttons = area.removeFromBottom (kPlaySize).withSizeKeepingCentre (kPlaySize + 2 * kSkipSize + 12, kPlaySize);
    previous->setBounds (buttons.removeFromLeft (kSkipSize).withSizeKeepingCentre (kSkipSize, kSkipSize));
    next->setBounds (buttons.removeFromRight (kSkipSize).withSizeKeepingCentre (kSkipSize, kSkipSize));
    play->setBounds (buttons.withSizeKeepingCentre (kPlaySize, kPlaySize));
    area.removeFromBottom (5);
    artistArea = area.removeFromBottom (15);
    titleArea  = area.removeFromBottom (17);
    area.removeFromBottom (3);
    const int side = std::min ({ area.getWidth(), area.getHeight(), kMaxCover });
    coverArea = area.withSizeKeepingCentre (side, side);
    scaled    = {};
}

void MusicPlayer::paint (juce::Graphics& g)
{
    const auto card = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (colour::panel (colour::section));
    g.fillRoundedRectangle (card, 8.0f);
    g.setColour (colour::line.withAlpha (0.5f));
    g.drawRoundedRectangle (card, 8.0f, 1.0f);

    const auto frame = coverArea.toFloat();
    if (cover.isValid() && ! coverArea.isEmpty())
    {
        // Réduite une fois pour toutes, au pixel près : c'est net, et la console se redessine sans la recalculer.
        const float density = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (const int side = juce::roundToInt ((float) coverArea.getWidth() * density); scaled.getWidth() != side)
        {
            const int cut = std::min (cover.getWidth(), cover.getHeight()); // une vignette de vidéo est recadrée au centre
            scaled = juce::Image (juce::Image::ARGB, side, side, true, juce::SoftwareImageType());
            juce::Graphics s (scaled);
            juce::Path round;
            round.addRoundedRectangle (scaled.getBounds().toFloat(), 7.0f * density);
            s.reduceClipRegion (round);
            s.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            s.drawImage (cover.getClippedImage (cover.getBounds().withSizeKeepingCentre (cut, cut)).rescaled (side, side, juce::Graphics::highResamplingQuality), scaled.getBounds().toFloat());
        }
        g.setOpacity (1.0f); // sinon l'image prend la transparence de la dernière couleur
        g.drawImage (scaled, frame);
    }
    else
    {
        g.setColour (colour::groove);
        g.fillRoundedRectangle (frame, 7.0f);
        drawNote (g, frame);
    }
    g.setColour (colour::line.withAlpha (0.6f));
    g.drawRoundedRectangle (frame.reduced (0.5f), 7.0f, 1.0f);

    g.setColour (track ? (juce::Colour) colour::silkscreen : (juce::Colour) colour::dim);
    g.setFont (font (13.0f, true));
    g.drawText (track ? utf8 (track->title) : juce::String ("Rien en lecture"), titleArea, juce::Justification::centred, true);
    if (track)
    {
        g.setColour (colour::dim);
        g.setFont (font (12.0f));
        g.drawText (utf8 (track->artist.empty() ? track->app : track->artist), artistArea, juce::Justification::centred, true);
    }
}
} // namespace c1202::ui
