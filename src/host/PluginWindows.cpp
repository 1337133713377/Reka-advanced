#include "PluginWindows.h"

namespace c1202
{
class PluginWindows::Window final : public juce::DocumentWindow
{
public:
    Window (PluginWindows& o, HostedPlugin& p, const juce::String& title)
        : juce::DocumentWindow (title, juce::Colour (0xff26282b), juce::DocumentWindow::closeButton, false),
          owner (o), plugin (p)
    {
        plugin.editorOpened();
        auto* editor = p.instance().createEditorAndMakeActive();
        if (editor == nullptr) // plugin sans interface : une liste de ses paramètres
            editor = new juce::GenericAudioProcessorEditor (p.instance());
        // La fenêtre du système est créée en une fois, avant que le plugin y dessine.
        setUsingNativeTitleBar (true);
        setResizable (editor->isResizable(), false);
        setAssociatedComponent (o.mainWindow.getComponent());
        addToDesktop();
        setContentOwned (editor, true);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }

    ~Window() override
    {
        clearContentComponent();
        plugin.editorClosed();
    }

    // L'objet se détruit lui-même ici : ne rien faire ensuite.
    void closeButtonPressed() override { owner.close (plugin); }

private:
    PluginWindows& owner;
    HostedPlugin& plugin;
};

void PluginWindows::show (IRackEffect& effect, const juce::String& title)
{
    if (const auto it = windows.find (&effect); it != windows.end())
        it->second->toFront (true);
    else if (auto* plugin = dynamic_cast<HostedPlugin*> (&effect))
        windows[&effect] = std::make_unique<Window> (*this, *plugin, title);
}

void PluginWindows::rename (IRackEffect& effect, const juce::String& title)
{
    if (const auto it = windows.find (&effect); it != windows.end())
        it->second->setName (title);
}
} // namespace c1202
