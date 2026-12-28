#include "RackWorker.h"

#include "core/util/Priority.h"
#include "core/util/ScopedNoDenormals.h"

#include <chrono>

namespace c1202
{
namespace { thread_local bool onWorker = false; }

bool RackWorker::isCurrentThread() noexcept { return onWorker; }

RackWorker::RackWorker (void* rack, Run run) : owner (rack), work (run), thread ([this] { loop(); }) {}

RackWorker::~RackWorker()
{
    stopping.store (true);
    wake.release();
}

void RackWorker::waitUntilIdle() const
{
    while (unfinished.load (std::memory_order_acquire) != 0)
        std::this_thread::sleep_for (std::chrono::milliseconds (1));
}

bool RackWorker::submit (const Job& job) noexcept
{
    unfinished.fetch_add (1, std::memory_order_relaxed);
    if (! jobs.push (job))
    {
        unfinished.fetch_sub (1, std::memory_order_relaxed);
        return false;
    }
    wake.release();
    return true;
}

void RackWorker::loop() noexcept
{
    onWorker = true;
    for (;;)
    {
        wake.acquire();
        const ScopedNoDenormals noDenormals; // à chaque réveil : un plugin peut avoir touché à ce réglage
        priority::claimEffectThread();
        for (Job job; jobs.pop (job);)
        {
            work (owner, job);
            unfinished.fetch_sub (1, std::memory_order_release);
        }
        if (stopping.load())
            return;
    }
}
} // namespace c1202
