#include "Priority.h"

#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
 #include <avrt.h>
 #ifndef PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION // SDK d'avant Windows 11
  #define PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION 0x4
 #endif
#else
 #include <atomic>
 #include <mutex>
 #include <pthread.h>
 #include <sched.h>
 #include <sys/resource.h>
#endif

namespace c1202::priority
{
#if defined(_WIN32)
namespace
{
bool claim (AVRT_PRIORITY wanted, int fallback) noexcept
{
    thread_local bool asked = false, granted = false;
    if (asked)
        return granted;
    asked = true;

    // Le service multimédia de Windows, prévu pour cela. S'il est arrêté, la plus haute priorité ordinaire.
    DWORD task = 0;
    if (auto* const handle = AvSetMmThreadCharacteristicsW (L"Pro Audio", &task))
    {
        AvSetMmThreadPriority (handle, wanted);
        granted = true;
    }
    else
        granted = GetLastError() == ERROR_THREAD_ALREADY_IN_TASK || SetThreadPriority (GetCurrentThread(), fallback) != 0;
    return granted;
}
} // namespace

bool claimAudioThread() noexcept { return claim (AVRT_PRIORITY_HIGH, THREAD_PRIORITY_TIME_CRITICAL); }
// Derrière Voicemeeter et notre propre callback : les effets ont de l'avance, eux non.
void claimEffectThread() noexcept { claim (AVRT_PRIORITY_LOW, THREAD_PRIORITY_HIGHEST); }
void offerRealtime (RealtimeGrant, void*) noexcept {}

void keepFullSpeed() noexcept
{
    PROCESS_POWER_THROTTLING_STATE state {};
    state.Version     = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    state.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED | PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION;
    state.StateMask   = 0; // ni l'un ni l'autre
    if (SetProcessInformation (GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof (state)))
        return;
    state.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED; // Windows 10 ne connaît que celui-ci
    SetProcessInformation (GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof (state));
}

void stepAside() noexcept { SetPriorityClass (GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS); }
#else
namespace
{
std::mutex granting; // protège les deux suivants
RealtimeGrant grant = nullptr;
void* grantContext = nullptr;
std::atomic<int> offers { 1 };
} // namespace

bool claimAudioThread() noexcept { return true; }

void claimEffectThread() noexcept
{
    thread_local int seen = 0;
    thread_local bool granted = false;
    if (granted || seen == offers.load (std::memory_order_acquire))
        return;
    seen = offers.load (std::memory_order_acquire);
    sched_param wanted {}; // permis à qui est dans le groupe « audio » ; sinon, le serveur audio passe par RealtimeKit
    wanted.sched_priority = 10;
    granted = pthread_setschedparam (pthread_self(), SCHED_FIFO | SCHED_RESET_ON_FORK, &wanted) == 0;
    const std::scoped_lock lock (granting);
    granted = granted || (grant != nullptr && grant (grantContext));
}

void offerRealtime (RealtimeGrant how, void* context) noexcept
{
    const std::scoped_lock lock (granting);
    grant        = how;
    grantContext = context;
    offers.fetch_add (1, std::memory_order_release);
}

void keepFullSpeed() noexcept {}
void stepAside() noexcept { [[maybe_unused]] const auto refused = setpriority (PRIO_PROCESS, 0, 10); }
#endif
} // namespace c1202::priority
