#include "Updater.h"

#include "WebFetcher.h"

#include <juce_cryptography/juce_cryptography.h>

#include <utility>

namespace c1202
{
namespace
{
constexpr std::size_t kMaxDescriptionBytes = 64 << 10;

// « RekaAdvanced.exe » donne « RekaAdvanced.old.exe ».
juce::File sibling (const juce::File& program, const char* word)
{
    return program.getSiblingFile (program.getFileNameWithoutExtension() + "." + word + program.getFileExtension());
}

bool writeProgram (const juce::File& file, const std::string& data)
{
    if (! file.replaceWithData (data.data(), data.size()))
        return false;
   #if JUCE_WINDOWS
    return true; // rien à permettre, et JUCE y répond toujours par un échec
   #else
    return file.setExecutePermission (true);
   #endif
}
} // namespace

Updater::Updater (BuildInfo b, juce::File p) : current (std::move (b)), program (std::move (p)) {}

Updater::~Updater() { cancel(); } // `worker`, détruit en premier, attend la fin de son travail

Updater::Status Updater::status() const
{
    const std::scoped_lock lock (mutex);
    return state;
}

void Updater::start (Step step, std::function<Outcome (IWebFetcher&)> work)
{
    {
        const std::scoped_lock lock (mutex);
        if (state.step != Step::idle)
            return;
        state.step     = step;
        state.received = 0;
        state.error.clear();
        cancelled = false;
        active    = createWebFetcher ([this] (std::size_t bytes) { const std::scoped_lock l (mutex); state.received = bytes; });
    }
    worker = std::jthread ([this, fetcher = active, work = std::move (work)]
    {
        auto outcome = work (*fetcher);
        const std::scoped_lock lock (mutex);
        state.step  = outcome.installed ? Step::installed : Step::idle;
        state.error = cancelled ? std::string() : std::move (outcome.error);
        active.reset();
    });
}

void Updater::check()
{
    if (! current.canUpdate())
        return;
    start (Step::checking, [this] (IWebFetcher& web) -> Outcome
    {
        std::string error;
        const auto text = web.get (current.descriptionUrl(), kMaxDescriptionBytes, error);
        if (! text)
            return { error };
        const auto online = UpdateInfo::fromJson (*text, current.feed);
        if (! online)
            return { "La description de la mise à jour est illisible." };
        const std::scoped_lock lock (mutex);
        state.checked = true;
        state.update  = online->build > current.build ? online : std::nullopt;
        return {};
    });
}

void Updater::install()
{
    const auto update = status().update;
    if (! update)
        return;
    start (Step::downloading, [this, update = *update] (IWebFetcher& web) -> Outcome
    {
        std::string error;
        const auto data = web.get (update.url, update.size, error);
        if (! data)
            return { error };
        if (data->size() != update.size || juce::SHA256 (data->data(), data->size()).toHexString().toStdString() != update.sha256)
            return { "Le fichier téléchargé est incomplet ou abîmé. Réessayez." };
        {
            const std::scoped_lock lock (mutex);
            if (cancelled)
                return {};
        }
        const auto problem = replaceProgram (program, *data);
        return { problem.toStdString(), problem.isEmpty() };
    });
}

void Updater::cancel()
{
    std::shared_ptr<IWebFetcher> fetcher;
    {
        const std::scoped_lock lock (mutex);
        cancelled = true;
        fetcher   = active;
    }
    if (fetcher != nullptr)
        fetcher->cancel();
}

bool Updater::removePrevious (const juce::File& program)
{
    return sibling (program, "old").deleteFile();
}

juce::String Updater::replaceProgram (const juce::File& program, const std::string& data)
{
    const auto failed = [&program] { return juce::String::fromUTF8 ("Impossible de remplacer le programme dans ") + program.getParentDirectory().getFullPathName() + "."; };
    const auto fresh = sibling (program, "new"), old = sibling (program, "old");
    // Écrit d'abord en entier, à côté : les deux renommages qui suivent sont immédiats.
    if (! removePrevious (program) || ! writeProgram (fresh, data) || ! program.moveFileTo (old))
    {
        fresh.deleteFile();
        return failed();
    }
    if (! fresh.moveFileTo (program))
    {
        old.moveFileTo (program);
        fresh.deleteFile();
        return failed();
    }
    return {};
}
} // namespace c1202
