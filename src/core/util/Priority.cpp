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
 #include <sys/resource.h>
#endif

namespace c1202::priority
{
#if defined(_WIN32)
bool claimAudioThread() noexcept
{
    thread_local bool asked = false, granted = false;
    if (asked)
        return granted;
    asked = true;

    // Le service multimédia de Windows, prévu pour cela. S'il est arrêté, la plus haute priorité ordinaire.
    DWORD task = 0;
    if (auto* const handle = AvSetMmThreadCharacteristicsW (L"Pro Audio", &task))
    {
        AvSetMmThreadPriority (handle, AVRT_PRIORITY_HIGH);
        granted = true;
    }
    else
        granted = GetLastError() == ERROR_THREAD_ALREADY_IN_TASK || SetThreadPriority (GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL) != 0;
    return granted;
}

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
bool claimAudioThread() noexcept { return true; }
void keepFullSpeed() noexcept {}
void stepAside() noexcept { [[maybe_unused]] const auto refused = setpriority (PRIO_PROCESS, 0, 10); }
#endif
} // namespace c1202::priority
