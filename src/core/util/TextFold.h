// Texte ramené à une forme comparable : minuscules, sans accents. « Réverb ÉTÉ » et « reverb ete » se valent.
// Couvre les alphabets latins d'Europe ; le reste est comparé tel quel.
#pragma once

#include "Utf16.h"

#include <string>
#include <string_view>

namespace c1202
{
inline std::string foldText (std::string_view utf8)
{
    // U+00C0 à U+017F, une lettre sans accent chacune ; « * » : pas de simplification.
    static constexpr char latin[] = "aaaaaa*ceeeeiiiidnooooo*ouuuuy**aaaaaa*ceeeeiiiidnooooo*ouuuuy*y"
                                    "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiii**jjkkkllllllllll"
                                    "nnnnnnnnnoooooo**rrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs";
    static_assert (sizeof (latin) == 0x180 - 0xc0 + 1);

    std::u16string out;
    for (char16_t c : utf8ToUtf16 (utf8))
    {
        if (c >= u'A' && c <= u'Z')
            c = (char16_t) (c + 32);
        else if (c >= 0x300 && c < 0x370) // accent écrit à part (noms de fichiers venus de macOS)
            continue;
        else if (c == u'Æ' || c == u'æ')
            (out += u'a'), c = u'e';
        else if (c == u'Œ' || c == u'œ')
            (out += u'o'), c = u'e';
        else if (c == u'ß')
            (out += u's'), c = u's';
        else if (c >= 0xc0 && c < 0x180 && latin[c - 0xc0] != '*')
            c = (char16_t) latin[c - 0xc0];
        else if ((c >= 0x391 && c <= 0x3a9) || (c >= 0x410 && c <= 0x42f)) // grec et cyrillique
            c = (char16_t) (c + 32);
        out += c;
    }
    return utf16ToUtf8 (out);
}
} // namespace c1202
