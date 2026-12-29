#include "control/AppSettings.h"
#include "control/Wallpaper.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <limits>

using namespace c1202;
using wallpaper::Picture;

namespace
{
Picture filled (int w, int h, std::uint32_t colour) { return { w, h, std::vector<std::uint32_t> ((size_t) w * (size_t) h, colour) }; }
int red (const Picture& p, int x, int y) { return (int) ((p.pixels[(size_t) (y * p.width + x)] >> 16) & 0xff); }

struct Folder
{
    Folder() { std::filesystem::remove_all (path); std::filesystem::create_directories (path); }
    ~Folder() { std::error_code ignored; std::filesystem::remove_all (path, ignored); }
    std::filesystem::path write (const std::string& name, const std::string& text) const
    {
        std::ofstream (path / name, std::ios::binary) << text;
        return path / name;
    }
    static std::string read (const std::filesystem::path& file)
    {
        std::ifstream in (file, std::ios::binary);
        return { std::istreambuf_iterator<char> (in), {} };
    }
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "reka-advanced-fond";
};
} // namespace

TEST_SUITE_BEGIN ("wallpaper");

TEST_CASE ("sans flou ni assombrissement, l'image est rendue telle quelle")
{
    Picture source { 16, 9, {} };
    for (std::uint32_t i = 0; i < 16 * 9; ++i)
        source.pixels.push_back (0xff000000u | i * 70001u);
    CHECK (wallpaper::render (source, 16, 9, 0.0f, 0.0f, 0x123456).pixels == source.pixels);
}

TEST_CASE ("l'image remplit la fenêtre sans être déformée, centrée")
{
    // Trois bandes verticales. Dans une fenêtre carrée, seule celle du milieu se voit.
    auto source = filled (300, 100, 0xff000000);
    for (int y = 0; y < 100; ++y)
        for (int x = 100; x < 200; ++x)
            source.pixels[(size_t) (y * 300 + x)] = 0xffffffff;
    const auto square = wallpaper::render (source, 50, 50, 0.0f, 0.0f, 0);
    CHECK (red (square, 2, 25) == 255);
    CHECK (red (square, 47, 25) == 255);
    // Dans une fenêtre large, on les voit toutes : l'agrandissement garde les proportions.
    const auto wide = wallpaper::render (source, 600, 200, 0.0f, 0.0f, 0);
    CHECK (red (wide, 100, 100) == 0);
    CHECK (red (wide, 300, 100) == 255);
    CHECK (red (wide, 500, 100) == 0);
}

TEST_CASE ("le flou étale les contours, d'autant plus qu'il est fort, sans changer les aplats")
{
    auto source = filled (400, 200, 0xff000000);
    for (int y = 0; y < 200; ++y)
        std::fill_n (source.pixels.begin() + y * 400 + 200, 200, 0xffffffff);
    // Largeur du passage du noir au blanc.
    const auto edge = [&] (float blur)
    {
        const auto out = wallpaper::render (source, 400, 200, blur, 0.0f, 0);
        int wide = 0;
        for (int x = 0; x < 400; ++x)
        {
            wide += red (out, x, 100) > 25 && red (out, x, 100) < 230 ? 1 : 0;
            if (x > 0)
                CHECK (red (out, x, 100) >= red (out, x - 1, 100) - 1); // progressif, sans marche arrière ni bande
        }
        return wide;
    };
    CHECK (edge (0.0f) == 0);
    int before = 0;
    for (const float blur : { 0.3f, 0.5f, 0.7f, 1.0f })
    {
        const int now = edge (blur);
        CHECK (now > before);
        CHECK (now == doctest::Approx (2.56f * wallpaper::blurSize (blur, 400)).epsilon (0.35)); // 10 % à 90 % d'une gaussienne
        before = now;
    }
    for (const float blur : { 0.1f, 0.45f, 1.0f })
    {
        const auto out = wallpaper::render (filled (120, 80, 0xff6496c8), 90, 70, blur, 0.0f, 0);
        const bool even = std::ranges::all_of (out.pixels, [] (std::uint32_t p) { return std::abs ((int) ((p >> 16) & 0xff) - 0x64) <= 1 && std::abs ((int) ((p >> 8) & 0xff) - 0x96) <= 1 && std::abs ((int) (p & 0xff) - 0xc8) <= 1; });
        CHECK (even); // les bords non plus ne s'assombrissent pas
    }
}

