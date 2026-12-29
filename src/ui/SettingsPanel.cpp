#include "SettingsPanel.h"

#include "AboutPanel.h"
#include "AppearancePanel.h"
#include "ColoursPanel.h"
#include "ScanPanel.h"

namespace c1202::ui
{
// --- Périphériques ---------------------------------------------------------------------------
class SettingsPanel::DevicesPage final : public juce::Component, private juce::Timer
{
public:
    DevicesPage (ConsoleController& c, AppSettings& s, std::function<void()> changed) : console (c), settings (s), onChange (std::move (changed))
    {
        for (size_t i = 0; i < inputs.size(); ++i)
        {
            inputs[i].setTitle (utf8 ("Entrée ") + juce::String (i + 1));
            addAndMakeVisible (inputs[i]);
        }
        for (size_t i = 0; i < outputs.size(); ++i)
        {
            outputs[i].setTitle ("Sortie " + juce::String (kBusNames[i]));
            addAndMakeVisible (outputs[i]);
        }
        setThemeColour (note, juce::Label::textColourId, colour::dim);
        note.setFont (font (12.5f));
        note.setMinimumHorizontalScale (0.9f);
        addAndMakeVisible (note);
        refresh();
        startTimerHz (4);
    }

    void resized() override
    {
        auto area = getLocalBounds();
        area.removeFromTop (28);
        auto left = area.removeFromTop (150);
        auto right = left.removeFromRight (left.getWidth() / 2).withTrimmedLeft (10);
        left.removeFromRight (10);
        for (auto& box : inputs)
            box.setBounds (left.removeFromTop (30).withTrimmedLeft (70).reduced (0, 2));
        for (auto& box : outputs)
            box.setBounds (right.removeFromTop (30).withTrimmedLeft (44).reduced (0, 2));
        area.removeFromTop (6);
        note.setBounds (area.removeFromTop (24));
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (colour::silkscreen);
        g.setFont (font (15.0f, true));
        g.drawText (utf8 ("Entrées matérielles"), inputs[0].getBounds().translated (-70, -28).withWidth (260), juce::Justification::centredLeft);
        g.drawText (utf8 ("Sorties matérielles"), outputs[0].getBounds().translated (-44, -28).withWidth (260), juce::Justification::centredLeft);
        g.setFont (font (12.0f, true));
        g.setColour (colour::dim);
        for (size_t i = 0; i < inputs.size(); ++i)
            g.drawText (utf8 ("Entrée ") + juce::String ((int) i + 1), inputs[i].getBounds().translated (-70, 0).withWidth (66), juce::Justification::centredLeft);
        for (size_t i = 0; i < outputs.size(); ++i)
            g.drawText (kBusNames[i], outputs[i].getBounds().translated (-44, 0).withWidth (40), juce::Justification::centredLeft);
    }

private:
    void timerCallback() override
    {
        const auto now = console.backend().devices();
        if (shownLayout != console.status().layout || ! std::equal (now.begin(), now.end(), shownDevices.begin(), shownDevices.end(), [] (const auto& a, const auto& b) { return a.id == b.id; }))
            refresh();
    }

