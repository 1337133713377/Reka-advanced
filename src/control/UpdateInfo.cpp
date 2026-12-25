#include "UpdateInfo.h"

#include <nlohmann/json.hpp>

#include <algorithm>

namespace c1202
{
namespace
{
constexpr std::size_t kMaxProgramBytes = 500u << 20; // garde-fou : une description fausse ne remplit pas la mémoire

std::string describeBuild (const std::string& version, int build) { return version + (build > 0 ? " (build " + std::to_string (build) + ")" : ""); }
} // namespace

std::string BuildInfo::describe() const { return describeBuild (version, build); }
std::string UpdateInfo::describe() const { return describeBuild (version, build); }

std::string BuildInfo::descriptionUrl() const
{
   #ifdef _WIN32
    return feed + "version.json";
   #else
    return feed + "version-linux.json";
   #endif
}

std::optional<UpdateInfo> UpdateInfo::fromJson (std::string_view text, const std::string& feed)
{
    const auto root = nlohmann::json::parse (text, nullptr, false);
    if (! root.is_object())
        return std::nullopt;
    const auto word = [&root] (const char* key)
    {
        const auto it = root.find (key);
        return it != root.end() && it->is_string() ? it->get<std::string>() : std::string();
    };
    const auto number = [&root] (const char* key) -> std::size_t
    {
        const auto it = root.find (key);
        return it != root.end() && it->is_number_unsigned() ? it->get<std::size_t>() : 0;
    };

    UpdateInfo u;
    u.version = word ("version");
    const auto file = word ("file"); // un nom, pas une adresse : le programme ne peut venir que de `feed`
    u.url     = feed + file;
    u.sha256  = word ("sha256");
    u.notes   = word ("notes");
    u.size    = number ("size");
    std::transform (u.sha256.begin(), u.sha256.end(), u.sha256.begin(), [] (char c) { return c >= 'A' && c <= 'F' ? (char) (c + 32) : c; });
    const auto build = number ("build");
    if (u.version.empty() || build == 0 || build > 1000000000 || u.size == 0 || u.size > kMaxProgramBytes
        || u.sha256.size() != 64 || u.sha256.find_first_not_of ("0123456789abcdef") != std::string::npos
        || feed.empty() || file.empty() || file.find_first_of ("/\\?#%") != std::string::npos)
        return std::nullopt;
    u.build = (int) build;
    return u;
}
} // namespace c1202
