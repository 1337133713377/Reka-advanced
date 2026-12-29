#include "PluginWindows.h"

#if JUCE_WINDOWS
 #include "reka/NativeEffect.h"
#endif

namespace c1202
{
#if JUCE_WINDOWS
class PluginWindows::Native final : public Opened
{
public:
    explicit Native (NativeEffect& e) : effect (e) {}
    ~Native() override { effect.closeWindow(); }

    static std::unique_ptr<Opened> open (PluginWindows& owner, NativeEffect& effect, const juce::String& title)
    {
        auto* console = owner.mainWindow != nullptr ? owner.mainWindow->getPeer() : nullptr;
        if (effect.openWindow (console != nullptr ? (HWND) console->getNativeHandle() : nullptr, title.toStdString(), [&owner, &effect] { owner.close (effect); }))
            return std::make_unique<Native> (effect);
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, title, juce::String::fromUTF8 ("Ce plugin n'ouvre pas de fenêtre."));
        return nullptr;
    }

    void bringForward() override { effect.bringToFront(); }
    void retitle (const juce::String& title) override { effect.setTitle (title.toStdString()); }

private:
    NativeEffect& effect;
};
#endif

class PluginWindows::Window final : public juce::DocumentWindow, public Opened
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

    void bringForward() override { toFront (true); }
    void retitle (const juce::String& title) override { setName (title); }

private:
    PluginWindows& owner;
    HostedPlugin& plugin;
};

void PluginWindows::show (IRackEffect& effect, const juce::String& title)
{
    if (const auto it = windows.find (&effect); it != windows.end())
        it->second->bringForward();
    else if (auto* plugin = dynamic_cast<HostedPlugin*> (&effect))
        windows[&effect] = std::make_unique<Window> (*this, *plugin, title);
   #if JUCE_WINDOWS
    else if (auto* native = dynamic_cast<NativeEffect*> (&effect))
    {
        if (auto opened = Native::open (*this, *native, title))
            windows[&effect] = std::move (opened);
    }
   #endif
}

void PluginWindows::rename (IRackEffect& effect, const juce::String& title)
{
    if (const auto it = windows.find (&effect); it != windows.end())
        it->second->retitle (title);
}
} // namespace c1202
