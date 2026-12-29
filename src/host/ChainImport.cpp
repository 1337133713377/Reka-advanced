#include "ChainImport.h"

#include "PluginState.h"
#include "core/util/Base64.h"
#include "core/util/TextFold.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace c1202
{
namespace
{
juce::String utf8 (const std::string& text) { return juce::String::fromUTF8 (text.c_str()); }

// Identifiant que JUCE tire de la classe d'un VST3 : un condensé de ses quatre entiers.
int juceId (const std::array<std::uint8_t, 16>& b, bool comOrder)
{
    const auto word = [&b] (int i0, int i1, int i2, int i3) { return (std::uint32_t) b[(size_t) i0] << 24 | (std::uint32_t) b[(size_t) i1] << 16 | (std::uint32_t) b[(size_t) i2] << 8 | b[(size_t) i3]; };
    const std::array<std::uint32_t, 4> words { comOrder ? word (3, 2, 1, 0) : word (0, 1, 2, 3), comOrder ? word (5, 4, 7, 6) : word (4, 5, 6, 7), word (8, 9, 10, 11), word (12, 13, 14, 15) };
    std::uint32_t value = 0;
    for (const auto w : words)
        value = value * 31 + w;
    return (int) value;
}

// Un même VST3 s'écrit de deux façons selon le système qui l'a lu : les deux sont essayées.
std::vector<int> idsOf (const reka::Effect& effect)
{
    const auto uid = utf8 (effect.uid);
    if (effect.kind == "VST2")
        return uid.isNotEmpty() && uid.containsOnly ("-0123456789") ? std::vector<int> { (int) uid.getLargeIntValue() } : std::vector<int>();
    if (uid.length() != 32 || ! uid.containsOnly ("0123456789abcdefABCDEF"))
        return {};
    std::array<std::uint8_t, 16> bytes {};
    for (int i = 0; i < 16; ++i)
        bytes[(size_t) i] = (std::uint8_t) uid.substring (i * 2, i * 2 + 2).getHexValue32();
    return { juceId (bytes, false), juceId (bytes, true) };
}

const char* formatOf (const reka::Effect& effect) { return effect.kind == "VST3" ? "VST3" : "VST"; }

// Nom de fichier sans extension, comparable : REAPER remplace parfois les espaces par « _ ».
std::string fileKey (std::string_view name)
{
    if (const auto dot = name.rfind ('.'); dot != std::string_view::npos && dot > 0)
        name = name.substr (0, dot);
    std::string key;
    for (const char c : foldText (name))
        if (c == ' ' || c == '_' || c == '-')
            key += key.empty() || key.back() == '_' ? "" : "_";
        else
            key += c;
    return key;
}

std::string hostState (const reka::Effect& effect, int uid)
{
    const auto data = fromBase64 (effect.state);
    if (! data)
        return {};
    return data->starts_with ("RK31") == (effect.kind == "VST3") ? sceneStateOf (*data, uid) : std::string();
}
} // namespace

ChainImporter::ChainImporter (const PluginCatalog& catalog)
{
    catalog.forEachPlugin ([this] (const juce::PluginDescription& p)
    {
        plugins.push_back ({ &p, fileKey (reka::fileNameOf (p.fileOrIdentifier.toStdString())), foldText (p.name.toStdString()), foldText (p.descriptiveName.toStdString()), foldText (p.manufacturerName.toStdString()) });
        const auto& known = plugins.back();
        const auto add = [&] (const std::string& key) { byKey.emplace (p.pluginFormatName.toStdString() + key, plugins.size() - 1); };
        add ("#" + std::to_string (p.uniqueId));
        if (p.deprecatedUid != 0 && p.deprecatedUid != p.uniqueId)
            add ("#" + std::to_string (p.deprecatedUid));
        add ("/" + known.file);
        add ("=" + known.name);
        if (known.longName != known.name)
            add ("=" + known.longName);
    });
}

const juce::PluginDescription* ChainImporter::findInstalled (const reka::Effect& effect) const
{
    const auto name = foldText (effect.name), vendor = foldText (effect.vendor);
    const auto best = [&] (const std::string& key, auto score) -> const juce::PluginDescription*
    {
        const juce::PluginDescription* found = nullptr;
        int highest = 0;
        for (auto [it, end] = byKey.equal_range (formatOf (effect) + key); it != end; ++it)
            if (const int s = score (plugins[it->second]); s > highest)
            {
                highest = s;
                found = plugins[it->second].plugin;
            }
        return found;
    };
    const auto sameName = [&] (const Known& k) { return k.name == name || k.longName == name; };
    for (const int id : idsOf (effect))
        if (const auto* found = best ("#" + std::to_string (id), [] (const Known&) { return 1; }))
            return found;
    if (const auto file = fileKey (effect.file); ! file.empty())
        if (const auto* found = best ("/" + file, [&] (const Known& k) { return sameName (k) ? 2 : 1; })) // un fichier contient parfois plusieurs plugins
            return found;
    return best ("=" + name, [&] (const Known& k) { return vendor.empty() || k.maker == vendor ? 1 : 0; });
}

EffectPresence ChainImporter::presenceOf (const reka::Effect& effect) const
{
    if (! effect.isPlugin())
        return EffectPresence::unsupported;
    return findInstalled (effect) != nullptr ? EffectPresence::ready : EffectPresence::missing;
}

ImportedEffect ChainImporter::effect (const reka::Effect& effect) const
{
    ImportedEffect result;
    if (! effect.isPlugin())
        return result;
    result.presence    = presenceOf (effect);
    result.slot.kind   = SlotState::Kind::plugin;
    result.slot.bypass = ! effect.enabled;
    const auto ids = idsOf (effect);
    int uid = ids.empty() ? 0 : ids.front();
    if (const auto* found = findInstalled (effect))
    {
        uid = found->uniqueId;
        result.slot.plugin = PluginCatalog::referenceTo (*found);
    }
    else
    {
        result.slot.plugin.format       = formatOf (effect);
        result.slot.plugin.name         = effect.name;
        result.slot.plugin.manufacturer = effect.vendor;
        result.slot.plugin.uid          = uid != 0 ? juce::String::toHexString (uid).toStdString() : std::string();
    }
    result.slot.pluginState = hostState (effect, uid);
    return result;
}

RackState ChainImporter::rack (const reka::Strip& strip) const
{
    RackState rack;
    rack.bypass = ! strip.enabled;
    for (const auto& e : strip.effects)
        if (e.isPlugin())
            rack.slots.push_back (effect (e).slot);
    return rack;
}
} // namespace c1202
