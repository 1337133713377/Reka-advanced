#include "LibraryIndex.h"

#include "core/util/TextFold.h"

#include <algorithm>
#include <tuple>

namespace c1202
{
namespace
{
std::vector<std::string> wordsOf (const std::string& text)
{
    std::vector<std::string> words;
    const auto folded = foldText (text);
    for (std::size_t i = 0; (i = folded.find_first_not_of (' ', i)) != std::string::npos;)
    {
        const auto end = std::min (folded.find (' ', i), folded.size());
        words.push_back (folded.substr (i, end - i));
        i = end;
    }
    return words;
}

bool isInFolder (const std::string& path, const std::string& folder)
{
    return folder.empty() || (path.size() > folder.size() && path.starts_with (folder) && (path[folder.size()] == '/' || path[folder.size()] == '\\' || folder.back() == '/' || folder.back() == '\\'));
}

// Un nom qui commence par ce qui est tapé passe devant celui qui ne fait que le contenir.
int rank (const std::string& name, const std::vector<std::string>& words)
{
    if (words.empty() || name.starts_with (words.front()))
        return 0;
    const auto at = name.find (words.front());
    return at == std::string::npos ? 3 : name[at - 1] == ' ' ? 1 : 2;
}
} // namespace

const char* kindName (scan::FileKind kind)
{
    switch (kind)
    {
        case scan::FileKind::vst2:   return "VST2";
        case scan::FileKind::reka:   return ".reka";
        case scan::FileKind::rekafx: return ".rekafx";
        case scan::FileKind::rpp:    return ".rpp";
        case scan::FileKind::vst3:   break;
    }
    return "VST3";
}

std::string folderOf (const std::string& path)
{
    const auto slash = path.find_last_of ("/\\");
    return slash == std::string::npos ? std::string() : path.substr (0, std::max<std::size_t> (slash, 1));
}

int compareNatural (const std::string& a, const std::string& b)
{
    const auto isDigit = [] (char c) { return c >= '0' && c <= '9'; };
    std::size_t i = 0, j = 0;
    while (i < a.size() && j < b.size())
    {
        if (isDigit (a[i]) && isDigit (b[j]))
        {
            const auto number = [&isDigit] (const std::string& s, std::size_t& at)
            {
                while (at < s.size() && s[at] == '0')
                    ++at;
                const auto start = at;
                while (at < s.size() && isDigit (s[at]))
                    ++at;
                return std::string_view (s).substr (start, at - start);
            };
            const auto x = number (a, i), y = number (b, j);
            if (x.size() != y.size())
                return x.size() < y.size() ? -1 : 1;
            if (const int order = x.compare (y); order != 0)
                return order;
        }
        else if (a[i] != b[j])
            return (unsigned char) a[i] < (unsigned char) b[j] ? -1 : 1;
        else
            ++i, ++j;
    }
    return (i < a.size() ? 1 : 0) - (j < b.size() ? 1 : 0);
}

void LibraryIndex::assign (std::vector<LibraryItem> items)
{
    list = std::move (items);
    prepared.clear();
    prepared.reserve (list.size());
    for (const auto& item : list)
    {
        Prepared p { foldText (item.name), foldText (item.maker), foldText (folderOf (item.path)), {} };
        p.all = p.name + '\n' + p.maker + '\n' + foldText (item.path) + '\n' + foldText (kindName (item.kind));
        for (const auto& effect : item.contents)
            (p.all += '\n') += foldText (effect);
        prepared.push_back (std::move (p));
    }
}

bool LibraryIndex::matches (std::size_t i, const std::vector<std::string>& words, const std::string& folder) const
{
    return isInFolder (list[i].path, folder)
        && std::ranges::all_of (words, [&all = prepared[i].all] (const std::string& w) { return all.find (w) != std::string::npos; });
}

std::vector<int> LibraryIndex::find (const LibraryQuery& query) const
{
    const auto words = wordsOf (query.text);
    std::vector<int> found;
    for (std::size_t i = 0; i < list.size(); ++i)
        if (query.kinds[(std::size_t) list[i].kind] && matches (i, words, query.folder))
            found.push_back ((int) i);

    const auto byName = [this] (int a, int b)
    {
        if (const int order = compareNatural (prepared[(std::size_t) a].name, prepared[(std::size_t) b].name); order != 0)
            return order;
        const auto &x = list[(std::size_t) a], &y = list[(std::size_t) b];
        return std::tie (x.kind, x.path, x.id) < std::tie (y.kind, y.path, y.id) ? -1 : 1;
    };
    const auto compare = [&] (int a, int b) -> int
    {
        const auto &x = list[(std::size_t) a], &y = list[(std::size_t) b];
        const auto &p = prepared[(std::size_t) a], &q = prepared[(std::size_t) b];
        switch (query.sort)
        {
            case LibraryQuery::Sort::kind:     return (int) x.kind - (int) y.kind;
            case LibraryQuery::Sort::maker:    return p.maker.empty() != q.maker.empty() ? (p.maker.empty() ? 1 : -1) : compareNatural (p.maker, q.maker);
            case LibraryQuery::Sort::folder:   return compareNatural (p.folder, q.folder);
            case LibraryQuery::Sort::modified: return x.modified == y.modified ? 0 : x.modified > y.modified ? -1 : 1; // le plus récent d'abord
            case LibraryQuery::Sort::name:     break;
        }
        return rank (p.name, words) - rank (q.name, words);
    };
    std::sort (found.begin(), found.end(), [&] (int a, int b)
    {
        if (a == b)
            return false;
        const int order = compare (a, b);
        const bool nameDecides = order == 0;
        const bool reversed = query.descending && (! nameDecides || query.sort == LibraryQuery::Sort::name);
        const int result = nameDecides ? byName (a, b) : order;
        return reversed ? result > 0 : result < 0;
    });
    return found;
}

std::array<int, scan::kNumKinds> LibraryIndex::counts (const LibraryQuery& query) const
{
    const auto words = wordsOf (query.text);
    std::array<int, scan::kNumKinds> result {};
    for (std::size_t i = 0; i < list.size(); ++i)
        if (matches (i, words, query.folder))
            ++result[(std::size_t) list[i].kind];
    return result;
}

std::vector<std::string> LibraryIndex::folders() const
{
    std::vector<std::string> result;
    for (const auto& item : list)
        result.push_back (folderOf (item.path));
    std::ranges::sort (result);
    result.erase (std::unique (result.begin(), result.end()), result.end());
    std::erase (result, std::string());
    return result;
}
} // namespace c1202
