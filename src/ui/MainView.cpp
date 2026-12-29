#include "MainView.h"

#include "host/RekaArchive.h"

namespace c1202::ui
{
namespace
{
constexpr int kToolbarHeight = 40, kStatusHeight = 26, kRackMinWidth = 380;
constexpr float kSideShare = 0.32f; // part de la largeur donnée au mélangeur latéral

// Fenêtre annexe, toujours devant la console. Sa croix se contente de prévenir.
struct ToolWindow final : juce::DocumentWindow
{
    // Pas de bouton pour la réduire : elle suit la console dans la barre des tâches.
    ToolWindow (const juce::String& title, const juce::Component& console, std::function<void()> closed)
        : juce::DocumentWindow (title, colour::chassis, juce::DocumentWindow::closeButton, false), onClose (std::move (closed))
    {
        setUsingNativeTitleBar (true);
        stayInFrontOf (console);
        addToDesktop();
        setThemeColour (*this, juce::ResizableWindow::backgroundColourId, colour::chassis);
    }
    void stayInFrontOf (const juce::Component& console)
    {
        if (console.getPeer() != nullptr) // pendant la vidéo d'ouverture, la console n'est encore dans aucune fenêtre
            setAssociatedComponent (console.getTopLevelComponent());
    }
    void closeButtonPressed() override { juce::MessageManager::callAsync (onClose); } // pas pendant son propre rappel
    void activeWindowStatusChanged() override // sous Linux, la fenêtre reçoit le clavier après son ouverture
    {
        juce::DocumentWindow::activeWindowStatusChanged();
        if (auto* content = getContentComponent(); content != nullptr && content->getWantsKeyboardFocus() && isActiveWindow() && hasKeyboardFocus (false))
            content->grabKeyboardFocus();
    }
    // Quand aucune commande n'a le focus, JUCE envoie les touches à la fenêtre : son contenu d'abord.
    bool keyPressed (const juce::KeyPress& key) override { return (getContentComponent() != nullptr && getContentComponent()->keyPressed (key)) || (onKey != nullptr && onKey (key)); }
    std::function<void()> onClose;
    std::function<bool (const juce::KeyPress&)> onKey; // raccourcis de la fenêtre principale
};

void showMessage (juce::Component& console, const juce::String& title, const juce::String& text)
{
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon).withTitle (title).withMessage (text).withButton ("OK", 0).withAssociatedComponent (&console), nullptr);
}

juce::File documentsFolder()
{
    const auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    return folder.isDirectory() ? folder : juce::File::getSpecialLocation (juce::File::userHomeDirectory);
}
} // namespace

class MainView::RackWindow final
{
public:
    RackWindow (RackView& rack, const juce::Component& console, std::function<void()> closed, std::function<bool (const juce::KeyPress&)> onKey)
        : window (utf8 ("Rack d'effets — REKA Advanced"), console, std::move (closed))
    {
        window.onKey = std::move (onKey);
        window.setContentNonOwned (&rack, false);
        window.setResizable (true, false);
        window.setResizeLimits (kRackMinWidth, 300, 1200, 2000);
        window.centreWithSize (460, 720);
        window.setVisible (true);
    }
    ~RackWindow() { window.clearContentComponent(); }
    void raise (const juce::Component& console)
    {
        window.stayInFrontOf (console);
        window.toFront (true);
    }

private:
    ToolWindow window;
};

// --- Surface de la console ------------------------------------------------------------------
void MainView::ConsoleSurface::addAll()
{
    for (auto& s : strips)
        addAndMakeVisible (*s);
    addAndMakeVisible (*master);
    setSize ((int) strips.size() * ChannelStrip::kWidth + MasterSection::kWidth, kHeight);
}

bool MainView::ConsoleSurface::showColumns (const ShownColumns& shown)
{
    int width = MasterSection::kWidth;
    for (size_t i = 0; i < strips.size(); ++i)
    {
        strips[i]->setVisible (shown[i]);
        width += shown[i] ? ChannelStrip::kWidth : 0;
    }
    master->showUsb (shown[(size_t) kUsbDestination]);
    if (width == getWidth())
        return false;
    setSize (width, kHeight);
    return true;
}

void MainView::ConsoleSurface::resized()
{
    auto area = getLocalBounds();
    for (auto& s : strips)
        if (s->isVisible())
            s->setBounds (area.removeFromLeft (ChannelStrip::kWidth));
    master->setBounds (area);
}

void MainView::ConsoleSurface::paint (juce::Graphics& g) { fillBack (g, colour::chassis); }

// --- Barre d'état ---------------------------------------------------------------------------
MainView::StatusBar::StatusBar (ConsoleController& c) : console (c)
{
    setTinted (updateButton, colour::confirm);
    addChildComponent (updateButton);
}

void MainView::StatusBar::resized() { updateButton.setBounds (getLocalBounds().removeFromRight (getWidth() > 1000 ? 210 : 110).reduced (4, 2)); }

void MainView::StatusBar::offerUpdate (const juce::String& version)
{
    updateButton.setVisible (version.isNotEmpty());
    updateButton.setButtonText (utf8 ("Mise à jour") + (getWidth() > 1000 ? " " + version : juce::String()));
}

