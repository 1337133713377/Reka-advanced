#include "ScanPanel.h"

namespace c1202::ui
{
namespace
{
constexpr int kRowHeight = 24, kGap = 8;

juce::String grouped (juce::int64 number) // 96 230
{
    auto text = juce::String (number);
    for (int at = text.length() - 3; at > 0; at -= 3)
        text = text.substring (0, at) + utf8 ("\u202f") + text.substring (at);
    return text;
}
juce::String counted (juce::int64 number, const char* one, const char* many) { return grouped (number) + " " + utf8 (number < 2 ? one : many); }

// Le début et la fin d'un chemin disent tout : c'est le milieu qui cède.
juce::String shortened (const juce::String& path, const juce::Font& f, float width)
{
    if (juce::GlyphArrangement::getStringWidth (f, path) <= width)
        return path;
    int low = 0, high = path.length();
    const auto cut = [&path] (int kept) { return path.substring (0, kept / 3) + utf8 ("…") + path.substring (path.length() - (kept - kept / 3)); };
    while (low < high)
    {
        const int middle = (low + high + 1) / 2;
        juce::GlyphArrangement::getStringWidth (f, cut (middle)) <= width ? low = middle : high = middle - 1;
    }
    return cut (low);
}
} // namespace

// Un dossier choisi, et de quoi le retirer.
class ScanPanel::FolderRow final : public juce::Component
{
public:
    explicit FolderRow (ScanPanel& p) : panel (p)
    {
        remove.setButtonText (utf8 ("✕"));
        remove.setTooltip (utf8 ("Ne plus analyser ce dossier. Rien n'est effacé du disque."));
        remove.onClick = [this] { juce::MessageManager::callAsync ([safe = juce::Component::SafePointer (&panel), r = row] { if (safe != nullptr) safe->removeFolder (r); }); };
        path.setFont (font (12.5f));
        path.setMinimumHorizontalScale (0.8f);
        path.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (path);
        addAndMakeVisible (remove);
    }
    void show (int r)
    {
        row = r;
        const auto text = utf8 (panel.settings.pluginFolders[(size_t) r]);
        const bool there = juce::File (text).isDirectory();
        path.setText (there ? text : text + utf8 ("   (introuvable)"), juce::dontSendNotification);
        setThemeColour (path, juce::Label::textColourId, there ? colour::silkscreen : colour::warnText);
        remove.setTitle ("Retirer " + text);
    }
    void resized() override
    {
        auto area = getLocalBounds();
        remove.setBounds (area.removeFromRight (26).reduced (3));
        path.setBounds (area);
    }

private:
    ScanPanel& panel;
    juce::Label path;
    juce::TextButton remove;
    int row = 0;
};

ScanPanel::ScanPanel (PluginHost& h, AppSettings& s) : host (h), settings (s)
{
    folders.setModel (this);
    folders.setRowHeight (kRowHeight);
    folders.setTitle (utf8 ("Dossiers à analyser"));
    folders.setOutlineThickness (1);
    setThemeColour (folders, juce::ListBox::outlineColourId, colour::line);
    add.setTooltip (utf8 ("Un ou plusieurs dossiers à parcourir, sous-dossiers compris. Ils peuvent aussi être déposés ici."));
    add.onClick = [this] { chooseFolders(); };
    everywhere.onClick = [this]
    {
        settings.scanWholeComputer = everywhere.getToggleState();
        if (onSettingsChanged)
            onSettingsChanged();
    };
    scan.onClick = [this] { if (! cancel()) start(); };
    for (auto* child : std::initializer_list<juce::Component*> { &folders, &add, &everywhere, &scan })
        addAndMakeVisible (child);
    foldersChanged();
    timerCallback();
    startTimerHz (15);
}

void ScanPanel::start()
{
    if (host.scanner().progress().running)
        return;
    juce::StringArray chosen;
    for (const auto& f : settings.pluginFolders)
        chosen.add (utf8 (f));
    started = true;
    host.scanner().scan (chosen, settings.scanWholeComputer || chosen.isEmpty());
    if (onStart)
        onStart();
    timerCallback();
}

bool ScanPanel::cancel()
{
    if (! host.scanner().progress().running)
        return false;
    host.scanner().cancel();
    return true;
}

juce::String ScanPanel::describe (const PluginScanner::Progress& p) const
{
    const auto dot = utf8 ("  ·  ");
    juce::String text;
    if (p.running)
    {
        text << counted (p.walk.found, "trouvé", "trouvés") << dot;
        if (p.exploring)
            text << counted (p.walk.folders, "dossier", "dossiers") << dot << counted (p.walk.files, "fichier", "fichiers");
        else
            text << utf8 ("vérification ") << juce::String (std::min (p.done + 1, p.total)) << " / " << juce::String (p.total);
        return text;
    }
    if (p.walk.folders == 0) // rien depuis l'ouverture
        return utf8 ("Prêt à chercher les VST2, VST3, .reka, .rekafx et .rpp");
    text << utf8 (p.cancelled ? "Analyse interrompue" : "Analyse terminée") << dot << counted (p.walk.found, "trouvé", "trouvés");
    if (p.added > 0)
        text << dot << counted (p.added, "nouveau", "nouveaux");
    if (p.failed > 0)
        text << dot << counted (p.failed, "inutilisable", "inutilisables");
    if (p.walk.denied > 0)
        text << dot << counted (p.walk.denied, "dossier protégé ignoré", "dossiers protégés ignorés");
    if (p.walk.brokenLinks > 0)
        text << dot << counted (p.walk.brokenLinks, "raccourci ou dossier introuvable", "raccourcis ou dossiers introuvables");
    return text;
}

void ScanPanel::timerCallback()
{
    const auto p = host.scanner().progress();
    if (std::exchange (running, p.running) != p.running || scan.getButtonText().isEmpty())
    {
        scan.setButtonText (running ? "ANNULER" : "ANALYSER");
        scan.setTooltip (utf8 (running ? "Arrêter l'analyse (Échap). Ce qui est déjà trouvé est gardé." : "Chercher les plugins et les chaînes d'effets (F5). Seuls les fichiers nouveaux ou modifiés sont rouverts."));
        setTinted (scan, running ? colour::danger : colour::primary);
    }
    // Sans dossier choisi, c'est tout l'ordinateur : la case le montre, et ne se décoche pas.
    const bool none = settings.pluginFolders.empty();
    everywhere.setEnabled (! none && ! running);
    everywhere.setToggleState (none || settings.scanWholeComputer, juce::dontSendNotification);
    everywhere.setTooltip (utf8 (none ? "Aucun dossier choisi : tous les disques sont parcourus, sauf les dossiers du système et les caches."
                                      : "Parcourir tous les disques en plus de vos dossiers, sauf les dossiers du système et les caches."));
    if (std::exchange (shownFolders, settings.pluginFolders.size()) != settings.pluginFolders.size())
        foldersChanged();

    // La petite relecture du démarrage ne s'annonce que pendant qu'elle travaille.
    const auto newFigures = p.running || started || p.failed + p.added > 0 ? describe (p) : describe ({});
    const auto newElapsed = ! p.running && ! started ? juce::String() : ! p.running && p.seconds < 0.01 ? juce::String ("< 0,01 s")
                                                     : juce::String (p.seconds, p.running || p.seconds >= 10.0 ? 1 : 2).replaceCharacter ('.', ',') + " s";
    const auto newFraction = p.running || started ? p.fraction : 0.0;
    if (newFigures != figures || newElapsed != elapsed || newFraction != fraction || p.current != current)
    {
        figures  = newFigures;
        elapsed  = newElapsed;
        fraction = newFraction;
        current  = p.current;
        repaint (barArea.getUnion (figuresArea).getUnion (currentArea).expanded (2));
    }
}

void ScanPanel::foldersChanged()
{
    folders.setVisible (! settings.pluginFolders.empty()); // vide : le texte de paint() la remplace
    folders.updateContent();
    repaint();
}

juce::Component* ScanPanel::refreshComponentForRow (int row, bool, juce::Component* existing)
{
    std::unique_ptr<juce::Component> old (existing);
    if (! juce::isPositiveAndBelow (row, getNumRows()))
        return nullptr;
    if (old == nullptr)
        old = std::make_unique<FolderRow> (*this);
    static_cast<FolderRow&> (*old).show (row);
    return old.release();
}

void ScanPanel::chooseFolders()
{
    const auto last = settings.pluginFolders.empty() ? juce::File::getSpecialLocation (juce::File::userHomeDirectory) : juce::File (utf8 (settings.pluginFolders.back()));
    chooser = std::make_unique<juce::FileChooser> (utf8 ("Dossiers à analyser"), last);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories | juce::FileBrowserComponent::canSelectMultipleItems, [this] (const juce::FileChooser& c)
    {
        juce::StringArray chosen;
        for (const auto& f : c.getResults())
            chosen.add (f.getFullPathName());
        addFolders (chosen);
    });
}

