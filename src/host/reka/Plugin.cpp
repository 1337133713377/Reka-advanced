#include "Plugin.h"

namespace c1202::native
{
std::wstring widen (const std::string& utf8)
{
    if (utf8.empty())
        return {};
    const int n = MultiByteToWideChar (CP_UTF8, 0, utf8.data(), (int) utf8.size(), nullptr, 0);
    std::wstring out ((size_t) n, L'\0');
    MultiByteToWideChar (CP_UTF8, 0, utf8.data(), (int) utf8.size(), out.data(), n);
    return out;
}

std::string fileStem (const std::string& path)
{
    const auto slash = path.find_last_of ("/\\");
    const auto name  = slash == std::string::npos ? path : path.substr (slash + 1);
    const auto dot   = name.find_last_of ('.');
    return dot == std::string::npos ? name : name.substr (0, dot);
}

std::unique_ptr<Plugin> loadPlugin (const PluginDesc& desc, std::string& error)
{
    return desc.format == "VST3" ? loadVst3 (desc, error) : loadVst2 (desc, error);
}
} // namespace c1202::native