void MainView::StatusBar::paint (juce::Graphics& g)
{
    g.fillAll (colour::panel (colour::groove));
    const auto& s = console.status();
    auto area = getLocalBounds().withRight (updateButton.isVisible() ? updateButton.getX() : getWidth()).reduced (10, 0);

    const auto tint = s.state == RouterState::running ? colour::ledGreen : s.state == RouterState::connectedNoAudio || s.state == RouterState::connecting ? colour::ledYellow : colour::ledRed;
    g.setColour (tint);
    g.fillEllipse (area.removeFromLeft (14).toFloat().withSizeKeepingCentre (9.0f, 9.0f));
    area.removeFromLeft (4);

    juce::String text = utf8 (s.engineName);
    if (! s.engineVersion.empty())
        text << " " << utf8 (s.engineVersion);
    if (s.state != RouterState::running)
        text << (text.isEmpty() ? "" : utf8 ("  ·  ")) << utf8 (s.message);

    juce::String figures;
    if (s.state == RouterState::running)
    {
        const auto delay = console.voiceDelay (console.state().master.mainBus);
        figures << juce::String (s.sampleRate / 1000.0, 1) << " kHz  /  " << s.blockSize << "  " << utf8 ("·  retour de la voix ") << formatMs (delay.totalMs())
                << (delay.effectsMs > 0.0 ? " (effets " + juce::String (delay.effectsMs, 1) + ")" : juce::String()) << utf8 ("  ·  CPU ")
                << juce::String (console.engine().cpuLoad() * 100.0f, 1) << utf8 (" %  ·  décrochages ") << juce::String (s.xruns);
    }
    g.setFont (font (12.5f));
    g.setColour (colour::readable (colour::groove, colour::silkscreen));
    g.drawText (figures, area.removeFromRight (540), juce::Justification::centredRight);
    g.setColour (colour::readable (colour::groove, colour::dim));
    if (! s.licenseNotice.empty() && getWidth() > 1100)
        text << utf8 ("  ·  ") << utf8 (s.licenseNotice);
    g.drawText (text, area, juce::Justification::centredLeft, true);
}

// --- Vue principale -------------------------------------------------------------------------
MainView::MainView (ConsoleController& c, StudioController& st, DjController& d, PluginHost& h, PluginWindows& w, AppSettings& s, HeadphoneLibrary& hl, Updater& u, NowPlaying& m, const juce::File& data, const juce::File& djRecordings)
    : console (c), studio (st), dj (d), host (h), settings (s), headphones (hl), updater (u), music (m), theme (themeFromId (s.theme), s.colours), backdrop (s.wallpaper, data), mixer (c, h, w, m), studioView (c, st, s), djView (c, d, djRecordings), sideMixer (c, st, d), rack (c, h, w),
      statusBar (c), diagnostic (c),
      studioButton ("STUDIO", utf8 ("Pistes, enregistrement et mixage. Le mélangeur reste sur le côté ; un second clic revient au mixeur."), colour::ledYellow),
      djButton ("PLATINES DJ", utf8 ("Deux platines pour mixer vos morceaux. Le mélangeur reste sur le côté ; un second clic revient au mixeur."), colour::deckB),
      panicButton ("COUPER TOUT", utf8 ("Urgence (F12) : coupe toutes les sorties. Un second clic remet chaque sortie comme avant."), colour::ledRed)
{
    // Toutes les fenêtres (plugins exclus) partagent le même style.
    juce::LookAndFeel::setDefaultLookAndFeel (&theme);

    for (int i = 0; i < spec::kNumChannels; ++i)
    {
        surface.strips.push_back (std::make_unique<ChannelStrip> (console, i));
        surface.strips.back()->onOpenRack = [this] (RackId id) { openRack (id); };
    }
    surface.master = std::make_unique<MasterSection> (console);
    surface.master->onOpenRack = [this] (RackId id) { openRack (id); };
    surface.addAll();
    mixer.onOpenRack       = [this] (RackId id) { openRack (id); };
    mixer.onReloadPlugins  = [this] { reloadPlugins(); };
    mixer.onOpenTiming     = [this] { openTiming(); };
    mixer.onOpenEq         = [this] (int bus) { openEq (bus); };
    mixer.onToggleEq       = [this] (int bus)
    {
        auto eq  = settings.outputEq[(size_t) bus];
        eq.eq.on = ! eq.eq.on;
        setOutputEq (bus, std::move (eq));
    };
    for (size_t b = 0; b < settings.outputEq.size(); ++b)
        console.setOutputEq ((int) b, settings.outputEq[b].eq);
    console.setSoundProtected (! settings.rekaCore);
    console.setKeepsOutputsClean (settings.cleanOutputs);

    backdrop.onChoice = [this] { if (onSettingsChanged) onSettingsChanged(); };
    backdrop.onChange = [this]
    {
        repaint();
        if (auto* panel = settingsWindow != nullptr ? dynamic_cast<SettingsPanel*> (settingsWindow->getContentComponent()) : nullptr)
            panel->backdropChanged();
    };
    sceneButton.onClick     = [this] { showSceneMenu(); };
    settingsButton.onClick  = [this] { showSettingsMenu(); };
    libraryButton.onClick   = [this] { openLibrary(); };
    libraryButton.setTitle (utf8 ("Bibliothèque"));
    libraryButton.setTooltip (utf8 ("Vos plugins VST et vos chaînes d'effets .reka, à chercher et à charger (Ctrl+L)"));
    mixerButton.onClick     = [this] { show (MainMode::mixer); };
    consoleButton.onClick   = [this] { show (MainMode::console); };
    studioButton.onEdit     = [this] (bool on) { show (on ? MainMode::studio : MainMode::mixer); };
    djButton.onEdit         = [this] (bool on) { show (on ? MainMode::dj : MainMode::mixer); };
    setTinted (panicButton, colour::danger);
    panicButton.onEdit      = [this] (bool on) { console.setPanic (on); };
    studioView.onSettingsChanged = [this] { if (onSettingsChanged) onSettingsChanged(); };
    rackButton.setTooltip (utf8 ("Chaîne par chaîne : ordre, parallèle, dry/wet, CPU et latence"));
    rackButton.onClick      = [this] { settings.rackShown = ! settings.rackShown; applyLayout(); };
    rack.onToggleDetached   = [this] { settings.rackDetached = ! settings.rackDetached; applyLayout(); };
    rack.onReloadPlugins    = [this] { reloadPlugins(); };
    statusBar.onClick       = [this] { diagnostic.setDismissable (console.status().isConnected()); diagnostic.setVisible (true); };
    statusBar.updateButton.onClick = [this] { openUpdate(); };
    djView.onOpenTiming     = [this] { openTiming(); };
    diagnostic.onOpenTiming = [this] { openTiming(); };
    statusBar.setMouseCursor (juce::MouseCursor::PointingHandCursor);

    for (auto* child : std::initializer_list<juce::Component*> { &sceneButton, &libraryButton, &settingsButton, &mixerButton, &consoleButton, &studioButton, &djButton, &panicButton, &rackButton })
        toolbar.addAndMakeVisible (child);
    for (auto* child : std::initializer_list<juce::Component*> { &toolbar, &mixer, &surface, &statusBar })
        addAndMakeVisible (child);
    for (auto* child : std::initializer_list<juce::Component*> { &studioView, &djView, &sideMixer })
        addChildComponent (child);
    addChildComponent (rack);
    addChildComponent (diagnostic);
    addChildComponent (toasts);
    setWantsKeyboardFocus (true);
    setOpaque (true); // l'image ou la couleur de fond couvre tout : inutile de peindre la fenêtre dessous

    applyColours(); // les colonnes qui ont leurs propres couleurs
    showColumns();
    const bool small = settings.mode == MainMode::console;
    setSize (small ? 1010 : 1640, small ? 780 : 900);
    applyLayout();
}