void ScanPanel::addFolders (const juce::StringArray& chosen)
{
    bool changed = false;
    for (const auto& path : chosen)
        if (const auto text = path.toStdString(); juce::File (path).isDirectory() && std::ranges::find (settings.pluginFolders, text) == settings.pluginFolders.end())
        {
            settings.pluginFolders.push_back (text);
            changed = true;
        }
    if (changed && onSettingsChanged)
        onSettingsChanged();
}

void ScanPanel::removeFolder (int row)
{
    if (! juce::isPositiveAndBelow (row, getNumRows()))
        return;
    const auto removed = utf8 (settings.pluginFolders[(size_t) row]);
    settings.pluginFolders.erase (settings.pluginFolders.begin() + row);
    juce::StringArray remaining;
    for (const auto& f : settings.pluginFolders)
        remaining.add (utf8 (f));
    host.forgetFolder (removed, remaining);
    if (onSettingsChanged)
        onSettingsChanged();
}

bool ScanPanel::isInterestedInFileDrag (const juce::StringArray& files)
{
    return std::any_of (files.begin(), files.end(), [] (const auto& f) { return juce::File (f).isDirectory(); });
}
void ScanPanel::filesDropped (const juce::StringArray& files, int, int) { addFolders (files); }

void ScanPanel::resized()
{
    auto area = getLocalBounds().reduced (10, 8);
    auto left = area.removeFromLeft (juce::roundToInt ((float) area.getWidth() * 0.44f));
    area.removeFromLeft (16);
    add.setBounds (left.removeFromBottom (26).removeFromLeft (170));
    left.removeFromBottom (6);
    folders.setBounds (left);

    auto row = area.removeFromTop (30);
    scan.setBounds (row.removeFromRight (120));
    row.removeFromRight (kGap);
    everywhere.setBounds (row.removeFromLeft (190));
    area.removeFromTop (kGap);
    barArea = area.removeFromTop (18);
    area.removeFromTop (4);
    figuresArea = area.removeFromTop (20);
    currentArea = area.removeFromTop (18);
}

