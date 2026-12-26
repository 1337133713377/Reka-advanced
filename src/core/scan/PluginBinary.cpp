#include "PluginBinary.h"

#include "core/util/Paths.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string_view>
#include <vector>

namespace c1202::scan
{
namespace
{
constexpr std::size_t kMaxTable = 4 << 20; // tables d'export : bien au-delà de ce qu'un vrai plugin contient

// Lectures bornées : aucune valeur du fichier n'est crue sur parole.
class Reader
{
public:
    explicit Reader (const std::filesystem::path& path) : in (path, std::ios::binary) {}

    bool read (std::uint64_t offset, std::size_t size, std::vector<char>& out)
    {
        if (! in || size == 0 || size > kMaxTable || offset > (std::uint64_t) INT64_MAX)
            return false;
        out.resize (size);
        in.clear();
        in.seekg ((std::streamoff) offset);
        in.read (out.data(), (std::streamsize) size);
        return in.gcount() == (std::streamsize) size;
    }

private:
    std::ifstream in;
};

// Entier petit-boutiste, comme sur tous les processeurs visés ici. Zéro hors limites.
template <typename T> T at (const std::vector<char>& data, std::size_t offset)
{
    T value {};
    if (offset <= data.size() && sizeof (T) <= data.size() - offset)
        std::memcpy (&value, data.data() + offset, sizeof (T));
    return value;
}

std::string_view textAt (const std::vector<char>& data, std::size_t offset)
{
    if (offset >= data.size())
        return {};
    const auto* start = data.data() + offset;
    const auto* end   = static_cast<const char*> (std::memchr (start, 0, data.size() - offset));
    return end == nullptr ? std::string_view() : std::string_view (start, (std::size_t) (end - start));
}

// Les VST2 d'avant la version 2.4 n'exportent que « main », comme bien d'autres programmes : ils n'exportent alors que lui, ou presque.
constexpr int kFewExports = 4;

void noteExport (PluginBinary& info, std::string_view name)
{
    info.vst2 = info.vst2 || name == "VSTPluginMain";
    info.vst3 = info.vst3 || name == "GetPluginFactory";
}

// --- Windows : format PE ---------------------------------------------------------------------
std::optional<PluginBinary> readPe (Reader& file, std::uint32_t headerAt)
{
    std::vector<char> header;
    if (! file.read (headerAt, 24, header) || std::memcmp (header.data(), "PE\0\0", 4) != 0)
        return std::nullopt;

    PluginBinary info;
    info.system = PluginBinary::System::windows;
    switch (at<std::uint16_t> (header, 4))
    {
        case 0x8664: info.machine = PluginBinary::Machine::x64; break;
        case 0x014c: info.machine = PluginBinary::Machine::x86; break;
        case 0xaa64: info.machine = PluginBinary::Machine::arm64; break;
        default: break;
    }
    const auto numSections = at<std::uint16_t> (header, 6), optionalSize = at<std::uint16_t> (header, 20);
    std::vector<char> optional, sections;
    if (optionalSize < 2 || ! file.read (headerAt + 24u, optionalSize, optional) || ! file.read (headerAt + 24u + optionalSize, numSections * std::size_t { 40 }, sections))
        return std::nullopt;

    // Répertoire des exports : son adresse en mémoire, à ramener à une place dans le fichier.
    const std::size_t directory = at<std::uint16_t> (optional, 0) == 0x20b ? 112 : 96;
    const auto exportsAt = at<std::uint32_t> (optional, directory), exportsSize = at<std::uint32_t> (optional, directory + 4);
    if (exportsAt == 0 || exportsSize < 40)
        return info; // n'exporte rien
    for (std::size_t s = 0; s < numSections; ++s)
    {
        const auto start = at<std::uint32_t> (sections, s * 40 + 12), rawSize = at<std::uint32_t> (sections, s * 40 + 16), rawAt = at<std::uint32_t> (sections, s * 40 + 20);
        if (exportsAt < start || exportsAt - start >= rawSize)
            continue;
        std::vector<char> table;
        if (! file.read (std::uint64_t { rawAt } + (exportsAt - start), std::min<std::size_t> ({ exportsSize, rawSize - (exportsAt - start), kMaxTable }), table))
            return std::nullopt;
        const auto count = at<std::uint32_t> (table, 24), namesAt = at<std::uint32_t> (table, 32);
        for (std::uint32_t i = 0; i < std::min<std::uint32_t> (count, 65536); ++i)
        {
            const auto name = textAt (table, std::size_t { at<std::uint32_t> (table, std::size_t { namesAt } - exportsAt + i * std::size_t { 4 }) } - exportsAt);
            noteExport (info, name);
            info.vst2 = info.vst2 || (count <= kFewExports && name == "main");
        }
        return info;
    }
    return std::nullopt;
}

// --- Linux : format ELF ----------------------------------------------------------------------
std::optional<PluginBinary> readElf (Reader& file, const std::vector<char>& header)
{
    if (at<std::uint8_t> (header, 4) != 2 || at<std::uint8_t> (header, 5) != 1) // 64 bits petit-boutiste ; le reste ne se charge pas
    {
        PluginBinary info;
        info.system  = PluginBinary::System::linux;
        info.machine = at<std::uint16_t> (header, 18) == 3 ? PluginBinary::Machine::x86 : PluginBinary::Machine::other;
        return info;
    }
    PluginBinary info;
    info.system = PluginBinary::System::linux;
    const auto machine = at<std::uint16_t> (header, 18);
    info.machine = machine == 62 ? PluginBinary::Machine::x64 : machine == 183 ? PluginBinary::Machine::arm64 : PluginBinary::Machine::other;

    const auto sectionsAt = at<std::uint64_t> (header, 40);
    const auto entrySize = at<std::uint16_t> (header, 58), numSections = at<std::uint16_t> (header, 60);
    std::vector<char> sections;
    if (entrySize < 64 || ! file.read (sectionsAt, std::size_t { entrySize } * numSections, sections))
        return std::nullopt;
    for (std::size_t s = 0; s < numSections; ++s)
    {
        const auto base = s * entrySize;
        if (at<std::uint32_t> (sections, base + 4) != 11) // table des symboles dynamiques
            continue;
        const auto names = std::size_t { at<std::uint32_t> (sections, base + 40) } * entrySize;
        std::vector<char> symbols, strings;
        if (! file.read (at<std::uint64_t> (sections, base + 24), (std::size_t) std::min<std::uint64_t> (at<std::uint64_t> (sections, base + 32), kMaxTable), symbols)
            || ! file.read (at<std::uint64_t> (sections, names + 24), (std::size_t) std::min<std::uint64_t> (at<std::uint64_t> (sections, names + 32), kMaxTable), strings))
            return std::nullopt;
        int count = 0;
        bool hasMain = false;
        for (std::size_t i = 0; i + 24 <= symbols.size(); i += 24)
        {
            if (at<std::uint16_t> (symbols, i + 6) == 0) // demandé à une autre bibliothèque
                continue;
            const auto name = textAt (strings, at<std::uint32_t> (symbols, i));
            noteExport (info, name);
            count  += at<std::uint8_t> (symbols, i + 4) >> 4 == 1 ? 1 : 0; // sans ce que le compilateur ajoute de lui-même
            hasMain = hasMain || name == "main";
        }
        info.vst2 = info.vst2 || (hasMain && count <= kFewExports); // Distrho, entre autres
        return info;
    }
    return info;
}

#if defined(_M_ARM64) || defined(__aarch64__)
constexpr auto kThisMachine = PluginBinary::Machine::arm64;
#else
constexpr auto kThisMachine = PluginBinary::Machine::x64;
#endif
#if defined(_WIN32)
constexpr auto kThisSystem = PluginBinary::System::windows;
#else
constexpr auto kThisSystem = PluginBinary::System::linux;
#endif

// Un programme d'un autre système ou d'un autre processeur ne se chargera jamais.
std::string whyForeign (const std::optional<PluginBinary>& info)
{
    if (! info)
        return "Fichier endommagé ou illisible.";
    if (info->system != kThisSystem)
        return info->system == PluginBinary::System::windows ? "Plugin Windows : il ne se charge pas sous Linux." : "Plugin Linux : il ne se charge pas sous Windows.";
    if (info->machine == PluginBinary::Machine::x86)
        return "Plugin 32 bits : non pris en charge. Installez sa version 64 bits si elle existe.";
    return info->runsHere() ? std::string() : "Prévu pour un autre processeur.";
}
} // namespace

bool PluginBinary::runsHere() const noexcept { return system == kThisSystem && machine == kThisMachine; }

std::optional<PluginBinary> readPluginBinary (const std::filesystem::path& path)
{
    Reader file (path);
    std::vector<char> header;
    if (! file.read (0, 64, header))
        return std::nullopt;
    if (header[0] == 'M' && header[1] == 'Z')
        return readPe (file, at<std::uint32_t> (header, 60));
    if (std::memcmp (header.data(), "\x7f" "ELF", 4) == 0)
        return readElf (file, header);
    return std::nullopt;
}

std::string vst3Problem (const std::filesystem::path& path)
{
    namespace fs = std::filesystem;
    std::error_code error;
    auto binary = path;
    if (fs::is_directory (path, error))
    {
        // Un dossier « X.vst3 » range un programme par système : Contents/x86_64-win, Contents/x86_64-linux...
        const bool arm = kThisMachine == PluginBinary::Machine::arm64, windows = kThisSystem == PluginBinary::System::windows;
        const auto folder = path / "Contents" / (std::string (windows ? (arm ? "arm64" : "x86_64") : arm ? "aarch64" : "x86_64") + (windows ? "-win" : "-linux"));
        binary.clear();
        for (fs::directory_iterator it (folder, error), end; ! error && it != end; it.increment (error))
            if (const auto extension = it->path().extension(); extension == (windows ? ".vst3" : ".so"))
                binary = it->path();
        if (binary.empty())
        {
            std::string others;
            error.clear();
            for (fs::directory_iterator it (path / "Contents", error), end; ! error && it != end; it.increment (error))
                if (const auto name = fromFoundPath (it->path().filename()); name.find ('-') != std::string::npos || name == "MacOS")
                    others += (others.empty() ? "" : ", ") + name;
            return others.empty() ? (arm ? std::string() : "Plugin incomplet : son programme est absent.") : arm && windows ? std::string() : "Prévu pour un autre système (" + others + ").";
        }
    }
    const auto info = readPluginBinary (binary);
    if (auto problem = whyForeign (info); ! problem.empty())
        return problem;
    return info->vst3 ? std::string() : "Ce fichier porte le nom d'un VST3, mais n'en est pas un.";
}

std::string vst2Problem (const std::filesystem::path& path) { return whyForeign (readPluginBinary (path)); }
} // namespace c1202::scan
