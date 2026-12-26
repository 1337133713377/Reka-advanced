// Un dossier de plugins et un dossier de données jetables, et de quoi faire tourner la boucle de messages.
#pragma once

#include "host/PluginHost.h"

#include <doctest/doctest.h>

namespace c1202
{
// Laisse tourner la boucle de messages, comme dans l'application.
inline bool pumpUntil (const std::function<bool()>& condition, int timeoutMs = 20000)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    while (! condition())
    {
        if (juce::Time::getMillisecondCounter() > end)
            return false;
        juce::MessageManager::getInstance()->runDispatchLoopUntil (10);
    }
    return true;
}

struct HostFixture
{
    juce::File root = juce::File::createTempFile ("reka-advanced-host");
    juce::File plugins = root.getChildFile ("plugins"), data = root.getChildFile ("data");

    HostFixture() { plugins.createDirectory(); }
    ~HostFixture() { root.deleteRecursively(); }

    juce::File install (const char* source)
    {
        const auto from = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (source));
        const auto to = plugins.getChildFile (from.getFileName());
        REQUIRE (from.exists());
        REQUIRE ((from.isDirectory() ? from.copyDirectoryTo (to) : from.copyFileTo (to)));
        return to;
    }
    void scan (PluginHost& host, int timeoutMs = 3000)
    {
        host.scanner().timeoutMs     = timeoutMs;
        host.scanner().systemFolders = false; // pas les plugins installés sur cette machine
        bool finished = false;
        host.scanner().onProgress = [&] { finished = ! host.scanner().progress().running; };
        host.scanner().scan ({ plugins.getFullPathName() });
        REQUIRE (pumpUntil ([&] { return finished; }));
    }
    juce::File sample (const char* name) const // un fichier produit par REKA, copié dans le dossier analysé
    {
        const auto file = plugins.getChildFile (juce::String::fromUTF8 (name));
        REQUIRE (juce::File (juce::String::fromUTF8 (C1202_TEST_DATA)).getChildFile (juce::String::fromUTF8 (name)).copyFileTo (file));
        return file;
    }
    static juce::String problemOf (PluginHost& host, const juce::String& name)
    {
        for (const auto& f : host.catalog().blocked())
            if (f.path.contains (name))
                return f.problem;
        return {};
    }
    static const juce::PluginDescription* testPlugin (PluginHost& host)
    {
        static juce::PluginDescription found;
        for (const auto& d : host.catalog().plugins())
            if (d.name == "Console Test")
            {
                found = d;
                return &found;
            }
        return nullptr;
    }
};

inline juce::String utf8 (const char* text) { return juce::String::fromUTF8 (text); }
} // namespace c1202
