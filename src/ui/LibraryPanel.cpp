#include "LibraryPanel.h"

#include <cstring>

namespace c1202::ui
{
namespace
{
constexpr int kDetailWidth = 290, kGap = 8, kFooter = 24;
constexpr std::array<const char*, scan::kNumKinds> kKindHelp {
    "Plugins VST3", "Plugins VST2", "Sauvegardes de REKA : les effets de toutes ses entrées", "Chaînes d'effets partagées par REKA", "Projets REAPER : les VST de toutes leurs pistes"
};

juce::String dateText (std::int64_t modified, const char* format) { return modified > 0 ? juce::Time (modified).formatted (utf8 (format)) : juce::String(); }

const colour::Role& kindColour (scan::FileKind kind)
{
    switch (kind)
    {
        case scan::FileKind::vst3:   return colour::ledBlue;
        case scan::FileKind::vst2:   return colour::tintUsb;
        case scan::FileKind::reka:   return colour::tintMaster;
        case scan::FileKind::rpp:    return colour::ledGreen;
        case scan::FileKind::rekafx: break;
    }
    return colour::tintFx;
}
} // namespace

LibraryPanel::LibraryPanel (PluginHost& h, AppSettings& s) : host (h), settings (s), scan (h, s)
{
    scan.onSettingsChanged = [this] { if (onSettingsChanged) onSettingsChanged(); };
    scan.onStart           = [this] { if (onScanStarted) onScanStarted(); };

    searchBox.setTextToShowWhenEmpty (utf8 ("Rechercher par nom, éditeur, dossier ou effet contenu...   Ctrl+F"), colour::dim);
    searchBox.setFont (font (15.0f));
    searchBox.setTitle (utf8 ("Rechercher dans la bibliothèque"));
    searchBox.setIndents (8, 6);
    searchBox.onTextChange = [this] { query.text = searchBox.getText().toStdString(); search (true); };
    searchBox.onReturnKey  = [this] { activate (table.getSelectedRow()); };
    searchBox.onEscapeKey  = [this] { searchBox.setText ({}); };
    searchBox.addKeyListener (this);
    for (size_t k = 0; k < kinds.size(); ++k)
    {
        kinds[k].setClickingTogglesState (true);
        kinds[k].setToggleState (true, juce::dontSendNotification);
        kinds[k].setTooltip (utf8 (kKindHelp[k]) + utf8 (" : montrer ou cacher"));
        setThemeColour (kinds[k], juce::TextButton::buttonOnColourId, kindColour ((scan::FileKind) k));
        kinds[k].onClick = [this, k] { query.kinds[k] = kinds[k].getToggleState(); search(); };
        addAndMakeVisible (kinds[k]);
    }
    folderBox.setTitle ("Dossier");
    folderBox.setTooltip (utf8 ("Ne montrer que ce dossier et ses sous-dossiers"));
    folderBox.onChange = [this]
    {
        const auto at = (size_t) std::max (0, folderBox.getSelectedId() - 2);
        query.folder = folderBox.getSelectedId() >= 2 && at < shownFolders.size() ? shownFolders[at] : std::string();
        search();
    };
    openFile.setTooltip (utf8 ("Charger un .reka, un .rekafx ou un projet REAPER (.rpp) rangé n'importe où (Ctrl+O). Il peut aussi être déposé dans la fenêtre."));
    openFile.onClick = [this] { chooseFile(); };
    clear.onClick    = [this] { clearFilters(); };

    auto& header = table.getHeader();
    const int columnFlags = juce::TableHeaderComponent::defaultFlags & ~juce::TableHeaderComponent::draggable;
    header.addColumn ("Nom", nameColumn, 230, 120, -1, columnFlags);
    header.addColumn ("Type", kindColumn, 70, 60, 100, columnFlags);
    header.addColumn (utf8 ("Éditeur"), makerColumn, 130, 60, -1, columnFlags);
    header.addColumn (utf8 ("Modifié"), dateColumn, 86, 80, 130, columnFlags);
    header.addColumn ("Dossier", folderColumn, 220, 80, -1, columnFlags);
    header.setSortColumnId (nameColumn, true);
    header.setStretchToFitActive (true);
    table.setRowHeight (26);
    table.setHeaderHeight (24);
    table.setTitle (utf8 ("Plugins et chaînes trouvés"));
    table.setOutlineThickness (1);
    setThemeColour (table, juce::ListBox::outlineColourId, colour::line);

    empty.setFont (font (14.0f));
    empty.setJustificationType (juce::Justification::centred);
    empty.setInterceptsMouseClicks (false, false);
    empty.setMinimumHorizontalScale (1.0f);
    setThemeColour (empty, juce::Label::textColourId, colour::dim);
    detailName.setFont (font (17.0f, true));
    detailName.setJustificationType (juce::Justification::topLeft);
    detailName.setMinimumHorizontalScale (0.75f);
    detailNote.setFont (font (12.5f));
    detailNote.setJustificationType (juce::Justification::topLeft);
    setThemeColour (detailNote, juce::Label::textColourId, colour::warnText);
    details.setMultiLine (true);
    details.setReadOnly (true);
    details.setCaretVisible (false);
    details.setFont (font (13.0f));
    details.setTitle (utf8 ("Détails"));
    setThemeColour (details, juce::TextEditor::backgroundColourId, colour::section);
    setThemeColour (details, juce::TextEditor::outlineColourId, colour::section);
    setTinted (load, colour::confirm);
    load.onClick   = [this] { activate (table.getSelectedRow()); };
    reveal.onClick = [this] { if (const auto* item = selected()) juce::File (utf8 (item->path)).revealToUser(); };
    retry.setTooltip (utf8 ("Vérifier à nouveau les fichiers inutilisables ou bloqués"));
    retry.onClick  = [this] { host.catalog().unblockAll(); scan.start(); };

    for (auto* child : std::initializer_list<juce::Component*> { &scan, &searchBox, &folderBox, &openFile, &table, &detailName, &detailNote, &details, &load, &reveal })
        addAndMakeVisible (child);
    addChildComponent (empty);
    addChildComponent (clear);
    addChildComponent (retry);
    addChildComponent (toasts);
    setWantsKeyboardFocus (true);
    setSize (1040, 700);
    reload();
    startTimerHz (8);
}

LibraryPanel::~LibraryPanel() { searchBox.removeKeyListener (this); }

// --- Contenu --------------------------------------------------------------------------------
void LibraryPanel::timerCallback()
{
    if (host.libraryRevision() != seenRevision)
        reload();
    const bool blocked = ! host.catalog().blocked().empty();
    if (blocked != retry.isVisible())
        retry.setVisible (blocked);
    retry.setEnabled (! host.scanner().progress().running);
    if (empty.isVisible())
        showEmptyState();
}

void LibraryPanel::reload()
{
    // La sélection suit l'élément, pas la ligne.
    const auto* before = selected();
    const auto key = [] (const LibraryItem& i) { return i.path + "\n" + i.id; };
    const auto kept = before != nullptr ? key (*before) : std::string();
    const auto keptPath = before != nullptr ? before->path : std::string();

    seenRevision = host.libraryRevision();
    index.assign (host.library());
    if (auto folders = index.folders(); ! loaded || folders != shownFolders)
    {
        shownFolders = std::move (folders);
        folderBox.clear (juce::dontSendNotification);
        folderBox.addItem ("Tous les dossiers", 1);
        int chosen = 1;
        for (size_t i = 0; i < shownFolders.size(); ++i)
        {
            folderBox.addItem (utf8 (shownFolders[i]), (int) i + 2);
            if (shownFolders[i] == query.folder)
                chosen = (int) i + 2;
        }
        if (chosen == 1)
            query.folder.clear();
        folderBox.setSelectedId (chosen, juce::dontSendNotification);
    }
    loaded = true;
    search();
    int row = -1;
    for (int r = 0; r < getNumRows() && ! kept.empty(); ++r)
        if (key (*itemAt (r)) == kept || (row < 0 && itemAt (r)->path == keptPath)) // un plugin vérifié change d'identifiant
            row = r;
    row >= 0 ? table.selectRow (row, true) : table.deselectAllRows();
    showDetails();
}

void LibraryPanel::search (bool typing)
{
    const auto* before = selected();
    const auto chosen = before != nullptr ? (int) (before - index.items().data()) : -1;
    shown = index.find (query);
    const auto counts = index.counts (query);
    for (size_t k = 0; k < kinds.size(); ++k)
        kinds[k].setButtonText (juce::String (kindName ((scan::FileKind) k)) + "  " + juce::String (counts[k]));
    table.updateContent();
    if (typing && ! query.text.empty() && ! shown.empty())
        table.selectRow (0); // Entrée charge aussitôt le premier résultat
    else if (const auto at = std::ranges::find (shown, chosen); at != shown.end())
        table.selectRow ((int) (at - shown.begin()));
    else
        table.deselectAllRows();
    showEmptyState();
    table.repaint();
    showDetails();
    repaint();
}

void LibraryPanel::showEmptyState()
{
    const bool nothing = index.items().empty();
    empty.setVisible (shown.empty());
    clear.setVisible (shown.empty() && ! nothing);
    empty.setText (nothing ? utf8 (host.scanner().progress().running ? "Recherche en cours : les premiers résultats vont apparaître ici."
                                                                     : "Aucun plugin ni chaîne d'effets connu pour l'instant.\nChoisissez des dossiers, ou laissez vide pour parcourir tout le PC, puis cliquez sur ANALYSER.")
                           : query.text.empty() ? utf8 ("Rien dans cette sélection.") : utf8 ("Rien ne correspond à « ") + utf8 (query.text) + utf8 (" »."),
                   juce::dontSendNotification);
}

const LibraryItem* LibraryPanel::selected() const { return itemAt (table.getSelectedRow()); }

void LibraryPanel::showDetails()
{
    const auto* item = selected();
    for (auto* c : std::initializer_list<juce::Component*> { &detailName, &detailNote, &details, &load, &reveal })
        c->setVisible (item != nullptr);
    repaint (detailArea);
    if (item == nullptr)
        return;
    using Status = LibraryItem::Status;
    detailName.setText (utf8 (item->name), juce::dontSendNotification);
    detailNote.setText (utf8 (item->note), juce::dontSendNotification);

    juce::StringArray lines;
    const auto line = [&lines] (const char* label, const juce::String& text) { if (text.isNotEmpty()) lines.add (utf8 (label) + " : " + text); };
    line ("Type", item->scene ? utf8 ("Scène REKA Advanced (.reka)") : item->kind == scan::FileKind::reka ? "Sauvegarde REKA (.reka)" : item->kind == scan::FileKind::rekafx ? utf8 ("Chaîne d'effets (.rekafx)") : item->kind == scan::FileKind::rpp ? "Projet REAPER (.rpp)" : juce::String (kindName (item->kind)));
    line ("Éditeur", utf8 (item->maker));
    line ("Version", utf8 (item->version));
    line ("Modifié le", dateText (item->modified, "%d/%m/%Y à %H:%M"));
    line ("Fichier", utf8 (item->path));
    if (item->isChain())
    {
        if (const auto& entries = host.chains().entries(); entries.contains (utf8 (item->path)))
        {
            const auto& doc = entries.at (utf8 (item->path)).document;
            line ("Enregistré par", doc.version.empty() ? juce::String() : (doc.isScene ? "REKA Advanced " : "REKA ") + utf8 (doc.version));
            lines.add ({});
            for (const auto& strip : doc.strips)
            {
                if (strip.effects.empty())
                    continue;
                lines.add (doc.isBackup ? utf8 (strip.name) + (strip.enabled ? juce::String() : utf8 (doc.isProject ? "  (effets coupés)" : "  (chaîne coupée)")) : utf8 ("Effets, dans l'ordre"));
                for (const auto& e : strip.effects)
                    lines.add (utf8 ("   • ") + utf8 (e.label()) + (e.alias.empty() ? juce::String() : "  (" + utf8 (e.name) + ")") + utf8 (e.enabled ? "" : "  — contourné"));
            }
            if (item->contents.empty() && entries.at (utf8 (item->path)).problem.isEmpty())
                lines.add (utf8 (doc.isScene ? "Toute la console, sans aucun VST." : doc.isProject ? "Aucun VST dans ce projet." : "Aucun effet dans ce fichier."));
        }
    }
    if (const auto text = lines.joinIntoString ("\n"); details.getText() != text)
        details.setText (text, false);

    load.setButtonText (item->scene ? utf8 ("Ouvrir la scène...") : item->isChain() ? utf8 (item->kind == scan::FileKind::rpp ? "Répartir sur les voies..." : "Charger la chaîne...") : utf8 ("Ajouter à une voie  ▾"));
    load.setEnabled (item->status == Status::ready && (item->scene || ! item->isChain() || ! item->contents.empty()));
    resized();
}

void LibraryPanel::activate (int row)
{
    const auto* item = itemAt (row);
    if (item == nullptr)
        return;
    table.selectRow (row);
    if (! load.isEnabled())
        return toasts.show (Toasts::Kind::warning, utf8 (item->name) + " : " + utf8 (item->note.empty() ? "aucun effet à charger." : item->note));
    if (item->isChain())
    {
        if (onOpenChain)
            onOpenChain (juce::File (utf8 (item->path)));
        return;
    }
    for (const auto& plugin : host.catalog().plugins())
        if (plugin.createIdentifierString().toStdString() == item->id && onAddPlugin)
            return onAddPlugin (PluginHost::slotFor (plugin), load);
}

void LibraryPanel::chooseFile()
{
    chooser = std::make_unique<juce::FileChooser> (utf8 ("Ouvrir une scène, une chaîne d'effets ou un projet REAPER"), juce::File(), "*.reka;*.rekafx;*.rpp");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c)
    {
        if (c.getResult() != juce::File() && onOpenChain)
            onOpenChain (c.getResult());
    });
}

