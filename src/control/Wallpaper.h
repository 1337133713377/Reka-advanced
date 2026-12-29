// L'image de fond : ses réglages, sa copie dans le dossier de l'application, et le calcul de ce qui s'affiche.
//
// Tout ce qui coûte (cadrer, flouter, assombrir) se fait ici, une fois, hors de l'interface et loin du son : ensuite, la
// fenêtre ne fait que recopier le résultat.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace c1202
{
struct Wallpaper
{
    static constexpr float kMaxDarkness = 0.9f;
    static constexpr float kMinOpacity  = 0.4f; // en dessous, les textes ne se lisent plus sur une image claire

    std::string image;       // nom du fichier copié dans le dossier de l'application ; vide : le fond du thème
    float blur     = 0.3f;   // 0 : nette, 1 : des taches de couleur
    float darkness = 0.3f;   // 0 : l'image telle quelle
    float opacity  = 0.65f;  // celle des panneaux, quand il y a une image

    void sanitise();
    bool operator== (const Wallpaper&) const = default;
};

namespace wallpaper
{
// Pixels 0xAARRGGBB, couleurs déjà multipliées par la transparence.
struct Picture
{
    int width = 0, height = 0;
    std::vector<std::uint32_t> pixels;
    bool isEmpty() const noexcept { return pixels.empty(); }
};

// Écart type du flou, en pixels, pour une image affichée sur `width` pixels de large.
float blurSize (float blur, int width);

// Réduite à `longest` pixels au plus sur son grand côté ; rendue telle quelle si elle y tient déjà.
Picture reduced (Picture, int longest);

// L'image centrée et cadrée pour remplir width x height, floutée puis fondue vers `veil` (0xRRGGBB). Le résultat est
// opaque. Vide si `stop` a répondu vrai en cours de route.
Picture render (const Picture&, int width, int height, float blur, float darkness, std::uint32_t veil, const std::function<bool()>& stop = {});

// Copie `source` dans `folder` et retire la précédente. L'image reste valable même si l'original est déplacé. Rend le nom
// à garder dans les réglages, ou rien si la copie a échoué : l'ancienne image est alors toujours là.
std::optional<std::string> install (const std::filesystem::path& source, const std::filesystem::path& folder);
void remove (const std::filesystem::path& folder); // toutes les images copiées
} // namespace wallpaper
} // namespace c1202
