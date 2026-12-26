#include "PluginScanner.h"

#include "PluginFormats.h"
#include "RunningProgram.h"
#include "core/scan/PluginBinary.h"
#include "core/util/Paths.h"
#include "core/util/Priority.h"

#include <atomic>
#include <cstring>
#include <set>
#include <thread>

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

namespace c1202
{
namespace
{
constexpr char kCacheMark[] = "REKA-ANALYSE-2";
constexpr double kExploringShare = 0.6; // part du parcours dans la barre d'avancement

juce::String utf8 (const char* text) { return juce::String::fromUTF8 (text); }
juce::String utf8 (const std::string& text) { return juce::String::fromUTF8 (text.c_str()); }
const char* formatOf (scan::FileKind kind) { return kind == scan::FileKind::vst3 ? "VST3" : "VST"; }
bool isPlugin (scan::FileKind kind) { return kind == scan::FileKind::vst3 || kind == scan::FileKind::vst2; }
} // namespace

PluginScanner::PluginScanner (PluginCatalog& p, ChainCatalog& c, juce::AudioPluginFormatManager& f, juce::File cacheFile)
    : juce::Thread ("Analyse des plugins"), plugins (p), chains (c), formats (f), cache (std::move (cacheFile)) {}

PluginScanner::~PluginScanner()
{
    cancel();
    stopThread (10000);
    cancelPendingUpdate();
}

void PluginScanner::scan (const juce::StringArray& folders, bool wholeComputer)
{
    Request wanted { folders, wholeComputer };
    if (progress().running)
    {
        queued = std::move (wanted); // lue par handleAsyncUpdate, qui passera forcément une dernière fois
        signalThreadShouldExit();
        stop.request_stop();
        return;
    }
    waitForThreadToExit (5000); // il a tout rendu et s'arrête à peine
    start (std::move (wanted));
}

void PluginScanner::start (Request wanted)
{
    request      = std::move (wanted);
    knownPlugins = plugins.stamps();
    knownChains  = chains.stamps();
    stop         = {};
    startedAt    = juce::Time::currentTimeMillis();
    {
        const std::scoped_lock lock (mutex);
        state = {};
        ended = false;
        state.running = state.exploring = true;
        state.wholeComputer = request.wholeComputer;
    }
    startThread (juce::Thread::Priority::low);
}

void PluginScanner::cancel()
{
    queued.reset();
    signalThreadShouldExit();
    stop.request_stop();
}

PluginScanner::Progress PluginScanner::progress() const
{
    const std::scoped_lock lock (mutex);
    auto p = state;
    if (! p.running || ended)
        return p;
    p.seconds = (double) (juce::Time::currentTimeMillis() - startedAt) / 1000.0;
    if (p.exploring)
    {
        p.walk     = walker.progress();
        p.current  = utf8 (p.walk.current);
        p.fraction = p.walk.fraction * kExploringShare;
    }
    else
    {
        p.current  = opened.isEmpty() ? juce::String() : opened[opened.size() - 1];
        p.fraction = kExploringShare + (1.0 - kExploringShare) * (p.total > 0 ? (double) p.done / p.total : 1.0);
    }
    return p;
}

juce::StringArray PluginScanner::standardFolders() const
{
    juce::StringArray folders;
    if (! systemFolders)
        return folders;
    juce::FileSearchPath paths;
    for (auto* format : formats.getFormats())
        paths.addPath (format->getDefaultLocationsToSearch());
    for (int i = 0; i < paths.getNumPaths(); ++i)
        folders.addIfNotAlreadyThere (paths[i].getFullPathName());

    // Les dossiers de VST2 que JUCE ne connaît pas.
   #if JUCE_WINDOWS
    const auto programs = juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory);
    for (const auto* name : { "VSTPlugins", "Steinberg\\VSTPlugins", "Common Files\\VST2", "Common Files\\Steinberg\\VST2" })
        folders.addIfNotAlreadyThere (programs.getChildFile (name).getFullPathName());
    if (const auto registered = juce::WindowsRegistry::getValue ("HKEY_LOCAL_MACHINE\\Software\\VST\\VSTPluginsPath"); juce::File::isAbsolutePath (registered))
        folders.addIfNotAlreadyThere (juce::File (registered).getFullPathName());
   #else
    for (const auto* name : { "~/.vst", "/usr/lib/vst", "/usr/local/lib/vst" })
        folders.addIfNotAlreadyThere (juce::File (name).getFullPathName());
   #endif
    for (int i = folders.size(); --i >= 0;)
        if (! juce::File (folders[i]).isDirectory())
            folders.remove (i);
    return folders;
}