void LibraryPanel::clearFilters()
{
    query.kinds.fill (true);
    for (auto& k : kinds)
        k.setToggleState (true, juce::dontSendNotification);
    query.folder.clear();
    folderBox.setSelectedId (1, juce::dontSendNotification);
    query.text.clear();
    searchBox.setText ({}, false);
    search();
}

bool LibraryPanel::isInterestedInFileDrag (const juce::StringArray& files) { return std::any_of (files.begin(), files.end(), isChainFile); }
void LibraryPanel::filesDropped (const juce::StringArray& files, int, int)
{
    if (const auto it = std::find_if (files.begin(), files.end(), isChainFile); it != files.end() && onOpenChain)
        onOpenChain (juce::File (*it));
}

// --- Tableau --------------------------------------------------------------------------------
void LibraryPanel::sortOrderChanged (int column, bool forwards)
{
    using Sort = LibraryQuery::Sort;
    query.sort = column == kindColumn ? Sort::kind : column == makerColumn ? Sort::maker : column == dateColumn ? Sort::modified : column == folderColumn ? Sort::folder : Sort::name;
    query.descending = ! forwards;
    search();
}

void LibraryPanel::cellClicked (int row, int, const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu() || itemAt (row) == nullptr)
        return;
    juce::PopupMenu menu;
    menu.addItem (load.getButtonText().upToFirstOccurrenceOf (utf8 ("  ▾"), false, false), load.isEnabled(), false, [this, row] { activate (row); });
    menu.addItem ("Ouvrir le dossier", [this] { reveal.onClick(); });
    menu.addItem ("Copier le chemin", [this] { if (const auto* item = selected()) juce::SystemClipboard::copyTextToClipboard (utf8 (item->path)); });
    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}

