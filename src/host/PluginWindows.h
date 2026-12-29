// Fenêtres des interfaces natives des plugins. Une par plugin, toujours fermée avant lui, et devant la console.
#pragma once

#include "HostedPlugin.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <map>

namespace c1202
{
class PluginWindows
{
public:
    void stayInFrontOf (juce::Component& window) { mainWindow = &window; } // pour celles ouvertes ensuite
    void show (IRackEffect&, const juce::String& title); // sans effet pour un effet interne
    void rename (IRackEffect&, const juce::String& title); // l'effet a changé de colonne
    void close (IRackEffect& effect) { windows.erase (&effect); }
    void closeAll() { windows.clear(); }
    bool isOpen (IRackEffect& effect) const { return windows.contains (&effect); }

private:
    struct Opened
    {
        virtual ~Opened() = default;
        virtual void bringForward() = 0;
        virtual void retitle (const juce::String&) = 0;
    };
    class Window;  // plugin tenu par JUCE
    class Native;  // plugin tenu par l'hôte de REKA
    juce::Component::SafePointer<juce::Component> mainWindow;
    std::map<IRackEffect*, std::unique_ptr<Opened>> windows;
};
} // namespace c1202