// --- Thread d'analyse -----------------------------------------------------------------------
void PluginScanner::run()
{
    std::vector<scan::FoundFile> found;
    if (explore (found))
    {
        readChains (found);

        // Un fichier déjà ouvert, et inchangé depuis, ne l'est pas une seconde fois.
        std::vector<Candidate> candidates;
        for (const auto& f : found)
        {
            if (! isPlugin (f.kind) || threadShouldExit())
                continue;
            Candidate c { formatOf (f.kind), utf8 (fromFoundPath (f.path)), 0, f.modified };
            c.stamp = PluginCatalog::stampOf (juce::File (c.path));
            if (const auto known = knownPlugins.find (c.path); known == knownPlugins.end() || known->second != c.stamp)
                candidates.push_back (std::move (c));
        }
        {
            const std::scoped_lock lock (mutex);
            state.walk      = walker.progress();
            state.exploring = false;
            state.total     = (int) candidates.size();
        }
        openPlugins (candidates);
    }

    {
        const std::scoped_lock lock (mutex);
        if (state.exploring)
            state.walk = walker.progress();
        state.cancelled = threadShouldExit();
        state.exploring = false;
        state.seconds   = (double) (juce::Time::currentTimeMillis() - startedAt) / 1000.0;
        state.fraction  = state.cancelled ? state.fraction : 1.0;
        ended           = true;
    }
    triggerAsyncUpdate();
}

// Rend faux si l'analyse a été annulée.
bool PluginScanner::explore (std::vector<scan::FoundFile>& found)
{
    if (! std::exchange (cacheLoaded, true))
        loadCache();

    scan::WalkRequest walk;
    walk.wholeComputer = request.wholeComputer;
    auto folders = standardFolders();
    folders.addArray (request.folders);
    for (const auto& folder : folders)
        walk.folders.push_back (toPath (folder.toStdString()));

    std::set<juce::String> seen;
    const bool complete = walker.run (walk, [&] (scan::FoundFile file)
    {
        const auto path = utf8 (fromFoundPath (file.path));
        if (path.isEmpty() || ! seen.insert (path).second)
            return;
        if (isPlugin (file.kind) && ! knownPlugins.contains (path))
        {
            const std::scoped_lock lock (mutex);
            ++state.added;
            foundPlugins.push_back ({ formatOf (file.kind), path, 0, {}, {}, file.modified });
            triggerAsyncUpdate();
        }
        found.push_back (std::move (file));
    }, stop.get_token());
    saveCache();
    if (! complete)
        return false;

    // Ce que l'on connaissait ailleurs : toujours là, peut-être modifié, ou disparu.
    juce::StringArray lost;
    const auto check = [&] (const juce::String& path, scan::FileKind kind)
    {
        if (seen.contains (path))
            return;
        if (const juce::File file (path); file.exists())
            found.push_back ({ kind, toPath (path.toStdString()), file.getLastModificationTime().toMilliseconds() });
        else
            lost.add (path);
    };
    for (const auto& [path, stamp] : knownPlugins)
        check (path, path.endsWithIgnoreCase (".vst3") ? scan::FileKind::vst3 : scan::FileKind::vst2);
    for (const auto& [path, stamp] : knownChains)
        check (path, path.endsWithIgnoreCase (".rekafx") ? scan::FileKind::rekafx : scan::FileKind::reka);
    const std::scoped_lock lock (mutex);
    gone.addArray (lost);
    return true;
}

void PluginScanner::readChains (const std::vector<scan::FoundFile>& found)
{
    for (const auto& f : found)
    {
        if (isPlugin (f.kind))
            continue;
        if (threadShouldExit())
            return;
        const juce::File file (utf8 (fromFoundPath (f.path)));
        const auto known = knownChains.find (file.getFullPathName());
        if (known != knownChains.end() && known->second == file.getLastModificationTime().toMilliseconds())
            continue;
        auto entry = ChainCatalog::read (file);
        const std::scoped_lock lock (mutex);
        state.added += known == knownChains.end() ? 1 : 0;
        foundChains.push_back (std::move (entry));
        triggerAsyncUpdate();
    }
}