void LibraryPanel::paintRowBackground (juce::Graphics& g, int row, int, int, bool isSelected)
{
    g.fillAll (isSelected ? colour::field.interpolatedWith (colour::accent, 0.32f) : row % 2 == 0 ? (juce::Colour) colour::field : colour::field.interpolatedWith (colour::section, 0.6f));
}

void LibraryPanel::paintCell (juce::Graphics& g, int row, int column, int w, int h, bool)
{
    const auto* item = itemAt (row);
    if (item == nullptr)
        return;
    using Status = LibraryItem::Status;
    auto area = juce::Rectangle<int> (w, h).reduced (6, 0);
    const bool usable = item->status == Status::ready;
    g.setFont (font (column == nameColumn ? 14.0f : 12.5f));
    g.setColour (column == nameColumn && usable ? colour::silkscreen : colour::dim);
    switch (column)
    {
        case nameColumn:
            if (! usable || ! item->note.empty()) // la raison est dans les détails et dans la bulle d'aide
            {
                const auto dot = area.removeFromRight (12).toFloat().withSizeKeepingCentre (8.0f, 8.0f);
                const juce::Graphics::ScopedSaveState state (g);
                g.setColour (item->status == Status::blocked ? colour::ledRed : item->status == Status::pending ? colour::ledBlue : colour::ledYellow);
                g.fillEllipse (dot);
            }
            g.drawText (utf8 (item->name), area, juce::Justification::centredLeft, true);
            break;
        case kindColumn:
        {
            const auto tag = area.toFloat().withSizeKeepingCentre ((float) area.getWidth(), 17.0f);
            g.setColour (kindColour (item->kind).withAlpha (usable ? 1.0f : 0.55f));
            g.fillRoundedRectangle (tag, 3.0f);
            g.setColour (colour::readable (kindColour (item->kind), colour::ink));
            g.setFont (font (11.5f, true));
            g.drawText (kindName (item->kind), tag, juce::Justification::centred);
            break;
        }
        case makerColumn:  g.drawText (item->isChain() && item->status != Status::blocked ? juce::String (item->contents.size()) + (item->scene || item->kind == scan::FileKind::rpp ? " VST" : item->contents.size() < 2 ? " effet" : " effets") : utf8 (item->maker), area, juce::Justification::centredLeft, true); break;
        case dateColumn:   g.drawText (dateText (item->modified, "%d/%m/%Y"), area, juce::Justification::centredLeft, true); break;
        case folderColumn: g.drawText (utf8 (folderOf (item->path)), area, juce::Justification::centredLeft, true); break;
        default: break;
    }
}

