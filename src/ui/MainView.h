#pragma once

#include "Backdrop.h"
#include "ChannelStrip.h"
#include "DiagnosticPanel.h"
#include "DjView.h"
#include "ChainPanel.h"
#include "EqPanel.h"
#include "LatencyPanel.h"
#include "LibraryPanel.h"
#include "MasterSection.h"
#include "MixerView.h"
#include "RackView.h"
#include "SettingsPanel.h"
#include "SideMixer.h"
#include "StudioView.h"
#include "UpdatePanel.h"

namespace c1202::ui
{
// Contenu de la fenêtre : barre d'outils, mixeur ou console, rack détaillé, barre d'état, assistant.
//
//   Mixeur         : une colonne par voie, retour et bus d'effets, chacune avec ses VST.
//   Console fidèle : les commandes de la console d'origine, rien d'autre.
//   Studio         : pistes, clips, enregistrement et mixage.
//   Platines DJ    : deux platines, leur table et l'explorateur de morceaux.
//
// À côté du studio et des platines, le mélangeur reste toujours affiché : il n'y a pas de commande pour
// le fermer. Changer de vue n'arrête rien de ce qui joue.
//
//   Rack détaillé  : panneau en option, ancré à droite ou dans sa propre fenêtre.
class MainView final : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    MainView (ConsoleController&, StudioController&, DjController&, PluginHost&, PluginWindows&, AppSettings&, HeadphoneLibrary&, Updater&, NowPlaying&, const juce::File& data, const juce::File& djRecordings);
    ~MainView() override;

    void resized() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override; // .reka, .rekafx et .rpp
    void fileDragEnter (const juce::StringArray&, int, int) override { setDropping (true); }
    void fileDragExit (const juce::StringArray&) override { setDropping (false); }
    void filesDropped (const juce::StringArray&, int, int) override;

    std::function<void()> onSettingsChanged;
    std::function<void()> onRestart; // une mise à jour est en place : à relancer
    // Rouvre les plugins absents ou écartés, en gardant leur état.
    void reloadPlugins();
    void openRack (RackId);
    void raiseRackWindow(); // le rack détaché passe devant la fenêtre principale
    void scanFinished();    // une analyse vient de se terminer, ou d'être interrompue

private:
    struct ConsoleSurface final : juce::Component // dessinée à taille fixe, puis mise à l'échelle
    {
        static constexpr int kHeight = 720;
        std::vector<std::unique_ptr<ChannelStrip>> strips;
        std::unique_ptr<MasterSection> master;
        void addAll();
        bool showColumns (const ShownColumns&); // vrai si sa taille a changé
        void resized() override;
        void paint (juce::Graphics&) override;
    };
    struct StatusBar final : juce::Component
    {
        explicit StatusBar (ConsoleController&);
        void paint (juce::Graphics&) override;
        void resized() override;
        void offerUpdate (const juce::String& version); // vide : rien à proposer
        void mouseUp (const juce::MouseEvent&) override { if (onClick) onClick(); }
        std::function<void()> onClick;
        ConsoleController& console;
        juce::TextButton updateButton;
    };
    class RackWindow;

    void timerCallback() override;
    void applyLayout(); // après un changement de vue ou de place du rack
    void show (MainMode);
    bool hasSideMixer() const { return settings.mode == MainMode::studio || settings.mode == MainMode::dj; }
    void showSceneMenu();
    void showSettingsMenu();
    void openSettings (std::optional<SettingsPanel::Page> = {});
    void openLibrary();
    void openRekaFile (const juce::File&, bool chosen = false); // scène, sauvegarde ou chaîne ; `chosen` : ouvrir une scène a déjà été demandé
    void loadChain (const juce::String& name, std::vector<RackChain>, bool replace);
    void addPlugin (SlotState, juce::Component& anchor);
    void setTheme (int);
    void applyColours(); // après un choix de couleur
    void showColumns();  // celles que ce moteur a
    void setDropping (bool);
    // Là où l'utilisateur regarde : la bibliothèque si elle est devant, sinon ici.
    void notify (Toasts::Kind, const juce::String& text, const juce::String& action = {}, std::function<void()> onAction = {});
    bool handleGlobalKey (const juce::KeyPress&); // dans toutes les fenêtres
    std::unique_ptr<juce::DocumentWindow> createWindow (const juce::String& title, std::unique_ptr<juce::DocumentWindow> MainView::* place, std::unique_ptr<juce::Component> content);
    void openTiming();
    void openEq (int bus); // kUnassigned : là où est le casque
    void openUpdate();
    void setOutputEq (int bus, AppSettings::OutputEq);
    void newScene();
    void openScene();
    void openSceneFrom (const juce::File&);
    void watchDropouts();
    void saveScene (bool chooseFile);
    void writeSceneTo (const juce::File&);

    ConsoleController& console;
    StudioController& studio;
    DjController& dj;
    PluginHost& host;
    AppSettings& settings;
    HeadphoneLibrary& headphones;
    Updater& updater;
    NowPlaying& music;

    Theme theme;
    Backdrop backdrop;
    MixerView mixer;
    ConsoleSurface surface;
    StudioView studioView;
    DjView djView;
    SideMixer sideMixer;
    RackView rack;
    StatusBar statusBar;
    DiagnosticPanel diagnostic;
    juce::Component toolbar;
    juce::TextButton sceneButton, libraryButton, settingsButton { utf8 ("Réglages  ▾") }, mixerButton { "Mixeur" }, consoleButton { utf8 ("Console fidèle") }, rackButton { utf8 ("Rack détaillé") };
    LedButton studioButton, djButton, panicButton;
    std::unique_ptr<RackWindow> rackWindow;
    std::unique_ptr<juce::DocumentWindow> settingsWindow, timingWindow, eqWindow, updateWindow, libraryWindow, chainWindow;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tooltips { this, 600 };
    Toasts toasts;
    juce::File sceneFile;
    bool wasConnected = false, skipConsole = false, announceScan = false, dropping = false;
};
} // namespace c1202::ui
