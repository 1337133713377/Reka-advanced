#include "PluginHost.h"

#include "ChainImport.h"
#include "HostedPlugin.h"
#include "PluginFormats.h"
#include "core/util/Paths.h"

namespace c1202
{
PluginHost::PluginHost (const juce::File& dataFolder)
    : knownPlugins (dataFolder.getChildFile ("plugins.xml")),
      knownChains (dataFolder.getChildFile ("chaines.xml")),
      folderScanner (knownPlugins, knownChains, formats, dataFolder.getChildFile ("analyse.cache")),
      loadingMarker (dataFolder.getChildFile ("plugin-en-chargement.txt"))
{
    addHostedFormats (formats);
    blockPluginThatCrashedWhileLoading();
}

void PluginHost::blockPluginThatCrashedWhileLoading()
{
    if (! loadingMarker.existsAsFile())
        return;
    juce::StringArray lines;
    loadingMarker.readLines (lines);
    loadingMarker.deleteFile();
    if (lines.size() >= 2)
    {
        const auto stamp = PluginCatalog::stampOf (juce::File (lines[1]));
        knownPlugins.store ({ { lines[0], lines[1], stamp, juce::String::fromUTF8 ("A fait planter l'application pendant son chargement."), {}, stamp } });
        knownPlugins.save(); // tout de suite : au prochain plantage, il doit être connu
    }
}

SlotState PluginHost::slotFor (const juce::PluginDescription& d)
{
    SlotState slot;
    slot.kind   = SlotState::Kind::plugin;
    slot.plugin = PluginCatalog::referenceTo (d);
    return slot;
}

std::vector<LibraryItem> PluginHost::library() const
{
    std::vector<LibraryItem> items;
    for (const auto& [path, file] : knownPlugins.entries())
    {
        LibraryItem item;
        item.kind     = file.format == "VST3" ? scan::FileKind::vst3 : scan::FileKind::vst2;
        item.path     = path.toStdString();
        item.modified = file.modified;
        if (item.kind == scan::FileKind::vst2 && ! kVst2Supported)
        {
            item.status = LibraryItem::Status::unsupported;
            item.note   = "Trouvé, mais cette version de REKA Advanced ne charge que les VST3.";
        }
        else if (file.problem.isNotEmpty())
        {
            item.status = LibraryItem::Status::blocked;
            item.note   = file.problem.toStdString();
        }
        else if (file.plugins.empty())
        {
            item.status = LibraryItem::Status::pending;
            item.note   = "Pas encore vérifié.";
        }
        if (item.status != LibraryItem::Status::ready)
        {
            item.name = juce::File (path).getFileNameWithoutExtension().toStdString();
            items.push_back (std::move (item));
            continue;
        }
        for (const auto& plugin : file.plugins)
        {
            item.name    = plugin.name.toStdString();
            item.maker   = plugin.manufacturerName.toStdString();
            item.version = plugin.version.toStdString();
            item.id      = plugin.createIdentifierString().toStdString();
            items.push_back (item);
        }
    }
    const ChainImporter importer (knownPlugins);
    for (const auto& [path, entry] : knownChains.entries())
    {
        LibraryItem item;
        item.kind     = path.endsWithIgnoreCase (".rekafx") ? scan::FileKind::rekafx : scan::FileKind::reka;
        item.name     = juce::File (path).getFileNameWithoutExtension().toStdString();
        item.path     = path.toStdString();
        item.modified = entry.stamp;
        item.scene    = entry.document.isScene;
        if (entry.problem.isNotEmpty())
        {
            item.status = LibraryItem::Status::blocked;
            item.note   = entry.problem.toStdString();
        }
        int missing = 0;
        for (const auto& strip : entry.document.strips)
            for (const auto& effect : strip.effects)
            {
                item.contents.push_back (effect.alias.empty() ? effect.name : effect.alias + " (" + effect.name + ")");
                missing += importer.presenceOf (effect) != EffectPresence::ready ? 1 : 0;
            }
        if (missing > 0)
            item.note = missing == 1 ? "Un de ses effets manque sur cet ordinateur." : std::to_string (missing) + " de ses effets manquent sur cet ordinateur.";
        items.push_back (std::move (item));
    }
    return items;
}

void PluginHost::forgetFolder (const juce::String& folder, const juce::StringArray& remaining)
{
    // Les catalogues nomment les fichiers comme le parcours, quel que soit le lien par lequel leur dossier a été choisi.
    const auto real = [] (const juce::String& path) { return juce::File (juce::String::fromUTF8 (fromPath (scan::realFolder (toPath (path.toStdString()))).c_str())); };
    auto kept = folderScanner.standardFolders();
    kept.addArray (remaining);
    std::vector<juce::File> others;
    for (const auto& path : kept)
        others.push_back (real (path));
    const auto removed = real (folder);
    const auto leaves = [&] (const juce::File& file)
    {
        return file.isAChildOf (removed) && std::none_of (others.begin(), others.end(), [&file] (const juce::File& other) { return file.isAChildOf (other); });
    };
    juce::StringArray gone;
    for (const auto& [path, entry] : knownPlugins.entries())
        if (leaves (juce::File (path)))
            gone.add (path);
    for (const auto& [path, entry] : knownChains.entries())
        if (leaves (juce::File (path)))
            gone.add (path);
    knownPlugins.forget (gone);
    knownChains.forget (gone);
    knownPlugins.save();
    knownChains.save();
}

std::shared_ptr<IRackEffect> PluginHost::loadPlugin (SlotState& slot, std::string& error)
{
    if (! loadingEnabled)
    {
        error = "Non chargé : la dernière session s'est arrêtée brutalement.";
        return nullptr;
    }
    if (slot.plugin.format == "VST" && ! kVst2Supported)
    {
        error = "Cette version de REKA Advanced est compilée sans la prise en charge de VST2.";
        return nullptr;
    }
    const auto* found = knownPlugins.find (slot.plugin);
    if (found == nullptr)
    {
        error = "Introuvable sur cette machine. Installez-le, puis relancez l'analyse des plugins.";
        return nullptr;
    }
    const auto description = *found;

    // Témoin sur disque : si le plugin fait tomber l'application ici, il sera bloqué au prochain démarrage.
    loadingMarker.getParentDirectory().createDirectory();
    loadingMarker.replaceWithText (description.pluginFormatName + "\n" + description.fileOrIdentifier + "\n");
    std::shared_ptr<HostedPlugin> effect;
    juce::String message;
    try
    {
        if (auto instance = formats.createPluginInstance (description, 48000.0, 512, message))
        {
            effect = std::make_shared<HostedPlugin> (std::move (instance));
            if (! slot.pluginState.empty())
                effect->restoreState (slot.pluginState);
        }
    }
    catch (const std::exception& e)
    {
        effect.reset();
        message = juce::String::fromUTF8 (e.what());
    }
    catch (...)
    {
        effect.reset();
    }
    loadingMarker.deleteFile();

    if (effect == nullptr)
    {
        error = "Chargement refusé par le plugin." + (message.isEmpty() ? std::string() : " " + message.toStdString());
        return nullptr;
    }

    // La référence est complétée pour cette machine ; le chemin de l'autre OS est conservé.
    auto reference = slotFor (description).plugin;
    reference.windowsPath = slot.plugin.windowsPath;
    reference.linuxPath   = slot.plugin.linuxPath;
   #if JUCE_WINDOWS
    reference.windowsPath = description.fileOrIdentifier.toStdString();
   #else
    reference.linuxPath = description.fileOrIdentifier.toStdString();
   #endif
    slot.plugin = std::move (reference);
    return effect;
}
} // namespace c1202