juce::String LibraryPanel::getCellTooltip (int row, int)
{
    const auto* item = itemAt (row);
    return item == nullptr ? juce::String() : utf8 (item->path) + (item->note.empty() ? juce::String() : "\n" + utf8 (item->note));
}

// --- Clavier --------------------------------------------------------------------------------
bool LibraryPanel::keyPressed (const juce::KeyPress& key)
{
    using juce::KeyPress;
    const auto ctrl = [&key] (int code) { return key == KeyPress (code, juce::ModifierKeys::commandModifier, 0); };
    if (key == KeyPress (KeyPress::F5Key)) scan.start();
    else if (key == KeyPress (KeyPress::escapeKey)) return scan.cancel(); // sinon, Échap efface la recherche
    else if (ctrl ('f')) searchBox.grabKeyboardFocus();
    else if (ctrl ('o')) chooseFile();
    else if (const auto letter = key.getTextCharacter(); letter > ' ' && letter != 127 && ! key.getModifiers().isCommandDown() && ! searchBox.hasKeyboardFocus (true))
    {
        searchBox.grabKeyboardFocus(); // taper depuis la liste commence une recherche
        searchBox.setText (juce::String::charToString (letter));
        searchBox.moveCaretToEnd (false);
    }
    else return false;
    return true;
}