MainView::~MainView()
{
    rackWindow.reset();
    settingsWindow.reset();
    timingWindow.reset();
    eqWindow.reset();
    updateWindow.reset();
    chainWindow.reset();
    libraryWindow.reset();
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

void MainView::timerCallback()
{
    // Le studio et les platines avancent toujours, même cachés. Formes d'onde à 60 images par seconde,
    // console à 30 : interroger Voicemeeter plus souvent ne servirait à rien.
    studio.pump();
    dj.pump();
    if (settings.mode == MainMode::studio)
        studioView.refresh();
    else if (settings.mode == MainMode::dj)
        djView.refresh();
    skipConsole = hasSideMixer() && ! skipConsole;
    if (skipConsole)
        return;

    console.pump();
    watchDropouts();
    showColumns();
    if (hasSideMixer())
        sideMixer.refresh();
    else if (settings.mode == MainMode::console)
    {
        for (auto& s : surface.strips)
            s->refresh();
        surface.master->refresh();
    }
    else
        mixer.refresh();
    if (rack.isShowing())
        rack.refresh();
    const auto update = updater.status().update;
    statusBar.offerUpdate (update && update->build != settings.skippedBuild ? utf8 (update->describe()) : juce::String());
    statusBar.repaint();
    panicButton.setCurrent (console.isPanic());
    panicButton.setButtonText (console.isPanic() ? utf8 ("REMETTRE LE SON") : juce::String ("COUPER TOUT"));

    const auto title = utf8 (console.state().sceneName) + utf8 ("  ▾");
    if (sceneButton.getButtonText() != title)
        sceneButton.setButtonText (title);

    // Le moteur de routage est un prérequis : l'assistant couvre la console jusqu'à la connexion.
    const bool connected = console.status().isConnected();
    if (! connected && ! diagnostic.isVisible())
    {
        diagnostic.setDismissable (false);
        diagnostic.setVisible (true);
    }
    else if (connected && ! wasConnected)
        diagnostic.setVisible (false);
    wasConnected = connected;
}

void MainView::showColumns()
{
    const auto shown = columnsToShow (console, studio, dj);
    mixer.showColumns (shown);
    sideMixer.showColumns (shown);
    if (surface.showColumns (shown) && settings.mode == MainMode::console)
        resized();
}

// Le son décroche plusieurs fois de suite : la console y remédie elle-même, et le dit.
void MainView::watchDropouts()
{
    for (const int b : console.takeLoweredOutputs())
        notify (Toasts::Kind::warning, juce::String (kBusNames[(size_t) b]) + utf8 (" était trop fort et crépitait : baissé à ") + formatDb (console.state().buses[(size_t) b].gainDb)
                                           + utf8 (" dB. Trop bas maintenant ? Montez le volume du casque ou des enceintes."));
    using Help = ConsoleController::SoundHelp;
    switch (console.watchSound (juce::Time::getMillisecondCounterHiRes() / 1000.0))
    {
        case Help::none:
            return;
        case Help::lengthened:
            return notify (Toasts::Kind::success, utf8 ("Le son décrochait : les tampons viennent d'être rallongés, rien à faire. Le son s'est coupé un instant."));
        case Help::offered:
            return notify (Toasts::Kind::warning, utf8 ("Le son décroche. Des tampons plus longs l'évitent, contre quelques millisecondes de retard. Le son sera coupé un instant."), "Stabiliser",
                           [safe = SafePointer (this)] { if (safe != nullptr) safe->console.steadySound(); });
        case Help::exhausted:
            return notify (Toasts::Kind::warning, utf8 ("Le son décroche encore, alors que les tampons sont au plus long. La cause est du côté de la carte son ou de Windows."), "Diagnostic",
                           [safe = SafePointer (this)] { if (safe != nullptr) safe->statusBar.onClick(); });
    }
}

void MainView::show (MainMode mode)
{
    settings.mode = mode;
    applyLayout();
    grabKeyboardFocus(); // les raccourcis de la nouvelle vue répondent tout de suite
}

void MainView::applyLayout()
{
    const auto mode = settings.mode;
    mixer.setVisible (mode == MainMode::mixer);
    mixer.setPlayerWanted (settings.musicPlayer);
    music.setWatching (settings.musicPlayer && mode == MainMode::mixer);
    surface.setVisible (mode == MainMode::console);
    studioView.setVisible (mode == MainMode::studio);
    djView.setVisible (mode == MainMode::dj);
    sideMixer.setVisible (hasSideMixer());
    panicButton.setVisible (! hasSideMixer()); // sinon, il est en haut du mélangeur latéral
    mixerButton.setToggleState (mode == MainMode::mixer, juce::dontSendNotification);
    consoleButton.setToggleState (mode == MainMode::console, juce::dontSendNotification);
    studioButton.setCurrent (mode == MainMode::studio);
    djButton.setCurrent (mode == MainMode::dj);
    startTimerHz (hasSideMixer() ? 60 : 30);
    rackButton.setToggleState (settings.rackShown, juce::dontSendNotification);

    rackWindow.reset();
    rack.setDetached (settings.rackDetached);
    rack.setVisible (settings.rackShown);
    if (settings.rackShown && settings.rackDetached)
        rackWindow = std::make_unique<RackWindow> (rack, *this,
                                                   [safe = SafePointer (this)]
                                                   {
                                                       if (safe == nullptr)
                                                           return;
                                                       safe->settings.rackShown = false;
                                                       safe->applyLayout();
                                                   },
                                                   [this] (const juce::KeyPress& key) { return keyPressed (key); });
    else if (settings.rackShown)
    {
        addAndMakeVisible (rack);
        diagnostic.toFront (false);
    }
    resized();
    if (onSettingsChanged)
        onSettingsChanged();
}

void MainView::openRack (RackId id)
{
    if (! settings.rackShown)
    {
        settings.rackShown = true;
        applyLayout();
    }
    rack.show (id);
    raiseRackWindow();
}

void MainView::raiseRackWindow()
{
    if (rackWindow != nullptr)
        rackWindow->raise (*this);
}

void MainView::resized()
{
    // Barres agrandies comme le reste sur un très grand écran.
    auto area = getLocalBounds();
    const float barScale = std::max (1.0f, std::min ((float) getWidth() / (float) MixerView::kNominalWidth, (float) getHeight() / 900.0f));
    const auto placeBar = [barScale] (juce::Component& bar, juce::Rectangle<int> place)
    {
        bar.setTransform (juce::AffineTransform::scale (barScale).translated (place.getPosition()));
        bar.setBounds (0, 0, juce::roundToInt (std::ceil ((float) place.getWidth() / barScale)), juce::roundToInt ((float) place.getHeight() / barScale));
    };
    placeBar (toolbar, area.removeFromTop (juce::roundToInt (kToolbarHeight * barScale)));
    const auto statusArea = area.removeFromBottom (juce::roundToInt (kStatusHeight * barScale));
    placeBar (statusBar, statusArea);
    auto bar = toolbar.getLocalBounds().reduced (8, 6);
    // Dans une fenêtre étroite, les boutons se resserrent mais aucun ne disparaît, surtout pas l'urgence.
    const bool tight = bar.getWidth() < 1180;
    sceneButton.setBounds (bar.removeFromLeft (tight ? juce::jlimit (80, 220, bar.getWidth() - 663) : 220));
    bar.removeFromLeft (6);
    libraryButton.setButtonText (tight ? juce::String ("VST") : utf8 ("Bibliothèque"));
    libraryButton.setBounds (bar.removeFromLeft (tight ? 46 : 110));
    bar.removeFromLeft (4);
    settingsButton.setBounds (bar.removeFromLeft (tight ? 92 : 110));
    rackButton.setBounds (bar.removeFromRight (tight ? 86 : 110));
    bar.removeFromRight (tight ? 4 : 12);
    djButton.setBounds (bar.removeFromRight (tight ? 92 : 124));
    bar.removeFromRight (3);
    studioButton.setBounds (bar.removeFromRight (tight ? 68 : 100));
    bar.removeFromRight (tight ? 4 : 12);
    consoleButton.setBounds (bar.removeFromRight (tight ? 92 : 116));
    mixerButton.setBounds (bar.removeFromRight (tight ? 62 : 84));
    panicButton.setBounds (bar.removeFromRight (tight ? 98 : 140).reduced (tight ? 2 : 10, 0));
    diagnostic.setBounds (getLocalBounds().withBottom (statusArea.getY()));
    toasts.setBounds (diagnostic.getBounds());

    const bool docked = settings.rackShown && ! settings.rackDetached;
    const auto fit = [&area] (int width, int height) { return std::min ((float) area.getWidth() / (float) width, (float) area.getHeight() / (float) height); };
    const auto dockRack = [&] (float scale)
    {
        const auto space = area.removeFromRight (juce::roundToInt ((float) kRackMinWidth * scale));
        rack.setTransform (juce::AffineTransform::scale (scale).translated (space.getPosition()));
        rack.setBounds (0, 0, kRackMinWidth, juce::roundToInt ((float) space.getHeight() / scale));
    };
    if (! docked)
        rack.setTransform ({});

    if (hasSideMixer())
    {
        // Le mélangeur d'abord : il a toujours sa place, la vue prend le reste.
        juce::Component& view = settings.mode == MainMode::studio ? (juce::Component&) studioView : djView;
        const int minWidth    = settings.mode == MainMode::studio ? StudioView::kMinWidth : DjView::kMinWidth;
        const int minHeight   = settings.mode == MainMode::studio ? StudioView::kMinHeight : DjView::kMinHeight;
        const int extra       = docked ? kRackMinWidth : 0;
        const float large     = fit (MixerView::kNominalWidth + extra, MixerView::kNominalHeight);
        const float scale     = std::max (0.3f, large > 1.0f ? large : std::min (1.0f, fit (minWidth + SideMixer::kMinWidth + extra, minHeight)));
        const auto place = [scale] (juce::Component& c, juce::Rectangle<int> space)
        {
            c.setTransform (juce::AffineTransform::scale (scale).translated (space.getPosition()));
            c.setBounds (0, 0, juce::roundToInt (std::ceil ((float) space.getWidth() / scale)), juce::roundToInt (std::ceil ((float) space.getHeight() / scale)));
        };
        const float room = (float) area.getWidth() / scale - (float) extra;
        const float side = juce::jlimit ((float) SideMixer::kMinWidth, (float) SideMixer::kFullWidth, std::min (room * kSideShare, room - (float) minWidth));
        place (sideMixer, area.removeFromRight (juce::roundToInt (side * scale)));
        if (docked)
            dockRack (scale);
        place (view, area);
        return;
    }

    if (settings.mode == MainMode::console)
    {
        // La console garde ses proportions, centrée dans la place disponible.
        if (docked)
            dockRack (std::max (1.0f, fit (surface.getWidth() + kRackMinWidth, surface.getHeight())));
        const float scale = fit (surface.getWidth(), surface.getHeight());
        const float x = ((float) area.getWidth() - (float) surface.getWidth() * scale) * 0.5f, y = ((float) area.getHeight() - (float) surface.getHeight() * scale) * 0.5f;
        if (scale > 0.0f)
            surface.setTransform (juce::AffineTransform::scale (scale).translated ((float) area.getX() + x, (float) area.getY() + y));
        return;
    }

    // Le mixeur, lui, se redessine : colonnes plus larges, listes d'effets et faders plus longs. Il
    // n'est agrandi que sur un très grand écran, et réduit que si la hauteur manque.
    const float large = fit (MixerView::kNominalWidth + (docked ? kRackMinWidth : 0), MixerView::kNominalHeight);
    const float scale = std::max (0.3f, large > 1.0f ? large : std::min (1.0f, (float) area.getHeight() / (float) MixerView::kMinHeight));
    if (docked)
        dockRack (std::max (1.0f, scale));
    mixer.setTransform (juce::AffineTransform::scale (scale).translated (area.getPosition()));
    mixer.setBounds (0, 0, juce::roundToInt (std::ceil ((float) area.getWidth() / scale)), juce::roundToInt (std::ceil ((float) area.getHeight() / scale)));
}

void MainView::paint (juce::Graphics& g)
{
    if (! backdrop.paint (g, getLocalBounds()))
        g.fillAll (colour::chassis.darker (0.25f));
}

bool MainView::keyPressed (const juce::KeyPress& key)
{
    using juce::KeyPress;
    using juce::ModifierKeys;
    if (handleGlobalKey (key))
        return true;
    if (settings.mode == MainMode::studio && studioView.handleKey (key))
        return true;
    if (settings.mode == MainMode::dj && djView.handleKey (key))
        return true;
    if (key == KeyPress ('o', ModifierKeys::commandModifier, 0)) openScene();
    else if (key == KeyPress ('n', ModifierKeys::commandModifier, 0)) newScene();
    else if (key == KeyPress ('s', ModifierKeys::commandModifier, 0)) saveScene (false);
    else if (key == KeyPress ('s', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0)) saveScene (true);
    else return false;
    return true;
}

bool MainView::handleGlobalKey (const juce::KeyPress& key)
{
    if (key.isKeyCode (juce::KeyPress::F12Key)) console.setPanic (! console.isPanic());
    else if (key == juce::KeyPress ('l', juce::ModifierKeys::commandModifier, 0)) openLibrary();
    else if (key == juce::KeyPress (',', juce::ModifierKeys::commandModifier, 0)) openSettings();
    else return false;
    return true;
}

void MainView::notify (Toasts::Kind kind, const juce::String& text, const juce::String& action, std::function<void()> onAction)
{
    auto& place = libraryWindow != nullptr && libraryWindow->isActiveWindow() ? static_cast<LibraryPanel*> (libraryWindow->getContentComponent())->toasts : toasts;
    place.show (kind, text, action, std::move (onAction));
}

// --- Scènes ---------------------------------------------------------------------------------
void MainView::showSceneMenu()
{
    juce::PopupMenu menu;
    menu.addItem (utf8 ("Nouvelle scène"), [this] { newScene(); });
    menu.addItem ("Ouvrir...   Ctrl+O", [this] { openScene(); });
    menu.addSeparator();
    menu.addItem ("Enregistrer   Ctrl+S", [this] { saveScene (false); });
    menu.addItem ("Enregistrer sous...   Ctrl+Maj+S", [this] { saveScene (true); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (sceneButton));
}

void MainView::newScene()
{
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon).withTitle (utf8 ("Nouvelle scène"))
                                      .withMessage (utf8 ("Remettre tous les réglages à zéro ? Les changements non enregistrés seront perdus."))
                                      .withButton (utf8 ("Remettre à zéro"), 1).withButton ("Annuler", 0).withAssociatedComponent (this),
                                  [safe = SafePointer (this)] (int result)
                                  {
                                      if (safe == nullptr || result != 1)
                                          return;
                                      safe->sceneFile = juce::File();
                                      safe->toasts.dismissAll();
                                      safe->console.loadScene (ConsoleState::makeDefault());
                                  });
}

