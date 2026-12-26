// Choisir où chercher les plugins et les chaînes d'effets, lancer la recherche, la suivre et l'arrêter. La même barre sert
// dans la bibliothèque et dans les réglages : elle ne garde rien, tout vient de PluginScanner et des réglages.
#pragma once

#include "Theme.h"
#include "control/AppSettings.h"
#include "host/PluginHost.h"

namespace c1202::ui
{
class ScanPanel final : public juce::Component, public juce::FileDragAndDropTarget, private juce::ListBoxModel, private juce::Timer
{
public:
    static constexpr int kHeight = 132;

    ScanPanel (PluginHost&, AppSettings&);

    void start();
    bool cancel(); // faux si aucune analyse n'est en cours
    std::function<void()> onSettingsChanged, onStart;

    void resized() override;
    void paint (juce::Graphics&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    class FolderRow;
    int getNumRows() override { return (int) settings.pluginFolders.size(); }
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override {}
    juce::Component* refreshComponentForRow (int row, bool, juce::Component*) override;
    juce::String getNameForRow (int row) override { return utf8 (settings.pluginFolders[(size_t) row]); }
    void timerCallback() override;
    void chooseFolders();
    void addFolders (const juce::StringArray&);
    void removeFolder (int row);
    void foldersChanged();
    juce::String describe (const PluginScanner::Progress&) const;

    PluginHost& host;
    AppSettings& settings;

    juce::ListBox folders;
    juce::TextButton add { utf8 ("Ajouter un dossier...") }, scan;
    juce::ToggleButton everywhere { "Scanner tout le PC" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String figures, elapsed, current;
    double fraction = 0.0;
    size_t shownFolders = 0;
    bool running = false, started = false;
    juce::Rectangle<int> barArea, figuresArea, currentArea;
};
} // namespace c1202::ui