void PluginScanner::openPlugins (const std::vector<Candidate>& candidates)
{
    std::atomic<size_t> next { 0 };
    std::mutex retryMutex;
    std::vector<Candidate> retries;
    {
        std::vector<std::jthread> workers;
        const auto count = std::min<size_t> (candidates.size(), (size_t) std::clamp ((int) std::thread::hardware_concurrency() / 2, 1, 4));
        for (size_t w = 0; w < count; ++w)
            workers.emplace_back ([&]
            {
                for (size_t i; ! threadShouldExit() && (i = next++) < candidates.size();)
                {
                    auto outcome = openInChild (candidates[i]);
                    if (threadShouldExit())
                        return; // interrompu : ce fichier sera repris la prochaine fois
                    if (! outcome.retryAlone || count == 1)
                        publish (std::move (outcome.file));
                    else
                    {
                        const std::scoped_lock lock (retryMutex);
                        retries.push_back (candidates[i]);
                    }
                }
            });
    }
    // Certains plugins supportent mal d'être ouverts en même temps que d'autres : ceux qui ont planté ont droit à un
    // essai, seuls, avant d'être bloqués.
    for (const auto& candidate : retries)
        if (auto outcome = openInChild (candidate); ! threadShouldExit())
            publish (std::move (outcome.file));
}

PluginScanner::Outcome PluginScanner::openInChild (const Candidate& candidate)
{
    struct Opened // montré tant que son processus tourne
    {
        Opened (PluginScanner& s, const juce::String& p) : scanner (s), path (p) { const std::scoped_lock lock (scanner.mutex); scanner.opened.add (path); }
        ~Opened() { const std::scoped_lock lock (scanner.mutex); scanner.opened.removeString (path); }
        PluginScanner& scanner;
        const juce::String& path;
    } const opening (*this, candidate.path);
    Outcome outcome { { candidate.format, candidate.path, candidate.stamp, {}, {}, candidate.modified }, false };
    auto& file = outcome.file;

    // Un fichier qui n'est manifestement pas un plugin d'ici ne mérite pas un processus.
    const auto path = toPath (candidate.path.toStdString());
    if (const auto problem = candidate.format == "VST3" ? scan::vst3Problem (path) : scan::vst2Problem (path); ! problem.empty())
    {
        file.problem = utf8 (problem);
        return outcome;
    }

    // Le résultat passe par un fichier : beaucoup de plugins écrivent n'importe quoi sur la sortie standard.
    const juce::TemporaryFile output (".xml");
    juce::ChildProcess child;
    const auto self = runningProgram().getFullPathName();
    if (! child.start ({ self, kChildFlag, candidate.format, candidate.path, output.getFile().getFullPathName() }, 0))
    {
        file.problem = utf8 ("Analyse impossible : le processus d'analyse n'a pas démarré.");
        file.stamp   = 0; // à réessayer
        return outcome;
    }

    const auto deadline = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    while (child.isRunning() && ! threadShouldExit() && juce::Time::getMillisecondCounter() < deadline)
        juce::Thread::sleep (5);
    if (child.isRunning())
    {
        child.kill();
        file.problem = utf8 ("Ne répond pas pendant l'analyse.");
        return outcome;
    }

    const auto xml = juce::parseXML (output.getFile());
    if (xml == nullptr)
    {
        file.problem       = utf8 ("A planté pendant l'analyse.");
        outcome.retryAlone = true;
        return outcome;
    }
    for (const auto* node : xml->getChildIterator())
        if (juce::PluginDescription d; d.loadFromXml (*node))
            file.plugins.push_back (d);
    if (file.plugins.empty())
        file.problem = utf8 ("Aucun plugin utilisable dans ce fichier (autre architecture, ou dépendance manquante).");
    return outcome;
}

void PluginScanner::publish (PluginCatalog::ScannedFile file)
{
    {
        const std::scoped_lock lock (mutex);
        ++state.done;
        state.failed += file.problem.isNotEmpty() ? 1 : 0;
        foundPlugins.push_back (std::move (file));
    }
    triggerAsyncUpdate();
}

