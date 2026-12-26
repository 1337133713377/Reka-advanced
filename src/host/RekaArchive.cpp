#include "RekaArchive.h"

namespace c1202
{
namespace
{
constexpr juce::int64 kMaxProject = 256 << 20; // les réglages des plugins y sont écrits en toutes lettres

reka::ArchiveReader readerOf (juce::ZipFile& zip)
{
    return [&zip] (const char* name, std::size_t limit) -> reka::Member
    {
        const auto* entry = zip.getEntry (juce::String::fromUTF8 (name));
        if (entry == nullptr)
            return {};
        // La taille annoncée n'est pas crue sur parole : la lecture s'arrête d'elle-même un octet plus loin.
        if (entry->uncompressedSize < 0 || (std::uint64_t) entry->uncompressedSize > limit)
            return { reka::Member::Status::tooLarge, {} };
        const std::unique_ptr<juce::InputStream> stream (zip.createStreamForEntry (*entry));
        if (stream == nullptr)
            return { reka::Member::Status::damaged, {} };
        juce::MemoryBlock data;
        stream->readIntoMemoryBlock (data, (juce::pointer_sized_int) limit + 1);
        if (data.getSize() > limit)
            return { reka::Member::Status::tooLarge, {} };
        if ((juce::int64) data.getSize() != entry->uncompressedSize)
            return { reka::Member::Status::damaged, {} };
        return { reka::Member::Status::ok, std::string (static_cast<const char*> (data.getData()), data.getSize()) };
    };
}

// Vide si le fichier peut être lu.
std::string whyUnreadable (const juce::File& file)
{
    return ! file.existsAsFile() ? "Ce fichier n'existe plus." : ! file.hasReadAccess() ? "Ce fichier est interdit de lecture." : "";
}
} // namespace

reka::LoadResult loadRekaFile (const juce::File& file)
{
    if (auto error = whyUnreadable (file); ! error.empty())
        return { {}, std::move (error) };
    if (file.hasFileExtension ("rpp"))
    {
        if (file.getSize() > kMaxProject)
            return { {}, "Ce projet REAPER est trop gros." };
        juce::MemoryBlock text;
        file.loadFileAsData (text);
        return reka::readProject ({ static_cast<const char*> (text.getData()), text.getSize() }, file.getFileNameWithoutExtension().toStdString());
    }
    juce::ZipFile zip (file);
    if (zip.getNumEntries() == 0)
        return { {}, "Ce fichier ne vient pas de REKA, ou il est abîmé." };
    return reka::read (readerOf (zip), file.getFileNameWithoutExtension().toStdString());
}

scene::LoadResult loadSceneFile (const juce::File& file)
{
    if (auto error = whyUnreadable (file); ! error.empty())
        return { {}, std::move (error) };
    juce::ZipFile zip (file);
    if (zip.getNumEntries() == 0)
        return scene::fromJson (file.loadFileAsString().toStdString());
    return reka::readScene (readerOf (zip));
}

juce::String saveSceneFile (const juce::File& file, const ConsoleState& state, const std::string& version)
{
    juce::ZipFile::Builder zip;
    const auto now = juce::Time::getCurrentTime();
    const auto members = reka::writeScene (state, version, now.toISO8601 (true).toStdString());
    for (const auto& m : members)
        zip.addEntry (std::make_unique<juce::MemoryInputStream> (m.data.data(), m.data.size(), false), 6, juce::String::fromUTF8 (m.name.c_str()), now);

    const auto failed = juce::String::fromUTF8 ("Impossible d'écrire ici : ") + file.getFullPathName();
    const juce::TemporaryFile temporary (file);
    {
        juce::FileOutputStream out (temporary.getFile());
        if (! out.openedOk() || ! zip.writeToStream (out, nullptr))
            return failed;
        out.flush();
        if (out.getStatus().failed()) // disque plein
            return failed;
    }
    return temporary.overwriteTargetFileWithTemporary() ? juce::String() : failed;
}
} // namespace c1202
