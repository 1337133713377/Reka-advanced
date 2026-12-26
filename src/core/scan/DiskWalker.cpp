#include "DiskWalker.h"

#include "PluginBinary.h"
#include "Shortcut.h"
#include "core/util/Paths.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <thread>

#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#else
 #include <sys/resource.h>
 #include <sys/syscall.h>
 #include <unistd.h>
#endif

namespace c1202::scan
{
namespace fs = std::filesystem;

namespace
{
std::int64_t toMilliseconds (fs::file_time_type time)
{
   #if defined(_WIN32)
    return time.time_since_epoch().count() / 10000 - 11644473600000; // centaines de nanosecondes depuis 1601
   #else
    return std::chrono::duration_cast<std::chrono::milliseconds> (std::chrono::file_clock::to_sys (time).time_since_epoch()).count();
   #endif
}

// Le son passe avant l'analyse : ces threads cèdent la place à la console.
void lowerPriority()
{
   #if defined(_WIN32)
    SetThreadPriority (GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
   #else
    setpriority (PRIO_PROCESS, (id_t) syscall (SYS_gettid), 5); // sous Linux, vaut pour ce seul thread
   #endif
}

// Le parcours connaît déjà la nature de chaque élément : la demander ici ne coûte aucun accès au disque.
bool isLink (const fs::directory_entry& entry)
{
    std::error_code error;
   #if defined(_MSC_VER)
    const auto type = entry.symlink_status (error).type();
    return type == fs::file_type::symlink || type == fs::file_type::junction;
   #else
    return entry.is_symlink (error);
   #endif
}

bool isInside (const fs::path& inner, const fs::path& outer)
{
    return std::mismatch (outer.begin(), outer.end(), inner.begin(), inner.end()).first == outer.end();
}

std::uint64_t fingerprint (const fs::path& path, std::uint64_t size, std::int64_t modified)
{
    std::uint64_t h = 1469598103934665603ull; // FNV-1a, puis mélange final
    const auto add = [&h] (std::uint64_t v) { h = (h ^ v) * 1099511628211ull; };
    for (const auto c : path.native())
        add ((std::uint64_t) c);
    add (size);
    add ((std::uint64_t) modified);
    h ^= h >> 32;
    h *= 0xd6e8feb86659fd93ull;
    return h ^ (h >> 32);
}
} // namespace

// Ce que partagent les threads d'un parcours.
struct DiskWalker::Crew
{
    Crew (const WalkRequest& r, const std::function<void (FoundFile)>& f, const RejectedBinaries& k) : request (r), onFound (f), known (k) {}

    const WalkRequest& request;
    const std::function<void (FoundFile)>& onFound;
    const RejectedBinaries& known;
    int size = 1;

    std::mutex mutex; // les travaux en commun, et la fin
    std::condition_variable_any wake;
    std::vector<Job> shared;
    int waiting = 0;
    bool finished = false;
    std::atomic<bool> hungry { false }; // un thread attend du travail

    std::mutex foundMutex; // onFound, `rejected` et `covered`
    RejectedBinaries rejected;
    std::vector<fs::path> covered; // dossiers parcourus, avec les liens suivis : aucun n'est lu deux fois
    std::set<fs::path> emitted;    // cibles de liens déjà signalées
    std::unordered_set<std::string> foreign; // où ne pas descendre