// Empreintes des bibliothèques déjà lues qui ne sont pas des plugins : au passage suivant, elles ne sont pas rouvertes.
void PluginScanner::loadCache()
{
    juce::MemoryBlock data;
    if (! cache.loadFileAsData (data) || data.getSize() < sizeof (kCacheMark) || std::memcmp (data.getData(), kCacheMark, sizeof (kCacheMark)) != 0)
        return;
    const auto count = (data.getSize() - sizeof (kCacheMark)) / 8;
    walker.rejected.reserve (count);
    for (size_t i = 0; i < count; ++i)
    {
        std::uint64_t mark = 0;
        std::memcpy (&mark, static_cast<const char*> (data.getData()) + sizeof (kCacheMark) + i * 8, 8);
        walker.rejected.insert (mark);
    }
}

void PluginScanner::saveCache() const
{
    juce::MemoryBlock data (kCacheMark, sizeof (kCacheMark));
    data.ensureSize (sizeof (kCacheMark) + walker.rejected.size() * 8);
    std::vector<std::uint64_t> marks (walker.rejected.begin(), walker.rejected.end());
    data.append (marks.data(), marks.size() * 8);
    juce::MemoryBlock before;
    if (cache.getSize() == (juce::int64) data.getSize() && cache.loadFileAsData (before) && before == data)
        return;
    cache.getParentDirectory().createDirectory();
    cache.replaceWithData (data.getData(), data.getSize());
}

// --- Thread de messages ---------------------------------------------------------------------
void PluginScanner::handleAsyncUpdate()
{
    std::vector<PluginCatalog::ScannedFile> newPlugins;
    std::vector<ChainCatalog::Entry> newChains;
    juce::StringArray lost;
    bool finished = false;
    {
        const std::scoped_lock lock (mutex);
        newPlugins.swap (foundPlugins);
        newChains.swap (foundChains);
        lost.swapWith (gone);
        finished = ended;
    }
    plugins.forget (lost);
    chains.forget (lost);
    plugins.store (std::move (newPlugins));
    chains.store (std::move (newChains));
    if (finished)
    {
        const std::scoped_lock lock (mutex);
        state.running = false;
    }

    // Une longue analyse interrompue brutalement ne perd que ses dernières secondes.
    if (const auto now = juce::Time::currentTimeMillis(); finished || now - lastSave > 4000)
    {
        lastSave = now;
        plugins.save();
        chains.save();
    }
    if (finished && queued)
    {
        waitForThreadToExit (5000);
        start (*std::exchange (queued, std::nullopt));
    }
    if (onProgress)
        onProgress();
}

// --- Dans le processus enfant ---------------------------------------------------------------
std::optional<int> PluginScanner::runChildIfRequested (const juce::StringArray& arguments)
{
    const int flag = arguments.indexOf (kChildFlag);
    if (flag < 0)
        return std::nullopt;
    if (flag + 3 >= arguments.size())
        return 2;
    priority::stepAside(); // le son joue peut-être déjà

   #if JUCE_WINDOWS
    // Un plantage doit rendre la main tout de suite, sans fenêtre « a cessé de fonctionner ».
    SetErrorMode (SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
   #endif

    const juce::ScopedJuceInitialiser_GUI juceRuntime;
    juce::AudioPluginFormatManager manager;
    addHostedFormats (manager);
    for (auto* format : manager.getFormats())
        if (format->getName() == arguments[flag + 1])
        {
            juce::OwnedArray<juce::PluginDescription> found;
            format->findAllTypesForFile (found, arguments[flag + 2]);
            juce::XmlElement xml ("SCAN");
            for (auto* d : found)
            {
                // Pour un VST2, JUCE prend le nom du fichier : « libMultiEncoder » au lieu de « MultiEncoder ».
                if (d->pluginFormatName == "VST" && ! d->hasSharedContainer)
                    std::swap (d->name, d->descriptiveName);
                xml.addChildElement (d->createXml().release());
            }
            return xml.writeTo (juce::File (arguments[flag + 3])) ? 0 : 3;
        }
    return 4;
}
} // namespace c1202