void MainView::openScene()
{
    chooser = std::make_unique<juce::FileChooser> (utf8 ("Ouvrir une scène ou un projet REAPER"), sceneFile != juce::File() ? sceneFile : documentsFolder(), "*.reka;*.rekafx;*.rpp;*.json"); // .json : scènes des premières versions
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c)
    {
        const auto file = c.getResult();
        if (file == juce::File())
            return;
        if (LibraryPanel::isChainFile (file.getFullPathName()))
            openRekaFile (file, true); // peut aussi venir de REKA ou de REAPER
        else
            openSceneFrom (file);
    });
}

void MainView::openSceneFrom (const juce::File& file)
{
    juce::MouseCursor::showWaitCursor();
    const auto loaded = loadSceneFile (file);
    if (loaded)
    {
        sceneFile = file;
        toasts.dismissAll(); // « Annuler » viserait l'ancienne scène
        console.loadScene (*loaded.state);
    }
    juce::MouseCursor::hideWaitCursor();
    if (! loaded)
        return showMessage (*this, utf8 ("Scène illisible"), file.getFileName() + "\n\n" + utf8 (loaded.error));
    notify (Toasts::Kind::success, utf8 ("Scène « ") + file.getFileNameWithoutExtension() + utf8 (" » ouverte."));
}