    void refresh()
    {
        shownDevices = console.backend().devices();
        shownLayout  = console.status().layout;
        const bool editable = console.backend().capabilities().canAssignDevices;
        const auto assignments = console.backend().deviceAssignments();

        const auto fill = [&] (juce::ComboBox& box, bool isInput, size_t index, const std::string& currentId)
        {
            box.clear (juce::dontSendNotification);
            if (! (isInput ? shownLayout.strips[index] : shownLayout.buses[index])) // le choix reste enregistré pour un autre moteur
            {
                box.addItem ("Absente de " + utf8 (console.status().engineName), 1);
                box.setSelectedId (1, juce::dontSendNotification);
                box.setEnabled (false);
                return;
            }
            box.addItem (index == 0 ? "Automatique" : "Aucun", 1);
            box.setSelectedId (1, juce::dontSendNotification);
            std::vector<std::string> ids { {} };
            for (const auto& d : shownDevices)
                if (d.isInput == isInput)
                {
                    ids.push_back (d.id);
                    box.addItem (utf8 (d.name), (int) ids.size());
                    if (d.id == currentId)
                        box.setSelectedId ((int) ids.size(), juce::dontSendNotification);
                }
            if (! currentId.empty() && box.getSelectedId() == 1) // choisi, mais débranché : on ne l'oublie pas
            {
                ids.push_back (currentId);
                box.addItem (utf8 (currentId) + utf8 (" (absent)"), (int) ids.size());
                box.setSelectedId ((int) ids.size(), juce::dontSendNotification);
            }
            box.setEnabled (editable);
            box.onChange = [this, &box, isInput, index, ids]
            {
                auto wanted = console.backend().deviceAssignments();
                (isInput ? wanted.inputs[index] : wanted.outputs[index]) = ids[(size_t) box.getSelectedId() - 1];
                console.backend().setDeviceAssignments (wanted);
                settings.devices = wanted;
                onChange();
            };
        };
        for (size_t i = 0; i < inputs.size(); ++i)
            fill (inputs[i], true, i, assignments.inputs[i]);
        for (size_t i = 0; i < outputs.size(); ++i)
            fill (outputs[i], false, i, assignments.outputs[i]);

        note.setText (editable ? utf8 ("Ces choix restent sur cette machine : ils ne sont pas enregistrés dans les scènes.")
                               : utf8 ("Pas de choix possible pour l'instant : moteur audio non connecté, ou simulation."), juce::dontSendNotification);
    }

    ConsoleController& console;
    AppSettings& settings;
    std::function<void()> onChange;
    std::vector<AudioDevice> shownDevices;
    RouterLayout shownLayout;
    std::array<juce::ComboBox, kNumHardwareStrips> inputs;
    std::array<juce::ComboBox, kNumHardwareBuses> outputs;
    juce::Label note;
};

// --- Plugins ---------------------------------------------------------------------------------
class SettingsPanel::PluginsPage final : public juce::Component, private juce::Timer
{
public:
    PluginsPage (PluginHost& h, AppSettings& s, std::function<void()> changed, std::function<void()> openLibrary, std::function<void()> scanStarted) : host (h), scan (h, s)
    {
        scan.onSettingsChanged = std::move (changed);
        scan.onStart = std::move (scanStarted);
        status.setFont (font (13.0f));
        library.onClick = std::move (openLibrary);
        library.setTooltip (utf8 ("Tous les plugins et toutes les chaînes trouvés (Ctrl+L)"));
        retry.setTooltip (utf8 ("Les ouvrir à nouveau, par exemple après une mise à jour de l'un d'eux"));
        retry.onClick = [this] { host.catalog().unblockAll(); scan.start(); };
        blocked.setMultiLine (true);
        blocked.setReadOnly (true);
        blocked.setCaretVisible (false);
        blocked.setFont (font (12.5f));
        blocked.setTitle (utf8 ("Fichiers bloqués ou inutilisables"));
        for (auto* child : std::initializer_list<juce::Component*> { &scan, &status, &library, &blocked, &retry })
            addAndMakeVisible (child);
        timerCallback();
        startTimerHz (2);
    }

    void resized() override
    {
        auto area = getLocalBounds();
        area.removeFromTop (28);
        scan.setBounds (area.removeFromTop (ScanPanel::kHeight));
        standard = area.removeFromTop (22);
        area.removeFromTop (6);
        auto row = area.removeFromTop (28);
        library.setBounds (row.removeFromRight (190));
        status.setBounds (row);
        area.removeFromTop (34);
        retry.setBounds (area.removeFromBottom (28).removeFromLeft (230));
        area.removeFromBottom (6);
        blocked.setBounds (area);
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (colour::silkscreen);
        g.setFont (font (15.0f, true));
        g.drawText ("Rechercher les plugins", getLocalBounds().removeFromTop (24), juce::Justification::centredLeft);
        g.drawText (utf8 ("Fichiers bloqués ou inutilisables"), blocked.getBounds().translated (0, -26).withHeight (22), juce::Justification::centredLeft);
        g.setColour (colour::dim);
        g.setFont (font (12.0f));
        g.drawText (utf8 ("Les dossiers standard des VST sont toujours analysés, y compris à chaque ouverture."), standard, juce::Justification::centredLeft);
    }

private:
    void timerCallback() override
    {
        retry.setEnabled (! host.scanner().progress().running && ! host.catalog().blocked().empty());
        if (std::exchange (seen, host.libraryRevision()) == host.libraryRevision() && shown)
            return;
        shown = true;
        const auto plugins = host.catalog().plugins().size();
        const auto chains = host.chains().entries().size();
        status.setText (juce::String (plugins) + (plugins < 2 ? " plugin" : " plugins") + utf8 ("  ·  ") + juce::String (chains) + utf8 (chains < 2 ? " chaîne d'effets" : " chaînes d'effets"), juce::dontSendNotification);
        juce::StringArray lines;
        for (const auto& f : host.catalog().blocked())
            lines.add (juce::File (f.path).getFileName() + " : " + f.problem);
        blocked.setText (lines.isEmpty() ? utf8 ("Aucun.") : lines.joinIntoString ("\n"), false);
    }

