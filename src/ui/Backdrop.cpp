#include "Backdrop.h"

#include "core/util/Paths.h"

namespace c1202::ui
{
namespace
{
constexpr int kLongest = 3840;               // au-delà, l'image occuperait la mémoire pour rien
constexpr juce::int64 kLargestFile = 120 << 20;
constexpr int kSettleMs = 120;               // pendant qu'on étire la fenêtre, l'image déjà prête suffit

wallpaper::Picture readPicture (const juce::File& file)
{
    if (file.getSize() > kLargestFile)
        return {};
    const auto image = juce::ImageFileFormat::loadFrom (file);
    if (! image.isValid())
        return {};
    const auto plain = image.getFormat() == juce::Image::RGB ? image : image.convertedToFormat (juce::Image::ARGB);
    const juce::Image::BitmapData data (plain, juce::Image::BitmapData::readOnly);
    wallpaper::Picture out { data.width, data.height, {} };
    out.pixels.reserve ((size_t) data.width * (size_t) data.height);
    const auto readAll = [&]<typename Pixel> (const Pixel*)
    {
        for (int y = 0; y < data.height; ++y)
            for (int x = 0; x < data.width; ++x)
                out.pixels.push_back (reinterpret_cast<const Pixel*> (data.getPixelPointer (x, y))->getInARGBMaskOrder());
    };
    if (plain.getFormat() == juce::Image::RGB) readAll ((const juce::PixelRGB*) nullptr);
    else readAll ((const juce::PixelARGB*) nullptr);
    return wallpaper::reduced (std::move (out), kLongest);
}

juce::Image toImage (const wallpaper::Picture& picture)
{
    if (picture.isEmpty())
        return {};
    // Sans transparence : la recopier à l'écran ne demande aucun mélange.
    juce::Image image (juce::Image::RGB, picture.width, picture.height, false, juce::SoftwareImageType());
    juce::Image::BitmapData data (image, juce::Image::BitmapData::writeOnly);
    const auto* from = picture.pixels.data();
    for (int y = 0; y < picture.height; ++y)
        for (int x = 0; x < picture.width; ++x, ++from)
            data.setPixelColour (x, y, juce::Colour (*from));
    return image;
}
} // namespace

Backdrop::Backdrop (Wallpaper& w, const juce::File& f) : juce::Thread ("Image de fond"), wallpaper (w), folder (f)
{
    if (! wallpaper.image.empty())
        request (folder.getChildFile (utf8 (wallpaper.image)));
}

Backdrop::~Backdrop()
{
    onChange = onChoice = nullptr;
    signalThreadShouldExit();
    notify();
    stopThread (-1); // un calcul en cours s'arrête à la ligne suivante
    cancelPendingUpdate();
    shown = {};
    updatePanels();
}

void Backdrop::choose (const juce::File& file)
{
    trouble.clear();
    loading = true;
    request (file, true);
    if (onChange) onChange();
}

void Backdrop::clear()
{
    ++removals;
    trouble.clear();
    loading = false;
    shown = {};
    wallpaper.image.clear();
    {
        const std::scoped_lock lock (mutex);
        next.emplace().forget = true;
    }
    notify();
    wallpaper::remove (toPath (folder.getFullPathName().toStdString()));
    updatePanels();
    if (onChoice) onChoice();
    if (onChange) onChange();
}

void Backdrop::adjust (const Wallpaper& look)
{
    const auto before = wallpaper;
    wallpaper = look;
    wallpaper.image = before.image;
    wallpaper.sanitise();
    if (wallpaper.blur != before.blur || wallpaper.darkness != before.darkness)
        request();
    updatePanels();
    if (wallpaper.opacity != before.opacity && onChange)
        onChange();
}

void Backdrop::request (const juce::File& load, bool install)
{
    if (wallpaper.image.empty() && load == juce::File())
        return;
    Job job;
    job.width    = size.x;
    job.height   = size.y;
    job.blur     = wallpaper.blur;
    job.darkness = wallpaper.darkness;
    // Un thème clair a des textes foncés : l'image s'y éclaircit au lieu de s'assombrir.
    job.veil     = colour::chassis.value.getPerceivedBrightness() > 0.5f ? colour::chassis.value.getARGB() & 0xffffffu : 0u;
    job.removals = removals;
    {
        const std::scoped_lock lock (mutex);
        if (load != juce::File())
        {
            job.load    = load;
            job.install = install;
        }
        else if (next && next->load != juce::File()) // pas encore lue : la demande en attente garde son fichier
        {
            job.load    = next->load;
            job.install = next->install;
        }
        job.forget = next && next->forget;
        next = job;
    }
    if (! isThreadRunning())
        startThread (Priority::background);
    notify();
}

void Backdrop::run()
{
    wallpaper::Picture source;
    while (! threadShouldExit())
    {
        std::optional<Job> job;
        {
            const std::scoped_lock lock (mutex);
            job.swap (next);
        }
        if (! job)
        {
            wait (-1);
            continue;
        }
        if (job->forget)
        {
            source = {};
            if (job->load == juce::File())
                continue;
        }
        Result done;
        done.removals = job->removals;
        if (job->load != juce::File())
        {
            auto read = readPicture (job->load);
            if (read.isEmpty())
                done.problem = job->install ? utf8 ("Cette image ne s'ouvre pas. Choisissez un fichier PNG, JPG, WebP ou GIF.") : utf8 ("L'image de fond a disparu ou ne s'ouvre plus. Choisissez-en une autre.");
            else if (job->install)
            {
                done.installed = wallpaper::install (toPath (job->load.getFullPathName().toStdString()), toPath (folder.getFullPathName().toStdString()));
                if (! done.installed)
                    done.problem = utf8 ("L'image n'a pas pu être copiée. Le disque est peut-être plein.");
            }
            if (done.problem.isEmpty())
                source = std::move (read);
        }
        if (done.problem.isEmpty())
            done.image = toImage (wallpaper::render (source, job->width, job->height, job->blur, job->darkness, job->veil, [this] { return threadShouldExit(); }));
        {
            const std::scoped_lock lock (mutex);
            if (result && result->removals == done.removals) // réponse précédente, pas encore lue : à ne pas perdre
            {
                if (! done.installed) done.installed = result->installed;
                if (! done.image.isValid()) done.image = result->image;
                if (job->load == juce::File()) done.problem = result->problem;
            }
            result = std::move (done);
        }
        triggerAsyncUpdate();
    }
}

void Backdrop::handleAsyncUpdate()
{
    std::optional<Result> done;
    {
        const std::scoped_lock lock (mutex);
        done.swap (result);
    }
    if (! done)
        return;
    if (done->removals != removals) // retirée entre-temps : sa copie part aussi
    {
        if (done->installed && wallpaper.image.empty() && ! loading)
            wallpaper::remove (toPath (folder.getFullPathName().toStdString()));
        return;
    }
    loading = false;
    trouble = done->problem;
    if (done->image.isValid())
        shown = juce::NativeImageType().convert (done->image); // sous Windows, passe une fois pour toutes dans la carte graphique
    if (done->installed)
        wallpaper.image = *done->installed;
    updatePanels();
    if (done->installed && onChoice)
        onChoice();
    if (onChange)
        onChange();
}

void Backdrop::updatePanels()
{
    colour::hasBackdrop  = shown.isValid();
    colour::panelOpacity = colour::hasBackdrop ? wallpaper.opacity : 1.0f;
}

void Backdrop::timerCallback()
{
    stopTimer();
    request();
}

bool Backdrop::paint (juce::Graphics& g, juce::Rectangle<int> area)
{
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const juce::Point<int> wanted { juce::roundToInt ((float) area.getWidth() * scale), juce::roundToInt ((float) area.getHeight() * scale) };
    if (wanted != size)
    {
        const bool first = size.isOrigin();
        size = wanted;
        if (first) request();
        else startTimer (kSettleMs);
    }
    if (! shown.isValid())
        return false;
    const bool exact = shown.getWidth() == size.x && shown.getHeight() == size.y;
    g.setImageResamplingQuality (exact ? juce::Graphics::lowResamplingQuality : juce::Graphics::mediumResamplingQuality);
    g.setOpacity (1.0f);
    g.drawImage (shown, area.toFloat(), exact ? juce::RectanglePlacement::stretchToFit : juce::RectanglePlacement::fillDestination);
    return true;
}
} // namespace c1202::ui