void MainView::saveScene (bool chooseFile)
{
    // Une scène ouverte depuis un ancien .json s'enregistre en .reka à côté de lui, sans y toucher.
    auto file = sceneFile == juce::File() || sceneFile.hasFileExtension ("reka") ? sceneFile : sceneFile.withFileExtension ("reka");
    if (! chooseFile && file != juce::File() && (file == sceneFile || ! file.exists()))
        return writeSceneTo (file);
    if (file == juce::File())
        file = documentsFolder().getChildFile (utf8 ("Scène.reka"));
    chooser = std::make_unique<juce::FileChooser> (utf8 ("Enregistrer la scène"), file, "*.reka");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& c)
                          {
                              const auto chosen = c.getResult();
                              if (chosen == juce::File())
                                  return;
                              const auto target = chosen.hasFileExtension ("reka") ? chosen : chosen.getSiblingFile (chosen.getFileName() + ".reka"); // « Live 2.1 » garde son nom
                              if (target == chosen || ! target.exists())
                                  return writeSceneTo (target);
                              // Sans l'extension, le sélecteur n'a pas pu prévenir.
                              juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon).withTitle (utf8 ("Ce fichier existe déjà"))
                                                                .withMessage (target.getFileName() + "\n\n" + utf8 ("Voulez-vous le remplacer ?")).withButton ("Remplacer", 1).withButton ("Annuler", 0).withAssociatedComponent (this),
                                                            [safe = SafePointer (this), target] (int result) { if (safe != nullptr && result == 1) safe->writeSceneTo (target); });
                          });
}

