// Mises à jour, sur le même principe que REKA : chaque compilation GitHub publie le programme et, à côté, une
// description (numéro de compilation, taille, empreinte SHA-256, nouveautés). Un numéro plus grand que le
// nôtre est une mise à jour.
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace c1202
{
// Le programme en cours, tel que la compilation l'a marqué.
struct BuildInfo
{
    std::string version;
    int build = 0;    // 0 : compilé à la main, donc jamais comparé à une version en ligne
    std::string feed; // adresse de la release, terminée par « / »

    bool canUpdate() const { return build > 0 && ! feed.empty(); }
    std::string describe() const;
    std::string descriptionUrl() const; // une par système : le programme n'est pas le même
};

// La version en ligne.
struct UpdateInfo
{
    std::string version;
    int build = 0;
    std::string url;    // le programme, dans la même release que sa description
    std::string sha256; // en minuscules
    std::size_t size = 0;
    std::string notes;

    std::string describe() const;
    // Vide si la description est abîmée.
    static std::optional<UpdateInfo> fromJson (std::string_view, const std::string& feed);
};
} // namespace c1202
