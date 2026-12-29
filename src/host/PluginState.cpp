#include "PluginState.h"

#include "core/util/Base64.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <algorithm>
#include <cstring>

namespace c1202
{
namespace
{
std::uint32_t u32 (std::string_view data, std::size_t at)
{
    std::uint32_t value = 0;
    if (at + 4 <= data.size())
        std::memcpy (&value, data.data() + at, 4);
    return value;
}

std::string encode (const juce::MemoryBlock& block) { return toBase64 ({ static_cast<const char*> (block.getData()), block.getSize() }); }

// VST3 : l'état du composant et celui du contrôleur, dans l'enveloppe de JUCE.
std::string vst3State (std::string_view data)
{
    const auto part = [&data] (std::size_t& at) -> std::string_view
    {
        const std::size_t size = u32 (data, at);
        at = std::min (at + 4, data.size());
        const auto text = data.substr (at, size);
        at += text.size();
        return text.size() == size ? text : std::string_view();
    };
    std::size_t at = 4;
    const auto component = part (at), controller = part (at);
    if (component.empty())
        return {};
    juce::XmlElement xml ("VST3PluginState");
    for (const auto& [name, content] : { std::pair { "IComponent", component }, std::pair { "IEditController", controller } })
        if (! content.empty())
            xml.createNewChildElement (name)->addTextElement (juce::MemoryBlock (content.data(), content.size()).toBase64Encoding());
    juce::MemoryBlock block;
    juce::AudioProcessor::copyXmlToBinary (xml, block);
    return encode (block);
}

// VST2 : un fichier FXB ou FXP en mémoire, grand-boutiste, comme en échangent les hôtes.
std::string vst2State (std::string_view data, int uid)
{
    juce::MemoryBlock block;
    {
        juce::MemoryOutputStream out (block, false);
        const auto header = [&out, uid] (const char* kind, std::size_t rest, int count)
        {
            out.write ("CcnK", 4);
            out.writeIntBigEndian ((int) rest + 20); // ce qui suit cette taille
            out.write (kind, 4);
            for (const int value : { 1, uid, 1, count })
                out.writeIntBigEndian (value);
        };
        if (data.starts_with ("RKC2"))
        {
            const auto chunk = data.substr (4);
            header ("FBCh", 128 + 4 + chunk.size(), 1);
            out.writeRepeatedByte (0, 128);
            out.writeIntBigEndian ((int) chunk.size());
            out.write (chunk.data(), chunk.size());
        }
        else // valeur de chaque paramètre
        {
            const auto count = (int) std::min<std::size_t> (u32 (data, 8), (data.size() - std::min<std::size_t> (12, data.size())) / 4);
            header ("FxCk", 28 + (std::size_t) count * 4, count);
            out.writeRepeatedByte (0, 28);
            for (int i = 0; i < count; ++i)
                out.writeIntBigEndian ((int) u32 (data, 12 + (std::size_t) i * 4)); // les mêmes octets, dans l'autre sens
        }
    }
    return encode (block);
}

std::uint32_t bigEndian (std::string_view data, std::size_t at) { return juce::ByteOrder::swap (u32 (data, at)); }

void append (std::vector<std::uint8_t>& out, std::string_view text) { out.insert (out.end(), text.begin(), text.end()); }
void append (std::vector<std::uint8_t>& out, std::uint32_t value) { append (out, std::string_view (reinterpret_cast<const char*> (&value), 4)); }

std::optional<std::vector<std::uint8_t>> fromFxb (std::string_view data)
{
    constexpr std::size_t kSetHeader = 156, kProgramHeader = 56;
    std::vector<std::uint8_t> out;
    const auto kind = data.substr (8, 4);
    if (kind == "FBCh" && data.size() >= kSetHeader + 4)
    {
        const std::size_t size = bigEndian (data, kSetHeader);
        if (size > data.size() - kSetHeader - 4)
            return std::nullopt;
        append (out, "RKC2");
        append (out, data.substr (kSetHeader + 4, size));
        return out;
    }
    if (kind != "FxBk" && kind != "FxCk")
        return std::nullopt;

    // Une banque : JUCE revient au premier programme ; on ne garde que lui. Un programme seul : celui en cours.
    const bool bank = kind == "FxBk";
    if (bank && data.size() < kSetHeader)
        return std::nullopt;
    const auto program = bank ? data.substr (kSetHeader) : data;
    const std::size_t count = bigEndian (program, 24);
    if (program.size() < kProgramHeader || count > (program.size() - kProgramHeader) / 4)
        return std::nullopt;
    append (out, "RKP2");
    append (out, bank ? 0u : ~0u);
    append (out, (std::uint32_t) count);
    for (std::size_t i = 0; i < count; ++i)
        append (out, bigEndian (program, kProgramHeader + i * 4));
    return out;
}
} // namespace

std::string sceneStateOf (std::string_view state, int vst2Uid)
{
    if (state.starts_with ("RK31"))
        return vst3State (state);
    return state.starts_with ("RKC2") || state.starts_with ("RKP2") ? vst2State (state, vst2Uid) : std::string();
}

std::optional<std::vector<std::uint8_t>> rekaStateOf (const std::string& sceneState)
{
    const auto data = fromBase64 (sceneState);
    if (! data || data->size() < 28)
        return std::nullopt;
    if (data->starts_with ("CcnK"))
        return fromFxb (*data);

    const auto xml = juce::AudioProcessor::getXmlFromBinary (data->data(), (int) data->size());
    if (xml == nullptr || ! xml->hasTagName ("VST3PluginState"))
        return std::nullopt;
    std::vector<std::uint8_t> out;
    append (out, "RK31");
    for (const auto* name : { "IComponent", "IEditController" })
    {
        juce::MemoryBlock block;
        if (const auto* part = xml->getChildByName (name); part != nullptr && ! block.fromBase64Encoding (part->getAllSubText()))
            return std::nullopt;
        append (out, (std::uint32_t) block.getSize());
        append (out, std::string_view (static_cast<const char*> (block.getData()), block.getSize()));
    }
    return out;
}
} // namespace c1202