void MainView::writeSceneTo (const juce::File& file)
{
    auto scene = console.captureScene();
    scene.sceneName = file.getFileNameWithoutExtension().toStdString();
    if (const auto problem = saveSceneFile (file, scene, REKA_ADVANCED_VERSION); problem.isNotEmpty())
        return showMessage (*this, "Enregistrement impossible", problem);
    console.edit ([&] (ConsoleState& s) { s.sceneName = scene.sceneName; });
    sceneFile = file;
    notify (Toasts::Kind::success, utf8 ("Scène « ") + utf8 (scene.sceneName) + utf8 (" » enregistrée dans ") + file.getFileName() + ".");
}

// --- Réglages -------------------------------------------------------------------------------
void MainView::showSettingsMenu()
{
    juce::PopupMenu menu;
    menu.addItem (utf8 ("Périphériques..."), [this] { openSettings (SettingsPanel::Page::devices); });
    menu.addItem ("Plugins et analyse...", [this] { openSettings (SettingsPanel::Page::plugins); });
    menu.addItem (utf8 ("Apparence et thèmes..."), [this] { openSettings (SettingsPanel::Page::appearance); });
    menu.addItem ("Couleurs...", [this] { openSettings (SettingsPanel::Page::colours); });
    menu.addSeparator();
    menu.addItem (utf8 ("Retour de la voix et délais..."), [this] { openTiming(); });
    menu.addItem ("Correction du casque...", [this] { openEq (kUnassigned); });
    menu.addItem ("Recharger les plugins", [this] { reloadPlugins(); });
    menu.addSeparator();
    const bool pdc = console.state().latencyCompensation;
    menu.addItem ("Compensation de latence (PDC)", console.isSoundProtected(), pdc && console.isSoundProtected(), [this, pdc] { console.edit ([&] (ConsoleState& s) { s.latencyCompensation = ! pdc; }); });
    menu.addSeparator();
    menu.addItem ("Baisser une sortie trop forte", true, settings.cleanOutputs, [this]
    {
        settings.cleanOutputs = ! settings.cleanOutputs;
        console.setKeepsOutputsClean (settings.cleanOutputs);
        if (onSettingsChanged)
            onSettingsChanged();
    });
    menu.addItem ("Diagnostic du moteur audio...", [this] { statusBar.onClick(); });
    menu.addSeparator();
    menu.addItem ("Lecteur de musique, sous le logo", music.isAvailable(), settings.musicPlayer, [this]
    {
        settings.musicPlayer = ! settings.musicPlayer;
        applyLayout();
        if (onSettingsChanged)
            onSettingsChanged();
    });
    menu.addItem (utf8 ("Vidéo au démarrage"), true, settings.intro, [this]
    {
        settings.intro = ! settings.intro;
        if (onSettingsChanged)
            onSettingsChanged();
    });
    menu.addItem (utf8 ("Rechercher une mise à jour..."), [this] { updater.check(); openUpdate(); });
    menu.addItem (utf8 ("À propos et licence..."), [this] { openSettings (SettingsPanel::Page::about); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (settingsButton));
}

std::unique_ptr<juce::DocumentWindow> MainView::createWindow (const juce::String& title, std::unique_ptr<juce::DocumentWindow> MainView::* place, std::unique_ptr<juce::Component> content)
{
    auto window = std::make_unique<ToolWindow> (title + utf8 (" — REKA Advanced"), *this, [safe = SafePointer (this), place] { if (safe != nullptr) (safe->*place).reset(); });
    window->onKey = [this] (const juce::KeyPress& key) { return handleGlobalKey (key); };
    window->setContentOwned (content.release(), true);
    auto size = window->getBounds();
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds())) // tient dans l'écran, même petit
        size = size.withSize (std::min (size.getWidth(), (int) display->userBounds.getWidth()), std::min (size.getHeight(), (int) display->userBounds.getHeight() - 30));
    window->centreAroundComponent (this, size.getWidth(), size.getHeight());
    return window;
}

void MainView::openSettings (std::optional<SettingsPanel::Page> page)
{
    if (settingsWindow == nullptr)
    {
        const auto& build = updater.build();
        auto panel = std::make_unique<SettingsPanel> (console, host, settings, backdrop, "Version " + utf8 (build.build > 0 ? build.describe() : build.version + ", compilée à la main"), [this] (int t) { setTheme (t); }, [this] { applyColours(); });
        panel->onChange      = [this] { if (onSettingsChanged) onSettingsChanged(); };
        panel->onOpenLibrary = [this] { openLibrary(); };
        panel->onScanStarted = [this] { announceScan = true; };
        settingsWindow = createWindow (utf8 ("Réglages"), &MainView::settingsWindow, std::move (panel));
        settingsWindow->setResizable (true, false);
        settingsWindow->setResizeLimits (700, 520, 1400, 1200);
    }
    if (page)
        static_cast<SettingsPanel*> (settingsWindow->getContentComponent())->show (*page);
    settingsWindow->setVisible (true);
    settingsWindow->toFront (true);
}