    PluginHost& host;
    ScanPanel scan;
    juce::Label status;
    juce::TextButton library { utf8 ("Ouvrir la bibliothèque...") }, retry { utf8 ("Réessayer les plugins bloqués") };
    juce::TextEditor blocked;
    juce::Rectangle<int> standard;
    std::uint32_t seen = 0;
    bool shown = false;
};

// --- Fenêtre ---------------------------------------------------------------------------------
SettingsPanel::SettingsPanel (ConsoleController& console, PluginHost& host, AppSettings& settings, Backdrop& backdrop, const juce::String& version, std::function<void (int)> applyTheme, std::function<void()> applyColours)
{
    pages[0] = std::make_unique<DevicesPage> (console, settings, [this] { changed(); });
    pages[1] = std::make_unique<PluginsPage> (host, settings, [this] { changed(); }, [this] { if (onOpenLibrary) onOpenLibrary(); }, [this] { if (onScanStarted) onScanStarted(); });
    pages[2] = std::make_unique<AppearancePanel> (themeFromId (settings.theme), std::move (applyTheme), backdrop, [this] { changed(); });
    pages[3] = std::make_unique<ColoursPanel> (console, settings, std::move (applyColours), [this] { changed(); });
    pages[4] = std::make_unique<AboutPanel> (version);
    constexpr std::array names { "Périphériques", "Plugins", "Apparence", "Couleurs", "À propos / Licence" };
    for (size_t i = 0; i < tabs.size(); ++i)
    {
        tabs[i].setButtonText (utf8 (names[i]));
        tabs[i].setClickingTogglesState (true);
        tabs[i].setRadioGroupId (1);
        tabs[i].onClick = [this, i] { show ((Page) i); };
        addAndMakeVisible (tabs[i]);
        addChildComponent (*pages[i]);
    }
    setWantsKeyboardFocus (true);
    setSize (820, 740);
    show (Page::devices);
}

SettingsPanel::~SettingsPanel() = default;

void SettingsPanel::backdropChanged() { static_cast<AppearancePanel&> (*pages[(size_t) Page::appearance]).refresh(); }

void SettingsPanel::show (Page page)
{
    current = (int) page;
    for (size_t i = 0; i < tabs.size(); ++i)
    {
        tabs[i].setToggleState ((int) i == current, juce::dontSendNotification);
        pages[i]->setVisible ((int) i == current);
    }
}

bool SettingsPanel::keyPressed (const juce::KeyPress& key)
{
    const bool back = key == juce::KeyPress (juce::KeyPress::tabKey, juce::ModifierKeys::ctrlModifier | juce::ModifierKeys::shiftModifier, 0);
    if (! back && key != juce::KeyPress (juce::KeyPress::tabKey, juce::ModifierKeys::ctrlModifier, 0))
        return false;
    show ((Page) ((current + (back ? 4 : 1)) % 5));
    return true;
}

void SettingsPanel::resized()
{
    auto area = getLocalBounds().reduced (18, 12);
    auto bar = area.removeFromTop (32);
    const int w = bar.getWidth() / (int) tabs.size();
    for (auto& tab : tabs)
        tab.setBounds (bar.removeFromLeft (w).reduced (2, 0));
    area.removeFromTop (14);
    for (auto& page : pages)
        page->setBounds (area);
}

void SettingsPanel::paint (juce::Graphics& g) { g.fillAll (colour::chassis); }
} // namespace c1202::ui
