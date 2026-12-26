#include "ScanFilter.h"

#include <algorithm>
#include <array>
#include <string>

namespace c1202::scan
{
namespace
{
using Char = std::filesystem::path::value_type;

constexpr Char lower (Char c) { return c >= 'A' && c <= 'Z' ? (Char) (c + ('a' - 'A')) : c; }

bool endsWith (NameView name, std::string_view ending)
{
    if (name.size() <= ending.size()) // « .vst3 » tout court n'est pas un plugin
        return false;
    const auto tail = name.substr (name.size() - ending.size());
    return std::equal (tail.begin(), tail.end(), ending.begin(), [] (Char a, char b) { return lower (a) == (Char) b; });
}

// Triés : la recherche est dichotomique.
constexpr auto kAlways = std::to_array<std::string_view> ({ "$recycle.bin", ".git", ".hg", ".svn", ".trash", "__pycache__", "lost+found", "node_modules", "system volume information" });

constexpr auto kSystem = std::to_array<std::string_view> ({
    "$windows.~bt", "$windows.~ws", ".android", ".cache", ".cargo", ".conda", ".docker", ".gradle", ".idea", ".ivy2", ".m2", ".npm", ".nuget", ".nvm", ".pnpm-store", ".pyenv",
    ".rustup", ".snapshots", ".thumbnails", ".tox", ".venv", ".vs", ".vscode", ".vscode-server", ".yarn", "cache", "cache_data", "cacheddata", "caches", "cachestorage", "code cache",
    "crashpad", "crashdumps", "dist-packages", "gpucache", "inetcache", "shadercache", "site-packages", "temporary internet files", "winsxs" });

// Du disque vers le bas ; « * » vaut un dossier quelconque.
constexpr auto kPaths = std::to_array<std::string_view> ({
   #if defined(_WIN32)
    "windows", "windows.old", "windows.old.000", "recovery", "perflogs", "msocache", "config.msi", "boot", "efi", "documents and settings",
    "programdata/microsoft", "programdata/package cache", "programdata/packages", "programdata/application data",
    "program files/windowsapps", "program files/windows defender", "program files/windows kits", "program files (x86)/windows kits",
    "program files/dotnet", "program files (x86)/dotnet", "program files (x86)/reference assemblies", "program files (x86)/microsoft sdks",
    "users/all users", "users/default", "users/*/application data", "users/*/local settings",
    "users/*/appdata/local/temp", "users/*/appdata/local/microsoft", "users/*/appdata/local/packages", "users/*/appdata/local/application data", "users/*/appdata/roaming/microsoft",
   #else
    "proc", "sys", "dev", "run", "tmp", "boot", "snap",
    "lib/modules", "lib/firmware", "usr/include", "usr/src", "usr/lib/modules", "usr/lib/firmware", "usr/lib/debug",
    "usr/share/doc", "usr/share/fonts", "usr/share/help", "usr/share/icons", "usr/share/locale", "usr/share/man",
    "var/cache", "var/log", "var/tmp", "var/spool",
    "var/lib/apt", "var/lib/containerd", "var/lib/containers", "var/lib/docker", "var/lib/dpkg", "var/lib/flatpak/repo", "var/lib/libvirt", "var/lib/lxcfs", "var/lib/snapd",
   #endif
});

static_assert (std::ranges::is_sorted (kAlways));
static_assert (std::ranges::all_of (kPaths, [] (std::string_view p) { return std::ranges::count (p, '/') < kDeepestSkippedPath; }));

template <size_t N> bool contains (const std::array<std::string_view, N>& sorted, NameView name)
{
    std::array<char, 32> text {};
    if (name.size() > text.size())
        return false;
    for (size_t i = 0; i < name.size(); ++i)
    {
        const auto c = lower (name[i]);
        if (c <= 0 || c > 126) // aucun de ces noms n'a d'accent
            return false;
        text[i] = (char) c;
    }
    return std::ranges::binary_search (sorted, std::string_view (text.data(), name.size()));
}

constexpr auto sorted (auto list)
{
    std::ranges::sort (list);
    return list;
}
constexpr auto kSystemSorted = sorted (kSystem);
} // namespace

std::optional<FileKind> kindOf (NameView name, bool isFolder)
{
    if (endsWith (name, ".vst3"))
        return FileKind::vst3;
    if (isFolder)
        return std::nullopt;
    if (endsWith (name, ".reka"))
        return FileKind::reka;
    if (endsWith (name, ".rekafx"))
        return FileKind::rekafx;
    if (endsWith (name, ".rpp"))
        return FileKind::rpp;
   #if defined(_WIN32)
    if (endsWith (name, ".dll"))
   #else
    if (endsWith (name, ".so"))
   #endif
        return FileKind::vst2;
    return std::nullopt;
}

bool isSkippedName (NameView name, bool wholeComputer)
{
    static constexpr Char trash[] { '.', 'T', 'r', 'a', 's', 'h', '-' }; // « .Trash-1000 », à la racine d'une clé USB
    return contains (kAlways, name) || (wholeComputer && contains (kSystemSorted, name)) || name.starts_with (NameView (trash, std::size (trash)));
}

bool isSkippedPath (const std::filesystem::path& relative)
{
    const auto matches = [&relative] (std::string_view pattern)
    {
        for (const auto& part : relative)
        {
            if (pattern.empty())
                return false; // plus profond que le motif : son dossier parent aurait déjà été écarté
            const auto slash = pattern.find ('/');
            const auto wanted = pattern.substr (0, slash);
            const NameView name = part.native();
            if (wanted != "*" && ! std::equal (name.begin(), name.end(), wanted.begin(), wanted.end(), [] (Char a, char b) { return lower (a) == (Char) b; }))
                return false;
            pattern = slash == std::string_view::npos ? std::string_view() : pattern.substr (slash + 1);
        }
        return pattern.empty();
    };
    return ! relative.empty() && std::ranges::any_of (kPaths, matches);
}

bool isLeftAside (const std::filesystem::path& folder)
{
    std::filesystem::path sofar;
    int depth = 0;
    for (const auto& part : folder.relative_path())
    {
        sofar /= part;
        if (isSkippedName (part.native(), true) || (depth++ < kDeepestSkippedPath && isSkippedPath (sofar)))
            return true;
    }
    return false;
}
} // namespace c1202::scan