void MainView::setTheme (int wanted)
{
    settings.theme = themes()[(size_t) wanted].id;
    settings.colours.tint.reset(); // un thème a sa propre teinte ; les couleurs choisies une à une restent
    applyColours();
    if (onSettingsChanged)
        onSettingsChanged();
}

void MainView::applyColours()
{
    theme.apply (themeFromId (settings.theme), settings.colours, { this, &rack }); // pendant la vidéo d'ouverture, ou fermé, l'un comme l'autre n'est dans aucune fenêtre
    backdrop.themeChanged();
}

// --- Bibliothèque ---------------------------------------------------------------------------
void MainView::openLibrary()
{
    if (libraryWindow == nullptr)
    {
        auto panel = std::make_unique<LibraryPanel> (host, settings);
        panel->onSettingsChanged = [this] { if (onSettingsChanged) onSettingsChanged(); };
        panel->onScanStarted     = [this] { announceScan = true; };
        panel->onOpenChain       = [this] (const juce::File& file) { openRekaFile (file); };
        panel->onAddPlugin       = [this] (SlotState slot, juce::Component& anchor) { addPlugin (std::move (slot), anchor); };
        libraryWindow = createWindow (utf8 ("Bibliothèque"), &MainView::libraryWindow, std::move (panel));
        libraryWindow->setResizable (true, false);
        libraryWindow->setResizeLimits (860, 480, 4000, 3000);
    }
    libraryWindow->setVisible (true);
    libraryWindow->toFront (true);
    libraryWindow->getContentComponent()->grabKeyboardFocus();
}

void MainView::scanFinished()
{
    if (! std::exchange (announceScan, false)) // celle du démarrage reste discrète
        return;
    const auto p = host.scanner().progress();
    if (p.cancelled)
        return notify (Toasts::Kind::info, utf8 ("Analyse interrompue. Ce qui a été trouvé est gardé."));
    juce::String text = utf8 ("Analyse terminée : ") + juce::String (p.walk.found) + utf8 (p.walk.found < 2 ? " élément trouvé" : " éléments trouvés");
    if (p.added > 0)
        text << ", " << p.added << (p.added < 2 ? " nouveau" : " nouveaux");
    if (p.failed > 0)
        text << ", " << p.failed << (p.failed < 2 ? " inutilisable" : " inutilisables");
    const bool shown = libraryWindow != nullptr;
    notify (p.failed > 0 ? Toasts::Kind::warning : Toasts::Kind::success, text + ".", shown ? juce::String() : juce::String ("Voir"), [safe = SafePointer (this)] { if (safe != nullptr) safe->openLibrary(); });
}

void MainView::addPlugin (SlotState slot, juce::Component& anchor)
{
    RackView::rackMenu (console, {}, [this, slot = std::move (slot)] (RackId id)
    {
        const auto name = utf8 (slot.plugin.name);
        juce::MouseCursor::showWaitCursor(); // un gros plugin peut mettre plusieurs secondes à s'ouvrir
        console.addSlot (id, slot);
        juce::MouseCursor::hideWaitCursor();
        const auto added = console.slots (id).back();
        const auto where = name + utf8 (" ajouté : ") + RackView::describe (id) + ".";
        if (! added.problem.empty())
            return notify (Toasts::Kind::warning, where + " " + utf8 (added.problem));
        notify (Toasts::Kind::success, where, "Annuler", [safe = SafePointer (this), id, added]
        {
            if (safe == nullptr)
                return;
            const auto slots = safe->console.slots (id);
            for (size_t i = 0; i < slots.size(); ++i)
                if (slots[i].id == added.id)
                    return safe->console.removeSlot (id, i);
        });
    }).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (anchor));
}

void MainView::openRekaFile (const juce::File& file, bool chosen)
{
    juce::MouseCursor::showWaitCursor();
    auto loaded = loadRekaFile (file);
    juce::MouseCursor::hideWaitCursor();
    if (! loaded)
        return notify (Toasts::Kind::error, file.getFileName() + " : " + utf8 (loaded.error));
    if (loaded.document->isScene)
    {
        if (chosen)
            return openSceneFrom (file);
        return juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon).withTitle (utf8 ("Ouvrir la scène « ") + file.getFileNameWithoutExtension() + utf8 (" » ?"))
                                                 .withMessage (utf8 ("Elle remplace tous les réglages de la console. Les changements non enregistrés seront perdus."))
                                                 .withButton ("Ouvrir", 1).withButton ("Annuler", 0).withAssociatedComponent (this),
                                             [safe = SafePointer (this), file] (int result) { if (safe != nullptr && result == 1) safe->openSceneFrom (file); });
    }
    if (loaded.document->numEffects() == 0)
        return notify (Toasts::Kind::warning, file.getFileName() + (loaded.document->isProject ? " : aucun VST dans ce projet." : " : aucun effet dans ce fichier."));
    const bool isProject = loaded.document->isProject;
    auto panel = std::make_unique<ChainPanel> (console, host, file, std::move (*loaded.document));
    const auto close = [safe = SafePointer (this)] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->chainWindow.reset(); }); }; // pas pendant le clic de son bouton
    panel->onCancel = close;
    panel->onLoad   = [this, close, name = file.getFileName()] (std::vector<RackChain> chains, bool replace)
    {
        close();
        loadChain (name, std::move (chains), replace);
    };
    chainWindow = createWindow (utf8 (isProject ? "Répartir les VST d'un projet REAPER" : "Charger une chaîne d'effets"), &MainView::chainWindow, std::move (panel));
    chainWindow->setVisible (true);
    chainWindow->toFront (true);
    chainWindow->getContentComponent()->grabKeyboardFocus();
}

