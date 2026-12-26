#include "RekaArchive.h"

namespace c1202
{
reka::LoadResult loadRekaFile (const juce::File& file)
{
    if (! file.existsAsFile())
        return { {}, "Ce fichier n'existe plus." };
    if (! file.hasReadAccess())
        return { {}, "Ce fichier est interdit de lecture." };

    juce::ZipFile zip (file);
    if (zip.getNumEntries() == 0)
        return { {}, "Ce fichier ne vient pas de REKA, ou il est abîmé." };
    return reka::read ([&zip] (const char* name, std::size_t limit) -> reka::Member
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
    }, file.getFileNameWithoutExtension().toStdString());
}
} // namespace c1202
