// Base64 standard (RFC 4648), pour les réglages de plugins rangés dans des fichiers texte.
#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace c1202
{
inline std::string toBase64 (std::string_view data)
{
    static constexpr char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve ((data.size() + 2) / 3 * 4);
    for (std::size_t i = 0; i < data.size(); i += 3)
    {
        const auto byte = [&] (std::size_t k) { return i + k < data.size() ? (unsigned) (unsigned char) data[i + k] : 0u; };
        const unsigned group = byte (0) << 16 | byte (1) << 8 | byte (2);
        out += digits[group >> 18];
        out += digits[group >> 12 & 63];
        out += i + 1 < data.size() ? digits[group >> 6 & 63] : '=';
        out += i + 2 < data.size() ? digits[group & 63] : '=';
    }
    return out;
}

// Vide si le texte n'est pas du base64 complet : rien n'est deviné.
inline std::optional<std::string> fromBase64 (std::string_view text)
{
    if (text.size() % 4 != 0)
        return std::nullopt;
    std::string out;
    out.reserve (text.size() / 4 * 3);
    for (std::size_t i = 0; i < text.size(); i += 4)
    {
        unsigned group = 0;
        int padding = 0;
        for (std::size_t k = 0; k < 4; ++k)
        {
            const char c = text[i + k];
            const int value = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
            if (c == '=' && i + 4 == text.size() && k >= 2)
                ++padding;
            else if (value < 0 || padding > 0)
                return std::nullopt;
            group = group << 6 | (unsigned) (value < 0 ? 0 : value);
        }
        out += (char) (group >> 16);
        if (padding < 2)
            out += (char) (group >> 8);
        if (padding < 1)
            out += (char) group;
    }
    return out;
}
} // namespace c1202