void MainView::loadChain (const juce::String& name, std::vector<RackChain> chains, bool replace)
{
    const auto first = chains.front().first;
    juce::MouseCursor::showWaitCursor();
    auto before = loadChains (console, std::move (chains), replace);
    juce::MouseCursor::hideWaitCursor();

    int faulty = 0;
    for (const auto& [id, state] : before)
        for (const auto& slot : console.slots (id))
            faulty += slot.problem.empty() ? 0 : 1;
    auto text = name + utf8 (" est chargé.");
    if (faulty > 0)
        text << " " << faulty << utf8 (faulty == 1 ? " effet n'a pas pu s'ouvrir : le rack détaillé dit pourquoi." : " effets n'ont pas pu s'ouvrir : le rack détaillé dit pourquoi.");
    if (settings.rackShown)
        rack.show (first); // on voit ce qui vient d'arriver
    if (libraryWindow != nullptr)
        libraryWindow->toFront (true);
    notify (faulty > 0 ? Toasts::Kind::warning : Toasts::Kind::success, text, "Annuler", [safe = SafePointer (this), before = std::move (before)]
    {
        if (safe == nullptr)
            return;
        restoreRacks (safe->console, before);
        safe->notify (Toasts::Kind::info, utf8 ("Les effets d'avant sont revenus."));
    });
}

bool MainView::isInterestedInFileDrag (const juce::StringArray& files) { return std::any_of (files.begin(), files.end(), LibraryPanel::isChainFile); }

void MainView::filesDropped (const juce::StringArray& files, int, int)
{
    setDropping (false);
    if (const auto it = std::find_if (files.begin(), files.end(), LibraryPanel::isChainFile); it != files.end())
        openRekaFile (juce::File (*it));
}

void MainView::setDropping (bool on)
{
    dropping = on;
    repaint();
}

void MainView::paintOverChildren (juce::Graphics& g)
{
    if (! dropping)
        return;
    g.fillAll (colour::scrim.withAlpha (0.6f));
    g.setColour (colour::accent);
    g.drawRect (getLocalBounds().reduced (8), 3);
    const auto box = getLocalBounds().withSizeKeepingCentre (420, 60);
    g.setColour (colour::section);
    g.fillRoundedRectangle (box.toFloat(), 6.0f);
    g.setColour (colour::silkscreen);
    g.setFont (font (17.0f, true));
    g.drawText (utf8 ("Déposez pour ouvrir ce fichier"), box, juce::Justification::centred);
}

void MainView::openTiming()
{
    if (timingWindow == nullptr)
    {
        timingWindow = std::make_unique<ToolWindow> (utf8 ("Retour de la voix et délais — REKA Advanced"), *this, [safe = SafePointer (this)] { if (safe != nullptr) safe->timingWindow.reset(); });
        timingWindow->setContentOwned (new LatencyPanel (console, [this]
                                       {
                                           settings.devices = console.backend().deviceAssignments(); // un choix enregistré garde son nouveau pilote
                                           settings.rekaCore = ! console.isSoundProtected();
                                           host.setRekaHost (settings.rekaCore);
                                           if (onSettingsChanged)
                                               onSettingsChanged();
                                       }), true);
        timingWindow->centreWithSize (timingWindow->getWidth(), timingWindow->getHeight());
    }
    timingWindow->setVisible (true);
    timingWindow->toFront (true);
}

void MainView::openEq (int bus)
{
    if (eqWindow == nullptr)
    {
        eqWindow = std::make_unique<ToolWindow> (utf8 ("Correction du casque — REKA Advanced"), *this, [safe = SafePointer (this)] { if (safe != nullptr) safe->eqWindow.reset(); });
        eqWindow->setContentOwned (new EqPanel (console, settings, headphones, [this] (int b, AppSettings::OutputEq eq) { setOutputEq (b, std::move (eq)); }), true);
        eqWindow->centreWithSize (eqWindow->getWidth(), eqWindow->getHeight());
    }
    if (bus == kUnassigned)
    {
        const int phones = console.state().master.monitorBus;
        bus = phones != kUnassigned && phones < kNumHardwareBuses ? phones : (int) A1;
    }
    static_cast<EqPanel*> (eqWindow->getContentComponent())->show (bus);
    eqWindow->setVisible (true);
    eqWindow->toFront (true);
}

void MainView::openUpdate()
{
    if (updateWindow == nullptr)
    {
        const auto close = [safe = SafePointer (this)] { if (safe != nullptr) safe->updateWindow.reset(); };
        auto panel = std::make_unique<UpdatePanel> (updater);
        panel->onClose   = [close] { juce::MessageManager::callAsync (close); }; // pas pendant le clic de son bouton
        panel->onSkip    = [this, close] (int build)
        {
            settings.skippedBuild = build;
            if (onSettingsChanged)
                onSettingsChanged();
            juce::MessageManager::callAsync (close);
        };
        panel->onRestart = [this] { if (onRestart) onRestart(); };
        updateWindow = std::make_unique<ToolWindow> (utf8 ("Mise à jour — REKA Advanced"), *this, close);
        updateWindow->setContentOwned (panel.release(), true);
        updateWindow->centreWithSize (updateWindow->getWidth(), updateWindow->getHeight());
    }
    updateWindow->setVisible (true);
    updateWindow->toFront (true);
}

void MainView::setOutputEq (int bus, AppSettings::OutputEq eq)
{
    console.setOutputEq (bus, eq.eq);
    settings.outputEq[(size_t) bus] = std::move (eq);
    if (onSettingsChanged)
        onSettingsChanged();
}

void MainView::reloadPlugins()
{
    host.setLoadingEnabled (true);
    console.loadScene (console.captureScene(), true);
}
} // namespace c1202::ui
