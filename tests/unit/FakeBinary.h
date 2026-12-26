// Programmes minimaux, juste assez pour porter des points d'entrée : de quoi essayer l'analyse sans vrai plugin.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace c1202::test
{
class Bytes
{
public:
    explicit Bytes (size_t size) : data (size) {}
    template <typename T> Bytes& put (size_t offset, T value) // dans ce qui existe déjà
    {
        std::memcpy (&data.at (offset + sizeof (T) - 1) - (sizeof (T) - 1), &value, sizeof (T));
        return *this;
    }
    size_t append (const std::string& text) // rend la place du texte
    {
        const auto at = data.size();
        data.resize (at + text.size() + 1);
        std::copy (text.begin(), text.end(), data.begin() + (std::ptrdiff_t) at);
        return at;
    }
    std::vector<char> data;
};

inline std::vector<char> fakePe (const std::vector<std::string>& exports, uint16_t machine = 0x8664)
{
    constexpr uint32_t kSection = 0x200, kAddress = 0x1000;
    Bytes b (kSection + 40 + exports.size() * 4);
    b.put<uint16_t> (0, 0x5a4d).put<uint32_t> (60, 64);
    b.put<uint32_t> (64, 0x4550).put<uint16_t> (68, machine).put<uint16_t> (70, 1).put<uint16_t> (84, 240);
    const uint32_t names = kAddress + 40;
    b.put<uint32_t> (kSection + 24, (uint32_t) exports.size()).put<uint32_t> (kSection + 32, names);
    for (size_t i = 0; i < exports.size(); ++i)
    {
        const auto at = b.append (exports[i]);
        b.put<uint32_t> (kSection + 40 + i * 4, (uint32_t) at - kSection + kAddress);
    }
    const auto size = (uint32_t) b.data.size() - kSection;
    b.put<uint16_t> (88, 0x20b).put<uint32_t> (88 + 112, kAddress).put<uint32_t> (88 + 116, size);
    b.put<uint32_t> (88 + 240 + 12, kAddress).put<uint32_t> (88 + 240 + 16, size).put<uint32_t> (88 + 240 + 20, kSection);
    return b.data;
}

inline std::vector<char> fakeElf (const std::vector<std::string>& exports, uint16_t machine = 62)
{
    constexpr size_t kSections = 64, kSymbols = kSections + 3 * 64;
    Bytes b (kSymbols + (exports.size() + 1) * 24);
    std::memcpy (b.data.data(), "\x7f" "ELF\x02\x01\x01", 7);
    b.put<uint16_t> (18, machine).put<uint64_t> (40, kSections).put<uint16_t> (58, 64).put<uint16_t> (60, 3);
    const auto strings = b.append ({});
    for (size_t i = 0; i < exports.size(); ++i)
    {
        const auto at = b.append (exports[i]);
        b.put<uint32_t> (kSymbols + (i + 1) * 24, (uint32_t) (at - strings)).put<uint8_t> (kSymbols + (i + 1) * 24 + 4, 0x12).put<uint16_t> (kSymbols + (i + 1) * 24 + 6, 1);
    }
    b.put<uint32_t> (kSections + 64 + 4, 11).put<uint64_t> (kSections + 64 + 24, kSymbols).put<uint64_t> (kSections + 64 + 32, (exports.size() + 1) * 24).put<uint32_t> (kSections + 64 + 40, 2);
    b.put<uint32_t> (kSections + 128 + 4, 3).put<uint64_t> (kSections + 128 + 24, strings).put<uint64_t> (kSections + 128 + 32, b.data.size() - strings);
    return b.data;
}

// Pour le système où tournent les tests.
#if defined(_WIN32)
inline constexpr const char* kLibraryExtension = ".dll";
inline std::vector<char> fakeLibrary (const std::vector<std::string>& exports) { return fakePe (exports); }
#else
inline constexpr const char* kLibraryExtension = ".so";
inline std::vector<char> fakeLibrary (const std::vector<std::string>& exports) { return fakeElf (exports); }
#endif

inline void writeFile (const std::filesystem::path& path, const std::vector<char>& data = {})
{
    std::filesystem::create_directories (path.parent_path());
    std::ofstream (path, std::ios::binary).write (data.data(), (std::streamsize) data.size());
}

// Dossier temporaire, effacé à la fin du test.
struct TemporaryFolder
{
    explicit TemporaryFolder (const std::string& name) : path (std::filesystem::canonical (std::filesystem::temp_directory_path()) / ("reka-" + name + "-" + std::to_string (std::hash<std::string>() (name) & 0xffff)))
    {
        std::filesystem::remove_all (path);
        std::filesystem::create_directories (path);
    }
    ~TemporaryFolder()
    {
        std::error_code ignored;
        std::filesystem::remove_all (path, ignored);
    }
    std::filesystem::path path;
};
} // namespace c1202::test