    // Un dossier atteint par un lien n'est suivi que s'il n'est ni dans un dossier déjà parcouru, ni au-dessus.
    bool claim (const fs::path& folder)
    {
        const std::scoped_lock lock (foundMutex);
        if (std::any_of (covered.begin(), covered.end(), [&] (const fs::path& c) { return isInside (folder, c) || isInside (c, folder); }))
            return false;
        covered.push_back (folder);
        return true;
    }
};

bool DiskWalker::run (const WalkRequest& request, const std::function<void (FoundFile)>& onFound, std::stop_token stop)
{
    for (auto* counter : { &folders, &files, &found, &denied, &brokenLinks })
        counter->store (0);
    fraction.store (0.0);

    Crew crew (request, onFound, rejected);
    std::vector<fs::path> roots;
    if (request.wholeComputer)
    {
        roots = computerRoots();
       #if ! defined(_WIN32)
        std::ifstream mounts ("/proc/self/mounts");
        crew.foreign = foreignMounts (std::string (std::istreambuf_iterator<char> (mounts), {}));
       #endif
    }
    const auto drives = roots.size();
    for (const auto& folder : request.folders)
    {
        const auto root = realFolder (folder);
        std::error_code error;
        if (! fs::is_directory (root, error))
        {
            ++(error == std::errc::permission_denied ? denied : brokenLinks);
            continue;
        }
        // Un dossier contenu dans un autre, ou sur un disque parcouru en entier, serait lu deux fois.
        const auto onDrive = [&] (const fs::path& drive) { return isInside (root, drive); };
        const bool unreached = isLeftAside (root) || std::any_of (crew.foreign.begin(), crew.foreign.end(), [&root] (const std::string& mount) { return isInside (root, mount); });
        if ((! unreached && std::any_of (roots.begin(), roots.begin() + (std::ptrdiff_t) drives, onDrive))
            || std::any_of (roots.begin() + (std::ptrdiff_t) drives, roots.end(), onDrive))
            continue;
        roots.erase (std::remove_if (roots.begin() + (std::ptrdiff_t) drives, roots.end(), [&root] (const fs::path& r) { return isInside (r, root); }), roots.end());
        roots.push_back (root);
    }
    crew.covered = roots;
    for (const auto& root : roots)
        crew.shared.push_back ({ root, 0.0, 0 });
    for (auto& job : crew.shared)
        job.weight = 1.0 / (double) crew.shared.size();

    // Plus de threads que de cœurs : ils attendent surtout le disque.
    crew.size = request.threads > 0 ? request.threads : std::clamp ((int) std::thread::hardware_concurrency() * 2, 4, 16);
    {
        std::vector<std::jthread> threads;
        for (int i = 0; i < crew.size; ++i)
            threads.emplace_back ([this, &crew, stop] { work (crew, stop); });
    }
    const bool complete = ! stop.stop_requested();
    if (complete && request.wholeComputer)
        rejected = std::move (crew.rejected); // ce qui a disparu est oublié
    else
        rejected.merge (crew.rejected);
    if (complete)
        fraction.store (1.0);
    return complete;
}

WalkProgress DiskWalker::progress() const
{
    WalkProgress p { folders.load(), files.load(), found.load(), denied.load(), brokenLinks.load(), std::clamp (fraction.load(), 0.0, 1.0), {} };
    const std::scoped_lock lock (currentMutex);
    p.current = fromFoundPath (current);
    return p;
}

void DiskWalker::announce (const fs::path& folder)
{
    // Une vingtaine de fois par seconde suffit à l'œil.
    const auto now = std::chrono::duration_cast<std::chrono::milliseconds> (std::chrono::steady_clock::now().time_since_epoch()).count();
    auto last = lastAnnounce.load (std::memory_order_relaxed);
    if (now - last < 50 || ! lastAnnounce.compare_exchange_strong (last, now, std::memory_order_relaxed))
        return;
    const std::scoped_lock lock (currentMutex);
    current = folder;
}

void DiskWalker::work (Crew& crew, std::stop_token stop)
{
    lowerPriority();
    std::vector<Job> mine;
    while (! stop.stop_requested())
    {
        if (mine.empty())
        {
            std::unique_lock lock (crew.mutex);
            if (crew.shared.empty())
            {
                if (++crew.waiting == crew.size) // plus rien nulle part
                {
                    crew.finished = true;
                    crew.wake.notify_all();
                    return;
                }
                crew.hungry.store (true, std::memory_order_relaxed);
                crew.wake.wait (lock, stop, [&crew] { return crew.finished || ! crew.shared.empty(); });
                if (crew.finished || crew.shared.empty())
                    return;
                --crew.waiting;
            }
            mine.push_back (std::move (crew.shared.back()));
            crew.shared.pop_back();
            crew.hungry.store (crew.waiting > 0 && crew.shared.empty(), std::memory_order_relaxed);
        }
        const auto job = std::move (mine.back());
        mine.pop_back();
        readFolder (crew, job, mine, stop);

        if (mine.size() > 1 && crew.hungry.load (std::memory_order_relaxed))
        {
            // Cède ses plus anciens dossiers, les plus proches de la racine : ce sont les plus gros morceaux.
            const std::scoped_lock lock (crew.mutex);
            const auto half = mine.begin() + (std::ptrdiff_t) (mine.size() / 2);
            crew.shared.insert (crew.shared.end(), std::make_move_iterator (mine.begin()), std::make_move_iterator (half));
            mine.erase (mine.begin(), half);
            crew.hungry.store (false, std::memory_order_relaxed);
            crew.wake.notify_all();
        }
    }
}

void DiskWalker::readFolder (Crew& crew, const Job& job, std::vector<Job>& next, std::stop_token stop)
{
    announce (job.folder);
    folders.fetch_add (1, std::memory_order_relaxed);
    const auto firstChild = next.size();
    const bool everything = crew.request.wholeComputer;

    const auto report = [&] (FileKind kind, const fs::path& path, std::int64_t modified)
    {
        const std::scoped_lock lock (crew.foundMutex);
        found.fetch_add (1, std::memory_order_relaxed);
        crew.onFound ({ kind, path, modified });
    };
    const auto examine = [&] (const fs::directory_entry& entry, FileKind kind)
    {
        std::error_code error;
        const auto written  = entry.last_write_time (error);
        const auto modified = error ? 0 : toMilliseconds (written);
        if (kind == FileKind::vst2)
        {
            const auto size = entry.file_size (error);
            const auto mark = fingerprint (entry.path(), error ? 0 : size, modified);
            const auto reject = [&] { const std::scoped_lock lock (crew.foundMutex); crew.rejected.insert (mark); };
            if (crew.known.contains (mark))
                return reject();
            const auto binary = readPluginBinary (entry.path());
            if (! binary) // illisible aujourd'hui, peut-être pas demain
                return;
            if (! binary->vst2 || binary->vst3)
                return reject();
        }
        report (kind, entry.path(), modified);
    };
    // Dans un dossier choisi, un lien compte comme ce qu'il désigne. Pour tout l'ordinateur, sa cible sera lue à sa place.
    const auto follow = [&] (const fs::path& link, const fs::path& target)
    {
        std::error_code error;
        const auto real = fs::canonical (target, error);
        if (error)
            return (void) ++brokenLinks;
        const fs::directory_entry entry (real, error);
        const bool isFolder = entry.is_directory (error);
        if (const auto kind = kindOf (real.filename().native(), isFolder))
        {
            {
                const std::scoped_lock lock (crew.foundMutex);
                if (std::any_of (crew.covered.begin(), crew.covered.end(), [&] (const fs::path& c) { return isInside (real, c); }) || ! crew.emitted.insert (real).second)
                    return;
            }
            examine (entry, *kind);
        }
        else if (isFolder && ! isSkippedName (link.filename().native(), false) && crew.claim (real))
            next.push_back ({ real, 0.0, 1 });
    };

    std::size_t seen = 0;
    std::error_code error;
    try
    {
        fs::directory_iterator it (job.folder, error);
        for (const fs::directory_iterator end; ! error && it != end; it.increment (error))
        {
            if ((++seen & 255) == 0 && stop.stop_requested())
                return;
            const auto& entry = *it;
            const auto& full  = entry.path().native();
            const auto slash  = full.find_last_of (fs::path::preferred_separator);
            const auto name   = NameView (full).substr (slash == NameView::npos ? 0 : slash + 1);

            if (isLink (entry))
            {
                std::error_code status;
                if (! everything)
                    follow (entry.path(), entry.path());
                else if (kindOf (name, false) && kindOf (name, false) != FileKind::vst2 && ! fs::exists (entry.path(), status))
                    ++brokenLinks;
                continue;
            }
            std::error_code status;
            const bool isFolder = entry.is_directory (status);
            const auto kind = kindOf (name, isFolder);
            if (kind)
                examine (entry, *kind);
            else if (isFolder)
            {
                if (isSkippedName (name, everything))
                    continue;
                if (everything && job.depth < kDeepestSkippedPath && isSkippedPath (entry.path().relative_path()))
                    continue;
               #if ! defined(_WIN32)
                if (everything && crew.foreign.contains (full))
                    continue;
               #endif
                next.push_back ({ entry.path(), 0.0, job.depth + 1 });
            }
           #if defined(_WIN32)
            else if (! everything && entry.path().extension() == L".lnk")
            {
                if (const auto target = readShortcut (entry.path()))
                    follow (entry.path(), *target);
            }
           #endif
        }
    }
    catch (const std::exception&) // mémoire épuisée, nom de fichier impossible : ce dossier est abandonné, pas l'analyse
    {
        ++denied;
    }
    if (error)
        ++denied;
    files.fetch_add (seen, std::memory_order_relaxed);

    // L'avancement : la part du dossier se divise entre lui et ses sous-dossiers.
    const double share = job.weight / (double) (next.size() - firstChild + 1);
    for (auto i = firstChild; i < next.size(); ++i)
        next[i].weight = share;
    fraction.fetch_add (share, std::memory_order_relaxed);
}

fs::path realFolder (const fs::path& folder)
{
    std::error_code error;
    auto real = fs::weakly_canonical (folder, error);
    return error || real.empty() ? folder : real;
}

std::unordered_set<std::string> foreignMounts (std::string_view mounts)
{
    static constexpr std::string_view disks[] { "bcachefs", "btrfs", "exfat", "ext2", "ext3", "ext4", "f2fs", "fuseblk", "jfs", "ntfs", "ntfs3", "overlay", "reiserfs", "vfat", "xfs", "zfs" };
    std::unordered_set<std::string> result;
    std::istringstream lines { std::string (mounts) };
    for (std::string line, device, folder, type; std::getline (lines, line);)
    {
        std::istringstream fields (line);
        if (! (fields >> device >> folder >> type) || folder == "/" || std::ranges::find (disks, type) != std::end (disks))
            continue;
        std::string plain; // une espace s'y écrit \040
        for (std::size_t i = 0; i < folder.size(); ++i)
            if (folder[i] == '\\' && i + 3 < folder.size())
            {
                plain += (char) ((folder[i + 1] - '0') * 64 + (folder[i + 2] - '0') * 8 + folder[i + 3] - '0');
                i += 3;
            }
            else
                plain += folder[i];
        result.insert (plain);
    }
    return result;
}

std::vector<fs::path> computerRoots()
{
    std::vector<fs::path> roots;
   #if defined(_WIN32)
    const auto drives = GetLogicalDrives();
    for (int d = 0; d < 26; ++d)
        if ((drives >> d) & 1)
        {
            const std::wstring root { (wchar_t) (L'A' + d), L':', L'\\' };
            if (const auto type = GetDriveTypeW (root.c_str()); type == DRIVE_FIXED || type == DRIVE_REMOVABLE)
                roots.emplace_back (root);
        }
   #else
    roots.emplace_back ("/");
    std::error_code error;
    if (fs::is_directory ("/run/media", error)) // clés et disques externes ; le reste de /run est écarté
        roots.emplace_back ("/run/media");
   #endif
    return roots;
}
} // namespace c1202::scan
