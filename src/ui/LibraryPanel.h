// La bibliothèque : tout ce que l'analyse a trouvé, plugins VST2 et VST3, sauvegardes .reka, chaînes .rekafx et projets
// REAPER .rpp, avec une recherche immédiate. Double-clic ou Entrée : un plugin rejoint une voie, une chaîne s'ouvre pour être chargée.
#pragma once

#include "ScanPanel.h"
#include "Toasts.h"
#include "control/LibraryIndex.h"

namespace c1202::ui
{
class LibraryPanel final : public juce::Component, public juce::FileDragAndDropTarget, private juce::TableListBoxModel, private juce::KeyListener, private juce::Timer
{
public:
    LibraryPanel (PluginHost&, AppSettings&);
    ~LibraryPanel() override;

    std::function<void()> onSettingsChanged, onScanStarted;
    std::function<void (const juce::File&)> onOpenChain; // .reka, .rekafx ou .rpp
    std::function<void (SlotState, juce::Component& anchor)> onAddPlugin;

    void resized() override;
    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { searchBox.grabKeyboardFocus(); } // on tape sa recherche tout de suite
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

    static bool isChainFile (const juce::String& path) { return path.endsWithIgnoreCase (".reka") || path.endsWithIgnoreCase (".rekafx") || path.endsWithIgnoreCase (".rpp"); }

    Toasts toasts;

private:
    enum Column { nameColumn = 1, kindColumn, makerColumn, dateColumn, folderColumn };

    void reload();       // le catalogue a changé
    void search (bool typing = false); // la recherche a changé
    void showDetails();
    void showEmptyState();
    void activate (int row);
    void chooseFile();
    void clearFilters();
    const LibraryItem* selected() const;
    const LibraryItem* itemAt (int row) const { return juce::isPositiveAndBelow (row, (int) shown.size()) ? &index.items()[(size_t) shown[(size_t) row]] : nullptr; }

    int getNumRows() override { return (int) shown.size(); }
    void paintRowBackground (juce::Graphics&, int row, int w, int h, bool selected) override;
    void paintCell (juce::Graphics&, int row, int column, int w, int h, bool selected) override;
    juce::String getCellTooltip (int row, int column) override;
    void cellDoubleClicked (int row, int, const juce::MouseEvent&) override { activate (row); }
    void cellClicked (int row, int, const juce::MouseEvent&) override;
    void selectedRowsChanged (int) override { showDetails(); }
    void returnKeyPressed (int row) override { activate (row); }
    void sortOrderChanged (int column, bool forwards) override;
    using juce::Component::keyPressed;
    bool keyPressed (const juce::KeyPress&, juce::Component*) override; // dans la recherche : les flèches vont à la liste
    void timerCallback() override;

    PluginHost& host;
    AppSettings& settings;
    LibraryIndex index;
    LibraryQuery query;
    std::vector<int> shown;
    std::uint32_t seenRevision = 0;
    bool loaded = false;
    std::vector<std::string> shownFolders;

    ScanPanel scan;
    juce::TextEditor searchBox;
    std::array<juce::TextButton, scan::kNumKinds> kinds;
    juce::ComboBox folderBox;
    juce::TextButton openFile { utf8 ("Ouvrir un fichier...") }, clear { "Effacer les filtres" };
    juce::TableListBox table { {}, this };
    juce::Label empty, detailName, detailNote;
    juce::TextEditor details;
    juce::TextButton load, reveal { "Ouvrir le dossier" }, retry { utf8 ("Réessayer") };
    juce::Rectangle<int> footerArea, detailArea;
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace c1202::ui
