#include "Wallpaper.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace c1202
{
void Wallpaper::sanitise()
{
    const Wallpaper usual;
    const auto within = [] (float& value, float low, float high, float fallback) { value = std::isfinite (value) ? std::clamp (value, low, high) : fallback; };
    within (blur, 0.0f, 1.0f, usual.blur);
    within (darkness, 0.0f, kMaxDarkness, usual.darkness);
    within (opacity, kMinOpacity, 1.0f, usual.opacity);
    // Un nom de fichier, jamais un chemin : les réglages ne peuvent pas désigner un autre dossier.
    if (image.find_first_of ("/\\:") != std::string::npos)
        image.clear();
}

namespace wallpaper
{
namespace
{
constexpr const char* kStem = "fond";
constexpr int kParts = 4; // bleu, vert, rouge, transparence

// Pixels en 8 bits de partie fractionnaire : un flou en 8 bits seulement ferait des bandes dans les dégradés.
struct Fine
{
    int width = 0, height = 0;
    std::vector<std::uint16_t> values;
};

// Pour chaque point d'arrivée, les points de départ qui y contribuent et leur poids. Filtre en triangle, élargi quand on
// réduit : ni escalier ni moiré.
struct Weights
{
    struct Span { int first, count; size_t offset; };
    std::vector<Span> spans;
    std::vector<float> values;

    Weights (int source, float from, float length, int target)
    {
        const float ratio = length / (float) target, reach = std::max (1.0f, ratio);
        for (int i = 0; i < target; ++i)
        {
            const float centre = from + ((float) i + 0.5f) * ratio - 0.5f;
            const int first = std::clamp ((int) std::ceil (centre - reach), 0, source - 1), last = std::clamp ((int) std::floor (centre + reach), first, source - 1);
            const auto offset = values.size();
            float sum = 0.0f;
            for (int k = first; k <= last; ++k)
            {
                values.push_back (std::max (1.0e-4f, 1.0f - std::abs ((float) k - centre) / reach));
                sum += values.back();
            }
            for (auto v = offset; v < values.size(); ++v)
                values[v] /= sum;
            spans.push_back ({ first, last - first + 1, offset });
        }
    }
};

struct Crop { float x, y, width, height; };

// La plus grande partie centrée de la source qui a les proportions de l'arrivée.
Crop cover (int sourceWidth, int sourceHeight, int width, int height)
{
    const float scale = std::max ((float) width / (float) sourceWidth, (float) height / (float) sourceHeight);
    const float w = (float) width / scale, h = (float) height / scale;
    return { ((float) sourceWidth - w) * 0.5f, ((float) sourceHeight - h) * 0.5f, w, h };
}

void addRow (std::vector<float>& line, const Picture& source, int y, float weight)
{
    const auto* row = source.pixels.data() + (size_t) y * (size_t) source.width;
    for (size_t x = 0; x < (size_t) source.width; ++x)
        for (size_t c = 0; c < kParts; ++c)
            line[x * kParts + c] += weight * (float) ((row[x] >> (8 * c)) & 0xffu);
}

void addRow (std::vector<float>& line, const Fine& source, int y, float weight)
{
    const auto* row = source.values.data() + (size_t) y * (size_t) source.width * kParts;
    const float scaled = weight / 256.0f;
    for (size_t i = 0; i < line.size(); ++i)
        line[i] += scaled * (float) row[i];
}

// Redimensionne `crop` et confie chaque ligne d'arrivée à `write (y, valeurs)`. Une ligne à la fois : pas de grande image
// intermédiaire. Faux si on a demandé d'arrêter.
template <typename Source, typename Write>
bool resample (const Source& source, Crop crop, int width, int height, const std::function<bool()>& stop, Write&& write)
{
    const Weights across (source.width, crop.x, crop.width, width), down (source.height, crop.y, crop.height, height);
    std::vector<float> line ((size_t) source.width * kParts), out ((size_t) width * kParts);
    for (int y = 0; y < height; ++y)
    {
        if (stop && stop())
            return false;
        std::fill (line.begin(), line.end(), 0.0f);
        const auto& rows = down.spans[(size_t) y];
        for (int k = 0; k < rows.count; ++k)
            addRow (line, source, rows.first + k, down.values[rows.offset + (size_t) k]);
        for (size_t x = 0; x < (size_t) width; ++x)
        {
            const auto& span = across.spans[x];
            std::array<float, kParts> sum {};
            for (size_t k = 0; k < (size_t) span.count; ++k)
                for (size_t c = 0; c < kParts; ++c)
                    sum[c] += across.values[span.offset + k] * line[((size_t) span.first + k) * kParts + c];
            std::copy (sum.begin(), sum.end(), out.begin() + (std::ptrdiff_t) (x * kParts));
        }
        write (y, out);
    }
    return true;
}

// Flou gaussien, une direction après l'autre. Au bord, la dernière couleur se prolonge.
bool gaussian (Fine& image, float size, const std::function<bool()>& stop)
{
    const int reach = (int) std::ceil (size * 3.0f);
    std::vector<float> kernel ((size_t) reach + 1);
    float total = 0.0f;
    for (int i = 0; i <= reach; ++i)
    {
        kernel[(size_t) i] = std::exp (-0.5f * (float) (i * i) / (size * size));
        total += (i == 0 ? 1.0f : 2.0f) * kernel[(size_t) i];
    }
    for (auto& k : kernel)
        k /= total;

    const size_t stride = (size_t) image.width * kParts;
    const auto store = [] (std::uint16_t* to, const std::vector<float>& from)
    {
        for (size_t i = 0; i < from.size(); ++i)
            to[i] = (std::uint16_t) std::clamp (from[i] + 0.5f, 0.0f, 65535.0f);
    };

    std::vector<float> line (stride);
    std::vector<std::uint16_t> wide (stride + (size_t) reach * 2 * kParts); // la ligne et ses bords prolongés
    for (int y = 0; y < image.height; ++y)
    {
        if (stop && stop())
            return false;
        auto* row = image.values.data() + (size_t) y * stride;
        for (int x = -reach; x < image.width + reach; ++x)
            std::copy_n (row + (size_t) std::clamp (x, 0, image.width - 1) * kParts, kParts, wide.begin() + (std::ptrdiff_t) (x + reach) * kParts);
        const auto* centre = wide.data() + (size_t) reach * kParts;
        for (size_t i = 0; i < stride; ++i)
            line[i] = kernel[0] * (float) centre[i];
        for (int k = 1; k <= reach; ++k)
        {
            const auto *before = centre - k * kParts, *after = centre + k * kParts;
            for (size_t i = 0; i < stride; ++i)
                line[i] += kernel[(size_t) k] * (float) (before[i] + after[i]);
        }
        store (row, line);
    }

    const auto source = image.values;
    const auto rowAt = [&] (int y) { return source.data() + (size_t) std::clamp (y, 0, image.height - 1) * stride; };
    for (int y = 0; y < image.height; ++y)
    {
        if (stop && stop())
            return false;
        const auto* centre = rowAt (y);
        for (size_t i = 0; i < stride; ++i)
            line[i] = kernel[0] * (float) centre[i];
        for (int k = 1; k <= reach; ++k)
        {
            const auto *above = rowAt (y - k), *below = rowAt (y + k);
            for (size_t i = 0; i < stride; ++i)
                line[i] += kernel[(size_t) k] * (float) (above[i] + below[i]);
        }
        store (image.values.data() + (size_t) y * stride, line);
    }
    return true;
}

// Fond l'image vers le voile. Un bruit d'un demi-ton, toujours le même, casse les bandes des dégradés sombres.
struct Finish
{
    Finish (Picture& target, float darkness, std::uint32_t colour) : out (target), keep (1.0f - darkness)
    {
        for (size_t c = 0; c < 3; ++c)
            veil[c] = (float) ((colour >> (8 * c)) & 0xffu);
    }
    void operator() (int y, const std::vector<float>& line) const
    {
        auto* row = out.pixels.data() + (size_t) y * (size_t) out.width;
        for (size_t x = 0; x < (size_t) out.width; ++x)
        {
            const float hidden = 1.0f - keep * line[x * kParts + 3] / 255.0f;
            const float grain  = 0.05f + 0.9f * fraction (52.9829189f * fraction (0.06711056f * (float) x + 0.00583715f * (float) y));
            std::uint32_t pixel = 0xff000000u;
            for (size_t c = 0; c < 3; ++c)
                pixel |= (std::uint32_t) std::clamp (keep * line[x * kParts + c] + hidden * veil[c] + grain, 0.0f, 255.0f) << (8 * c);
            row[x] = pixel;
        }
    }
    static float fraction (float v) { return v - std::floor (v); }

    Picture& out;
    float keep;
    std::array<float, 3> veil {};
};

std::string extensionOf (const std::filesystem::path& file)
{
    auto extension = file.extension().string();
    for (auto& c : extension)
        c = (char) std::tolower ((unsigned char) c);
    return extension;
}

void removeAllBut (const std::filesystem::path& folder, const std::filesystem::path& kept)
{
    std::error_code ignored;
    std::vector<std::filesystem::path> old;
    for (std::filesystem::directory_iterator it (folder, ignored), end; ! ignored && it != end; it.increment (ignored))
        if (it->path().stem() == kStem && it->path() != kept)
            old.push_back (it->path());
    for (const auto& file : old)
        std::filesystem::remove (file, ignored);
}
} // namespace

// Le bas de la course est le plus utile : il avance doucement.
float blurSize (float blur, int width) { return blur * blur * 0.05f * (float) width; }

Picture reduced (Picture source, int longest)
{
    const int side = std::max (source.width, source.height);
    if (source.isEmpty() || side <= longest)
        return source;
    const auto shrink = [&] (int length) { return std::max (1, (int) std::lround ((double) length * longest / side)); };
    Picture out { shrink (source.width), shrink (source.height), {} };
    out.pixels.resize ((size_t) out.width * (size_t) out.height);
    resample (source, { 0.0f, 0.0f, (float) source.width, (float) source.height }, out.width, out.height, {}, [&] (int y, const std::vector<float>& line)
    {
        auto* row = out.pixels.data() + (size_t) y * (size_t) out.width;
        for (size_t x = 0; x < (size_t) out.width; ++x)
        {
            row[x] = 0;
            for (size_t c = 0; c < kParts; ++c)
                row[x] |= (std::uint32_t) std::clamp (line[x * kParts + c] + 0.5f, 0.0f, 255.0f) << (8 * c);
        }
    });
    return out;
}

Picture render (const Picture& source, int width, int height, float blur, float darkness, std::uint32_t veil, const std::function<bool()>& stop)
{
    if (source.isEmpty() || width <= 0 || height <= 0)
        return {};
    Picture out { width, height, std::vector<std::uint32_t> ((size_t) width * (size_t) height) };
    const Finish finish (out, darkness, veil);
    const auto crop = cover (source.width, source.height, width, height);
    const float size = blurSize (blur, width);
    if (size < 0.3f)
        return resample (source, crop, width, height, stop, finish) ? out : Picture {};

    // Un grand flou se calcule sur une petite image : le résultat est le même, et le calcul reste court.
    const float smaller = std::max (1.0f, size / 2.0f);
    Fine small { std::max (1, (int) std::lround ((float) width / smaller)), std::max (1, (int) std::lround ((float) height / smaller)), {} };
    small.values.resize ((size_t) small.width * (size_t) small.height * kParts);
    const auto keepLine = [&] (int y, const std::vector<float>& line)
    {
        auto* row = small.values.data() + (size_t) y * line.size();
        for (size_t i = 0; i < line.size(); ++i)
            row[i] = (std::uint16_t) std::clamp (line[i] * 256.0f + 0.5f, 0.0f, 65535.0f);
    };
    if (! resample (source, crop, small.width, small.height, stop, keepLine) || ! gaussian (small, size / smaller, stop))
        return {};
    return resample (small, { 0.0f, 0.0f, (float) small.width, (float) small.height }, width, height, stop, finish) ? out : Picture {};
}

std::optional<std::string> install (const std::filesystem::path& source, const std::filesystem::path& folder)
{
    const auto name = kStem + extensionOf (source);
    const auto target = folder / name;
    std::error_code error;
    if (! std::filesystem::equivalent (source, target, error))
    {
        // D'abord à côté : une copie interrompue (disque plein) laisse l'ancienne image intacte.
        const auto partial = folder / "image-de-fond.partiel";
        error.clear();
        if (std::filesystem::copy_file (source, partial, std::filesystem::copy_options::overwrite_existing, error); ! error)
            std::filesystem::rename (partial, target, error);
        if (error)
        {
            std::error_code ignored;
            std::filesystem::remove (partial, ignored);
            return {};
        }
    }
    removeAllBut (folder, target);
    return name;
}

void remove (const std::filesystem::path& folder) { removeAllBut (folder, {}); }
} // namespace wallpaper
} // namespace c1202
