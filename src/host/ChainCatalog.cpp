#include "ChainCatalog.h"

#include "RekaArchive.h"

namespace c1202
{
namespace
{
juce::String utf8 (const std::string& text) { return juce::String::fromUTF8 (text.c_str()); }
} // namespace

ChainCatalog::ChainCatalog (juce::File storageFile) : storage (std::move (storageFile)) { load(); }

scan::FileKind ChainCatalog::kindOf (const juce::String& path)
{
    return path.endsWithIgnoreCase (".rekafx") ? scan::FileKind::rekafx : path.endsWithIgnoreCase (".rpp") ? scan::FileKind::rpp : scan::FileKind::reka;
}

ChainCatalog::Entry ChainCatalog::read (const juce::File& file)
{
    Entry entry { file.getFullPathName(), file.getLastModificationTime().toMilliseconds(), {}, {} };
    auto result = loadRekaFile (file);
    if (! result)
        entry.problem = utf8 (result.error);
    else
        entry.document = std::move (*result.document);
    for (auto& strip : entry.document.strips)
        for (auto& effect : strip.effects)
            effect.state.clear();
    return entry;
}

void ChainCatalog::store (std::vector<Entry> entries)
{
    for (auto& e : entries)
    {
        const auto path = e.path;
        files[path] = std::move (e);
        ++changes;
    }
}

void ChainCatalog::forget (const juce::StringArray& paths)
{
    for (const auto& path : paths)
        changes += (std::uint32_t) files.erase (path);
}

std::map<juce::String, juce::int64> ChainCatalog::stamps() const
{
    std::map<juce::String, juce::int64> result;
    for (const auto& [path, entry] : files)
        result[path] = entry.stamp;
    return result;
}

void ChainCatalog::load()
{
    const auto xml = juce::parseXML (storage);
    if (xml == nullptr || ! xml->hasTagName ("CHAIN_CATALOG"))
        return;
    const auto text = [] (const juce::XmlElement* node, const char* name) { return node->getStringAttribute (name).toStdString(); };
    for (const auto* node : xml->getChildWithTagNameIterator ("FILE"))
    {
        Entry entry { node->getStringAttribute ("path"), node->getStringAttribute ("stamp").getLargeIntValue(), node->getStringAttribute ("problem"), {} };
        auto& doc = entry.document;
        doc.isBackup = node->getBoolAttribute ("backup");
        doc.isScene  = node->getBoolAttribute ("scene");
        doc.isProject = node->getBoolAttribute ("project");
        doc.name     = text (node, "name");
        doc.version  = text (node, "version");
        doc.created  = text (node, "created");
        doc.host     = text (node, "host");
        for (const auto* note : node->getChildWithTagNameIterator ("NOTE"))
            doc.notes.push_back (text (note, "text"));
        for (const auto* s : node->getChildWithTagNameIterator ("STRIP"))
        {
            reka::Strip strip { text (s, "name"), s->getIntAttribute ("strip", kUnassigned), s->getBoolAttribute ("on", true), {}, s->getBoolAttribute ("master") };
            for (const auto* e : s->getChildWithTagNameIterator ("EFFECT"))
            {
                reka::Effect effect;
                effect.kind       = text (e, "kind");
                effect.name       = text (e, "name");
                effect.vendor     = text (e, "vendor");
                effect.file       = text (e, "file");
                effect.uid        = text (e, "uid");
                effect.alias      = text (e, "alias");
                effect.enabled    = e->getBoolAttribute ("on", true);
                effect.instrument = e->getBoolAttribute ("instrument");
                strip.effects.push_back (std::move (effect));
            }
            doc.strips.push_back (std::move (strip));
        }
        const auto path = entry.path;
        files[path] = std::move (entry);
    }
}

void ChainCatalog::save()
{
    if (saved == changes)
        return;
    saved = changes;
    juce::XmlElement xml ("CHAIN_CATALOG");
    for (const auto& [path, entry] : files)
    {
        const auto& doc = entry.document;
        auto* node = xml.createNewChildElement ("FILE");
        node->setAttribute ("path", path);
        node->setAttribute ("stamp", juce::String (entry.stamp));
        if (entry.problem.isNotEmpty())
            node->setAttribute ("problem", entry.problem);
        node->setAttribute ("backup", doc.isBackup ? 1 : 0);
        if (doc.isScene)
            node->setAttribute ("scene", 1);
        if (doc.isProject)
            node->setAttribute ("project", 1);
        for (const auto& [name, value] : { std::pair { "name", &doc.name }, { "version", &doc.version }, { "created", &doc.created }, { "host", &doc.host } })
            node->setAttribute (name, utf8 (*value));
        for (const auto& note : doc.notes)
            node->createNewChildElement ("NOTE")->setAttribute ("text", utf8 (note));
        for (const auto& strip : doc.strips)
        {
            auto* s = node->createNewChildElement ("STRIP");
            s->setAttribute ("name", utf8 (strip.name));
            s->setAttribute ("strip", strip.strip);
            s->setAttribute ("on", strip.enabled ? 1 : 0);
            if (strip.isMaster)
                s->setAttribute ("master", 1);
            for (const auto& effect : strip.effects)
            {
                auto* e = s->createNewChildElement ("EFFECT");
                for (const auto& [name, value] : { std::pair { "kind", &effect.kind }, { "name", &effect.name }, { "vendor", &effect.vendor }, { "file", &effect.file }, { "uid", &effect.uid }, { "alias", &effect.alias } })
                    if (! value->empty())
                        e->setAttribute (name, utf8 (*value));
                e->setAttribute ("on", effect.enabled ? 1 : 0);
                if (effect.instrument)
                    e->setAttribute ("instrument", 1);
            }
        }
    }
    storage.getParentDirectory().createDirectory();
    xml.writeTo (storage); // passe par un fichier temporaire
}
} // namespace c1202