TEST_CASE ("le voile fond l'image vers sa couleur, et une image transparente laisse voir le voile")
{
    CHECK (red (wallpaper::render (filled (8, 8, 0xffffffff), 8, 8, 0.0f, 0.5f, 0x000000), 4, 4) == doctest::Approx (127).epsilon (0.02));
    CHECK (red (wallpaper::render (filled (8, 8, 0xff000000), 8, 8, 0.0f, 0.5f, 0xffffff), 4, 4) == doctest::Approx (127).epsilon (0.02));
    const auto clear = wallpaper::render (filled (8, 8, 0x00000000), 8, 8, 0.5f, 0.0f, 0x804020);
    CHECK (std::ranges::all_of (clear.pixels, [] (std::uint32_t p) { return p == 0xff804020u; }));
}

TEST_CASE ("une image géante est réduite, une petite est gardée ; les tailles extrêmes passent")
{
    const auto small = wallpaper::reduced (filled (4000, 1000, 0xff336699), 800);
    CHECK (small.width == 800);
    CHECK (small.height == 200);
    CHECK (std::ranges::all_of (small.pixels, [] (std::uint32_t p) { return p == 0xff336699u; }));
    CHECK (wallpaper::reduced (filled (20, 10, 0xff336699), 800).width == 20);
    CHECK (wallpaper::reduced (filled (5000, 1, 0xff336699), 100).height == 1);
    CHECK (wallpaper::render (filled (1, 1, 0xff336699), 33, 7, 1.0f, 0.0f, 0).pixels.size() == 33 * 7);
    CHECK (wallpaper::render (filled (3, 500, 0xff336699), 1, 1, 1.0f, 0.0f, 0).pixels.size() == 1);
    CHECK (wallpaper::render ({}, 10, 10, 0.5f, 0.0f, 0).isEmpty());
    CHECK (wallpaper::render (filled (4, 4, 0xff336699), 0, 10, 0.5f, 0.0f, 0).isEmpty());
}

TEST_CASE ("un calcul devenu inutile s'arrête")
{
    for (const float blur : { 0.0f, 0.2f, 0.8f })
    {
        int asked = 0;
        CHECK (wallpaper::render (filled (64, 64, 0xffffffff), 64, 64, blur, 0.0f, 0, [&] { return ++asked > 5; }).isEmpty());
        CHECK (asked == 6);
    }
}

TEST_CASE ("l'image choisie est copiée, et remplace la précédente même d'un autre type")
{
    const Folder data;
    const auto photo = data.write ("Mon Paysage.PNG", "un"), other = data.write ("autre.jpg", "deux");
    CHECK (wallpaper::install (photo, data.path) == std::optional<std::string> ("fond.png"));
    CHECK (Folder::read (data.path / "fond.png") == "un");
    CHECK (Folder::read (photo) == "un"); // l'original n'est pas touché
    CHECK (wallpaper::install (other, data.path) == std::optional<std::string> ("fond.jpg"));
    CHECK_FALSE (std::filesystem::exists (data.path / "fond.png"));

    CHECK (wallpaper::install (data.path / "fond.jpg", data.path) == std::optional<std::string> ("fond.jpg")); // la même : elle reste
    CHECK (Folder::read (data.path / "fond.jpg") == "deux");
    CHECK_FALSE (wallpaper::install (data.path / "disparue.png", data.path).has_value()); // échec : l'ancienne reste
    CHECK (Folder::read (data.path / "fond.jpg") == "deux");

    wallpaper::remove (data.path);
    CHECK_FALSE (std::filesystem::exists (data.path / "fond.jpg"));
    CHECK (std::distance (std::filesystem::directory_iterator (data.path), {}) == 2); // rien d'autre n'est parti, rien ne traîne
}

TEST_CASE ("les réglages sont relus à l'identique, et ramenés à des valeurs lisibles")
{
    AppSettings a;
    CHECK (AppSettings::fromJson ("{}").wallpaper == Wallpaper {}); // réglages d'avant les images
    a.wallpaper = { "fond.webp", 0.6f, 0.2f, 0.5f };
    CHECK (AppSettings::fromJson (a.toJson()).wallpaper == a.wallpaper);

    const auto odd = AppSettings::fromJson (R"({"wallpaper":{"image":"../ailleurs.png","blur":7,"darkness":3,"opacity":0}})").wallpaper;
    CHECK (odd == Wallpaper { "", 1.0f, Wallpaper::kMaxDarkness, Wallpaper::kMinOpacity });
    CHECK (AppSettings::fromJson (R"({"wallpaper":{"image":4,"blur":"fort"}})").wallpaper == Wallpaper {});
    Wallpaper nan { "", std::numeric_limits<float>::quiet_NaN(), 0.1f, 0.9f };
    nan.sanitise();
    CHECK (nan.blur == Wallpaper {}.blur);
}

TEST_SUITE_END();
