#include "Shortcut.h"

#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace c1202::scan
{
std::optional<std::filesystem::path> readShortcut (const std::filesystem::path& path)
{
    std::ifstream in (path, std::ios::binary);
    std::vector<char> data (64 * 1024);
    in.read (data.data(), (std::streamsize) data.size());
    data.resize ((std::size_t) in.gcount());

    const auto number = [&data] (std::size_t offset, std::size_t bytes) -> std::uint32_t
    {
        std::uint32_t value = 0;
        if (offset > data.size() || bytes > data.size() - offset)
            return 0;
        std::memcpy (&value, data.data() + offset, bytes);
        return value;
    };
    constexpr std::uint32_t kHeader = 0x4c, kHasTargetList = 1, kHasLocation = 2, kIsLocal = 1;
    const auto flags = number (20, 4);
    if (number (0, 4) != kHeader || (flags & kHasLocation) == 0)
        return std::nullopt;

    const std::size_t location = kHeader + ((flags & kHasTargetList) != 0 ? 2 + number (kHeader, 2) : 0);
    if (location + 28 > data.size() || (number (location + 8, 4) & kIsLocal) == 0)
        return std::nullopt;

    const auto ansi = [&] (std::size_t field)
    {
        std::string text;
        for (auto i = location + number (location + field, 4); i < data.size() && data[i] != 0; ++i)
            text += data[i];
        return std::filesystem::path (text);
    };
    const auto wide = [&] (std::size_t field)
    {
        std::u16string text;
        for (auto i = location + number (location + field, 4); i + 1 < data.size() && number (i, 2) != 0; i += 2)
            text += (char16_t) number (i, 2);
        return std::filesystem::path (text);
    };
    const bool unicode = number (location + 4, 4) >= 0x24;
    auto target = unicode ? wide (28) : ansi (16);
    target += unicode ? wide (32) : ansi (24); // fin du chemin, séparée quand le dossier est partagé
    return target.empty() ? std::nullopt : std::optional (target);
}
} // namespace c1202::scan