void ScanPanel::paint (juce::Graphics& g)
{
    g.fillAll (colour::strip);
    if (settings.pluginFolders.empty())
    {
        g.setColour (colour::field);
        g.fillRect (folders.getBounds());
        g.setColour (colour::dim);
        g.setFont (font (12.5f));
        g.drawFittedText (utf8 ("Aucun dossier choisi : tout le PC sera analysé.\nAjoutez ou déposez des dossiers pour ne chercher que là."), folders.getBounds().reduced (10, 4), juce::Justification::centred, 3);
    }

    const auto bar = barArea.toFloat();
    g.setColour (colour::field);
    g.fillRoundedRectangle (bar, 4.0f);
    if (fraction > 0.0)
    {
        g.setColour (running ? colour::primary : colour::confirm);
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (barArea.withWidth (juce::roundToInt (bar.getWidth() * (float) fraction)));
        g.fillRoundedRectangle (bar, 4.0f);
    }
    g.setColour (colour::line);
    g.drawRoundedRectangle (bar, 4.0f, 1.0f);
    if (running)
    {
        g.setFont (font (11.5f, true));
        g.setColour (fraction > 0.52 ? colour::onTint : colour::silkscreen);
        g.drawText (juce::String (juce::roundToInt (fraction * 100.0)) + " %", bar, juce::Justification::centred);
    }

    auto line = figuresArea;
    g.setFont (font (12.5f, true));
    g.setColour (colour::silkscreen);
    g.drawText (elapsed, line.removeFromRight (70), juce::Justification::centredRight);
    g.drawFittedText (figures, line, juce::Justification::centredLeft, 1, 0.8f);
    const auto small = font (11.5f);
    g.setFont (small);
    g.setColour (colour::dim);
    g.drawText (shortened (current, small, (float) currentArea.getWidth()), currentArea, juce::Justification::centredLeft, false);
}
} // namespace c1202::ui