bool LibraryPanel::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    using juce::KeyPress;
    const int page = std::max (1, table.getNumRowsOnScreen() - 1);
    const int step = key.isKeyCode (KeyPress::downKey) ? 1 : key.isKeyCode (KeyPress::upKey) ? -1 : key.isKeyCode (KeyPress::pageDownKey) ? page : key.isKeyCode (KeyPress::pageUpKey) ? -page : 0;
    if (step == 0 || shown.empty())
        return keyPressed (key);
    table.selectRow (juce::jlimit (0, getNumRows() - 1, table.getSelectedRow() + step));
    return true;
}

// --- Mise en page ---------------------------------------------------------------------------
void LibraryPanel::resized()
{
    auto area = getLocalBounds();
    scan.setBounds (area.removeFromTop (ScanPanel::kHeight));
    area.reduce (10, 0);
    area.removeFromTop (kGap);
    auto filters = area.removeFromTop (32);
    openFile.setBounds (filters.removeFromRight (150));
    filters.removeFromRight (kGap);
    folderBox.setBounds (filters.removeFromRight (juce::jlimit (130, 260, getWidth() / 5)));
    filters.removeFromRight (kGap);
    for (auto it = kinds.rbegin(); it != kinds.rend(); ++it)
        it->setBounds (filters.removeFromRight (76).withTrimmedLeft (4));
    filters.removeFromRight (kGap);
    searchBox.setBounds (filters);
    area.removeFromTop (kGap);

    footerArea = area.removeFromBottom (kFooter + 4).withTrimmedTop (4);
    retry.setBounds (footerArea.withWidth (90).translated (footerArea.getWidth() - 90, 0).reduced (0, 1));
    detailArea = area.removeFromRight (kDetailWidth);
    area.removeFromRight (kGap);
    table.setBounds (area);
    toasts.setBounds (area); // à côté des détails, dont ils ne cachent pas les boutons
    empty.setBounds (area.withSizeKeepingCentre (std::min (460, area.getWidth() - 20), 90).translated (0, -10));
    clear.setBounds (area.withSizeKeepingCentre (150, 28).translated (0, 54));

    auto detail = detailArea.reduced (12, 10);
    const bool longName = juce::GlyphArrangement::getStringWidth (detailName.getFont(), detailName.getText()) > (float) detail.getWidth() - 12.0f;
    detailName.setBounds (detail.removeFromTop (longName ? 46 : 28));
    auto buttons = detail.removeFromBottom (30);
    load.setBounds (buttons.removeFromLeft (buttons.getWidth() * 3 / 5 - 3));
    buttons.removeFromLeft (6);
    reveal.setBounds (buttons);
    detail.removeFromBottom (8);
    if (detailNote.getText().isNotEmpty())
    {
        juce::AttributedString note (detailNote.getText());
        note.setFont (detailNote.getFont());
        juce::TextLayout lines;
        lines.createLayout (note, (float) detail.getWidth() - 12.0f);
        detailNote.setBounds (detail.removeFromTop (juce::jlimit (22, 90, (int) std::ceil (lines.getHeight()) + 10)));
    }
    else
        detailNote.setBounds ({});
    details.setBounds (detail);
}

void LibraryPanel::paint (juce::Graphics& g)
{
    g.fillAll (colour::chassis);
    g.setColour (colour::section);
    g.fillRoundedRectangle (detailArea.toFloat(), 5.0f);
    g.setColour (colour::line);
    g.drawRoundedRectangle (detailArea.toFloat().reduced (0.5f), 5.0f, 1.0f);
    g.setColour (colour::dim);
    if (selected() == nullptr)
    {
        g.setFont (font (13.0f));
        g.drawFittedText (utf8 ("Choisissez une ligne pour voir ses détails.\n\nDouble-clic ou Entrée : ajouter un plugin à une voie, ou charger une chaîne."), detailArea.reduced (20), juce::Justification::centred, 8);
    }
    g.setFont (font (12.5f));
    const auto total = index.items().size();
    g.drawText (juce::String (shown.size()) + (shown.size() == total ? juce::String() : " sur " + juce::String (total)) + utf8 (shown.size() < 2 ? " élément" : " éléments"), footerArea, juce::Justification::centredLeft);
}
} // namespace c1202::ui
