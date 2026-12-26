// Chemins en UTF-8, comme partout dans le projet.
#pragma once

#include <exception>
#include <filesystem>
#include <string>

namespace c1202
{
inline std::filesystem::path toPath (const std::string& utf8) { return std::filesystem::path (std::u8string (utf8.begin(), utf8.end())); }
inline std::string fromPath (const std::filesystem::path& p)
{
    const auto text = p.u8string();
    return { text.begin(), text.end() };
}

inline bool isUtf8 (const std::string& text)
{
    for (std::size_t i = 0; i < text.size();)
    {
        const auto c = (unsigned char) text[i];
        const std::size_t extra = c < 0x80 ? 0 : c >= 0xc2 && c < 0xe0 ? 1 : c >= 0xe0 && c < 0xf0 ? 2 : c >= 0xf0 && c < 0xf5 ? 3 : 4;
        if (extra == 4 || i + extra >= text.size())
            return false;
        for (std::size_t k = 1; k <= extra; ++k)
            if (((unsigned char) text[i + k] & 0xc0) != 0x80)
                return false;
        i += extra + 1;
    }
    return true;
}

// Pour un fichier trouvé sur le disque : son nom peut être invalide. Vide dans ce cas, il ne pourrait pas être rouvert.
inline std::string fromFoundPath (const std::filesystem::path& p)
{
    try
    {
        auto text = fromPath (p);
        return isUtf8 (text) ? text : std::string();
    }
    catch (const std::exception&)
    {
        return {};
    }
}
} // namespace c1202
