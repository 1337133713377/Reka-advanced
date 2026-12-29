#include "Rack.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>
#include <utility>

namespace c1202
{
void Rack::setEntries (std::vector<Entry> entries)
{
    // Un slot nouveau doit être prêt avant d'être visible du thread audio. Ceux déjà en service, ici ou
    // dans un autre rack, gardent leur état : l'audio peut encore être en train de les utiliser.
    if (maxBlock > 0)
        for (auto& e : entries)
            if (! e.slot->isPreparedFor (rate, maxBlock))
                e.slot->prepare (rate, maxBlock);

    chain = std::move (entries);
    empty.store (chain.empty());
    publishPlan();
}

void Rack::prepare (double sampleRate, int maxBlockSize, int leastMargin)
{
    waitUntilIdle();
    rate     = sampleRate;
    maxBlock = maxBlockSize;
    active.prepare (sampleRate);
    active.snap (bypassed.load() ? 0.0f : 1.0f);
    change.prepare (sampleRate, 0.005);
    change.snap (1.0f);
    decay   = (float) std::exp (-1.0 / (0.002 * sampleRate));
    begun   = false;
    swapNow = true; // l'audio est suspendu : rien à fondre, et les tampons de l'ancienne chaîne ne conviennent plus
    played = vainSince = 0;
    spare.store (-1);
    vain = justMissed = 0;
    margin.store (std::clamp (leastMargin, maxBlock, std::max (maxBlock, EffectLead::kLongestPeriod)));
    for (auto& e : chain)
        e.slot->prepare (sampleRate, maxBlockSize);
    publishPlan();
}

void Rack::setProtected (bool wanted)
{
    if (std::exchange (protect, wanted) != wanted)
        publishPlan();
}

void Rack::publishPlan()
{
    latency.store (computeLatency());
    const bool apart = protect && std::any_of (chain.begin(), chain.end(), [] (const Entry& e) { return e.slot->mayStall(); });
    if (apart && worker == nullptr)
        worker = std::make_unique<RackWorker> (this, &Rack::runJob);
    offloaded.store (apart);
    if (maxBlock > 0)
        plan.publish (buildPlan());
}

void Rack::service()
{
    plan.collect();
    if (maxBlock > 0 && computeLatency() != latency.load())
        publishPlan();
}

int Rack::computeLatency() const noexcept
{
    int total = 0, stage = 0;
    for (size_t i = 0; i < chain.size(); ++i)
    {
        if (i == 0 || ! chain[i].parallel)
        {
            total += stage;
            stage = 0;
        }
        stage = std::max (stage, chain[i].slot->latencySamples());
    }
    return std::min (total + stage, kMaxCompensatedLatency);
}

std::unique_ptr<Rack::Plan> Rack::buildPlan() const
{
    auto p = std::make_unique<Plan>();
    for (size_t i = 0; i < chain.size(); ++i)
    {
        if (i == 0 || ! chain[i].parallel)
            p->stages.emplace_back();
        Branch branch;
        branch.slot = chain[i].slot;
        p->stages.back().branches.push_back (std::move (branch));
    }

    for (auto& stage : p->stages)
    {
        if (stage.branches.size() < 2)
            continue; // un étage en série se traite sur place
        int slowest = 0;
        for (auto& b : stage.branches)
            slowest = std::max (slowest, b.slot->latencySamples());
        for (auto& b : stage.branches)
        {
            b.alignment = slowest - b.slot->latencySamples();
            for (size_t ch = 0; ch < 2; ++ch)
            {
                b.delay[ch].prepare (b.alignment);
                b.buffer[ch].assign ((size_t) maxBlock, 0.0f);
            }
        }
    }

    p->chainLatency = computeLatency();
    if (offloaded.load())
    {
        auto x = std::make_unique<Exchange>();
        size_t size = 1;
        while (size < (size_t) (EffectLead::kLongestPeriod + 8 * maxBlock + GapFiller::reach (rate)))
            size <<= 1;
        x->mask = size - 1;
        for (size_t ch = 0; ch < 2; ++ch)
        {
            x->in[ch].assign (size, 0.0f);
            x->out[ch].assign (size, 0.0f);
            x->work[ch].assign ((size_t) maxBlock, 0.0f);
        }
        x->rate     = rate;
        x->margin   = margin.load();
        x->pushed   = EffectLead::kLongestPeriod; // avant : du silence, déjà « traité »
        x->nextFrom = x->pushed - x->margin;
        x->done.store (x->pushed);
        x->trust.prepare (rate, 0.010);
        x->trust.snap (1.0f);
        x->filler.prepare (rate);
        p->exchange = std::move (x);
    }
    for (size_t ch = 0; ch < 2; ++ch)
    {
        p->dryDelay[ch].prepare (p->exchange != nullptr ? std::min (p->chainLatency + EffectLead::kLongestPeriod, kMaxCompensatedLatency) : p->chainLatency);
        p->dry[ch].assign ((size_t) maxBlock, 0.0f);
        p->input[ch].assign ((size_t) maxBlock, 0.0f);
    }
    p->fade.assign ((size_t) maxBlock, 0.0f);
    return p;
}

// --- Thread audio ---------------------------------------------------------------------------
void Rack::beginBlock (int numSamples, int lead, Clock::time_point patience) noexcept
{
    begun = true;
    patienceEnd = patience;
    played += numSamples;
    if (plan.hasNext())
    {
        const auto* current = plan.held();
        const bool unusable = swapNow || current == nullptr || numSamples > (int) current->fade.size();
        if (unusable || (change.value() == 0.0f && ! change.isSmoothing()))
        {
            plan.acquire();
            swapNow = false;
            if (unusable)
                change.snap (1.0f);
        }
    }
    change.setTarget (plan.hasNext() ? 0.0f : 1.0f);

    // La marge ne change qu'ici : liveLatency() vaut pour tout le bloc.
    if (lead > 0)
        margin.store (std::min (std::max (lead, numSamples), EffectLead::kLongestPeriod), std::memory_order_relaxed);
    if (auto* p = plan.held(); p != nullptr && p->exchange != nullptr)
        p->exchange->margin = margin.load (std::memory_order_relaxed);
}

int Rack::liveLatency() const noexcept
{
    const auto* p = plan.held();
    return p != nullptr && ! p->stages.empty() ? p->latency() : 0;
}

bool Rack::isIdle() const noexcept
{
    const auto* p = plan.held();
    return (p == nullptr || p->stages.empty()) && ! plan.hasNext() && ! change.isSmoothing() && change.value() == 1.0f;
}

bool Rack::process (float* const* stereo, int numSamples) noexcept
{
    if (! std::exchange (begun, false))
    {
        beginBlock (numSamples);
        begun = false;
    }
    auto* p = plan.held();
    if (p == nullptr || numSamples > (int) p->fade.size())
        return false;

    // Le même fondu avant et après les effets : avant, pour que rien n'y entre d'un coup ; après, pour ce qu'ils
    // gardaient en mémoire.
    const bool fading = change.isSmoothing() || change.value() != 1.0f;
    const auto applyFade = [&]
    {
        for (size_t ch = 0; ch < 2; ++ch)
            for (int i = 0; i < numSamples; ++i)
                stereo[ch][i] *= p->fade[(size_t) i];
    };
    if (fading)
    {
        for (int i = 0; i < numSamples; ++i)
            p->fade[(size_t) i] = change.next();
        applyFade();
    }
    if (p->stages.empty())
    {
        load.store (0.0f, std::memory_order_relaxed);
        return false;
    }
    processPlan (*p, stereo, numSamples);
    if (fading)
        applyFade();
    return true;
}

void Rack::processPlan (Plan& current, float* const* stereo, int numSamples) noexcept
{
    auto* p = &current;
    for (size_t ch = 0; ch < 2; ++ch)
    {
        std::copy_n (stereo[ch], numSamples, p->dry[ch].data());
        p->dryDelay[ch].process (p->dry[ch].data(), numSamples, p->latency());
    }

    active.setTarget (bypassed.load (std::memory_order_relaxed) ? 0.0f : 1.0f);
    if (active.value() == 0.0f && ! active.isSmoothing())
    {
        for (size_t ch = 0; ch < 2; ++ch)
            std::copy_n (p->dry[ch].data(), numSamples, stereo[ch]);
        if (auto* x = p->exchange.get()) // au retour, rien de ce qui précède ne doit s'entendre
        {
            x->validFrom = x->pushed;
            x->trust.snap (0.0f);
            x->filler.clear();
            x->missed = 0;
            x->step   = {};
        }
        load.store (0.0f, std::memory_order_relaxed);
        return;
    }

    if (p->exchange != nullptr)
        processExchange (*p, stereo, numSamples);
    else
        processStages (*p, stereo, numSamples);

    if (active.isSmoothing())
        for (int i = 0; i < numSamples; ++i)
        {
            const float a = active.next();
            for (size_t ch = 0; ch < 2; ++ch)
                stereo[ch][i] = p->dry[ch][(size_t) i] + (stereo[ch][i] - p->dry[ch][(size_t) i]) * a;
        }
}

// Une carte qui livre plusieurs blocs d'affilée ne laisse pas aux effets le temps de les calculer, même légers : attendre
// une ou deux millisecondes évite alors un raccord. Jamais au-delà de `patienceEnd`, et une seule fois par retard.
std::int64_t Rack::awaitResult (Exchange& x, std::int64_t needed) const noexcept
{
    auto done = x.done.load (std::memory_order_acquire);
    while (done < needed && Clock::now() < patienceEnd)
    {
        std::this_thread::yield();
        done = x.done.load (std::memory_order_acquire);
    }
    return done;
}

// Le bloc part au thread du rack, et on reprend ce qu'il a rendu pour celui d'il y a `margin` échantillons.
void Rack::processExchange (Plan& p, float* const* stereo, int n) noexcept
{
    auto& x = *p.exchange;
    auto done = x.done.load (std::memory_order_acquire);
    if (x.stalled && done == x.pushed)
    {
        x.stalled   = false;
        x.validFrom = x.pushed;
    }
    const auto from = x.pushed - x.margin;
    if (! x.stalled)
    {
        x.stalled = x.pushed + n - done > (std::int64_t) x.mask + 1;
        if (! x.stalled)
        {
            for (size_t ch = 0; ch < 2; ++ch)
                for (int i = 0; i < n; ++i)
                    x.in[ch][(size_t) (x.pushed + i) & x.mask] = stereo[ch][i];
            x.jobs.fetch_add (1, std::memory_order_relaxed);
            if (worker->submit ({ &p, n }))
                x.pushed += n;
            else
            {
                x.jobs.fetch_sub (1, std::memory_order_relaxed);
                x.stalled = true;
            }
        }
    }

    const bool usable = ! x.stalled && from >= x.validFrom; // faux juste après une interruption : ce n'est pas un retard
    if (usable && (double) x.pushed > EffectLead::kLongestPeriod + rate)
        if (const int left = (int) std::max<std::int64_t> (0, done - from - n), least = spare.load (std::memory_order_relaxed); least < 0 || left < least)
            spare.store (left, std::memory_order_relaxed);
    if (usable && x.missed == 0 && done < from + n)
        done = awaitResult (x, from + n);
    const bool ready  = usable && done >= from + n;
    if (ready)
    {
        for (size_t ch = 0; ch < 2; ++ch)
            for (int i = 0; i < n; ++i)
                stereo[ch][i] = x.out[ch][(size_t) (from + i) & x.mask];
        if (x.missed > 0)
            noteMissed (x);
    }
    else if (usable || x.stalled)
    {
        if (x.missed == 0)
        {
            lastGap.store (0, std::memory_order_relaxed); // connu à la fin du retard
            lates.fetch_add (1, std::memory_order_relaxed);
        }
        x.missed += n;
    }

    const bool steady = x.trust.value() == 1.0f && ! x.trust.isSmoothing();
    if (ready && steady && x.nextFrom == from && x.step[0] == 0.0f && x.step[1] == 0.0f)
    {
        // Presque toujours. Le niveau est suivi pour que le remplacement, un jour, ait le même.
        float wet = 0.0f, dry = 0.0f;
        for (size_t ch = 0; ch < 2; ++ch)
            for (int i = 0; i < n; ++i)
            {
                wet += stereo[ch][i] * stereo[ch][i];
                dry += p.dry[ch][(size_t) i] * p.dry[ch][(size_t) i];
            }
        const float k = std::min (1.0f, (float) n / (0.05f * (float) x.rate));
        x.wetPower += (wet / (float) n - x.wetPower) * k;
        x.dryPower += (dry / (float) n - x.dryPower) * k;
    }
    else
        coverGap (p, stereo, n, ready, from, done);
    x.nextFrom = x.pushed - x.margin;
    for (size_t ch = 0; ch < 2; ++ch)
        x.last[ch] = stereo[ch][n - 1];
}

// Le rendu des effets manque, ou reprend ailleurs (la marge a changé) : on prolonge ce qui jouait, puis on y revient en fondu.
void Rack::coverGap (Plan& p, float* const* stereo, int n, bool ready, std::int64_t from, std::int64_t done) noexcept
{
    auto& x = *p.exchange;
    const bool steady = x.trust.value() == 1.0f && ! x.trust.isSmoothing();
    const bool jump   = ready ? x.nextFrom != from : x.trust.value() != 0.0f;
    int head = 0; // début du bloc déjà rendu par les effets : autant s'en servir
    if (jump && steady)
    {
        if (! ready && x.nextFrom == from)
            head = (int) std::clamp<std::int64_t> (done - from, 0, n - 1);
        const auto edge = x.nextFrom + head;
        for (size_t ch = 0; ch < 2; ++ch)
            for (int i = 0; i < head; ++i)
                stereo[ch][i] = x.out[ch][(size_t) (from + i) & x.mask];
        x.filler.start (x.out, edge, x.validFrom);
        x.step = {};
    }
    else if (jump) // pendant le retour du précédent : le remplacement reprend là où il en est
        for (size_t ch = 0; ch < 2; ++ch)
            x.step[ch] = (x.last[ch] - x.lastFill[ch]) * decay;
    if (jump)
    {
        joins.fetch_add (1, std::memory_order_relaxed);
        x.trust.snap (0.0f);
    }
    if (ready)
        x.trust.setTarget (1.0f);

    const float level = ! dryWhenLate ? 0.0f : x.dryPower > 1.0e-10f ? std::min (2.0f, std::sqrt (x.wetPower / x.dryPower)) : 1.0f;
    for (int i = head; i < n; ++i)
    {
        const float t = x.trust.next();
        const auto fill = x.filler.next ({ p.dry[0][(size_t) i] * level, p.dry[1][(size_t) i] * level });
        for (size_t ch = 0; ch < 2; ++ch)
        {
            stereo[ch][i] = (ready ? fill[ch] + (stereo[ch][i] - fill[ch]) * t : fill[ch]) + x.step[ch];
            x.step[ch] *= decay;
        }
        x.lastFill = fill;
    }
    for (auto& s : x.step)
        if (std::abs (s) < 1.0e-6f)
            s = 0.0f;
}

void Rack::noteMissed (Exchange& x) noexcept
{
    justMissed = std::exchange (x.missed, 0);
    lastGap.store (justMissed, std::memory_order_relaxed);
    if (margin.load (std::memory_order_relaxed) >= EffectLead::kLongest)
        noteHopeless();
}

// La marge est au plus long, et les retards continuent : le son passerait sans cesse des effets à l'original. Mieux vaut
// couper l'effet le plus lourd, ce que la console affiche.
void Rack::noteHopeless() noexcept
{
    if (vain == 0 || (double) (played - vainSince) > 10.0 * rate)
    {
        vainSince = played;
        vain      = 0;
    }
    if (++vain >= 8)
    {
        vain = 0;
        tooHeavy.store (true, std::memory_order_relaxed);
    }
}

// --- Thread du rack -------------------------------------------------------------------------
void Rack::runJob (void* rack, const RackWorker::Job& job) noexcept
{
    static_cast<Rack*> (rack)->processJob (*static_cast<Plan*> (job.target), job.numSamples);
}

void Rack::processJob (Plan& p, int n) noexcept
{
    auto& x = *p.exchange;
    const auto start = std::chrono::steady_clock::now();
    const auto at    = x.done.load (std::memory_order_relaxed);
    float* stereo[2] { x.work[0].data(), x.work[1].data() };
    for (size_t ch = 0; ch < 2; ++ch)
        for (int i = 0; i < n; ++i)
            stereo[ch][i] = x.in[ch][(size_t) (at + i) & x.mask];
    processStages (p, stereo, n);
    for (size_t ch = 0; ch < 2; ++ch)
        for (int i = 0; i < n; ++i)
            x.out[ch][(size_t) (at + i) & x.mask] = stereo[ch][i];

    // Chaque effet tient dans sa limite, mais pas leur somme : le retard ne se rattraperait jamais. Le plus lourd s'arrête.
    const auto used = (float) (std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count() * x.rate / n);
    workerLoad += (used - workerLoad) * std::min (1.0f, (float) n / (0.2f * (float) x.rate));
    overloaded = workerLoad > 1.0f ? overloaded + n : 0;
    if (tooHeavy.exchange (false, std::memory_order_relaxed) || overloaded > x.rate)
    {
        overloaded = 0;
        RackSlot* heaviest = nullptr;
        for (auto& stage : p.stages)
            for (auto& b : stage.branches)
                if (heaviest == nullptr || b.slot->cpuLoad() > heaviest->cpuLoad())
                    heaviest = b.slot.get();
        if (heaviest != nullptr)
            heaviest->tripOverload();
    }
    x.done.store (at + n, std::memory_order_release);
    x.jobs.fetch_sub (1, std::memory_order_release); // après quoi le plan peut être détruit
}

void Rack::processStages (Plan& current, float* const* stereo, int numSamples) noexcept
{
    auto* p = &current;
    float total = 0.0f;
    for (auto& stage : p->stages)
    {
        if (stage.branches.size() == 1)
        {
            stage.branches[0].slot->process (stereo, numSamples);
            total += stage.branches[0].slot->cpuLoad();
            continue;
        }

        for (size_t ch = 0; ch < 2; ++ch)
        {
            std::copy_n (stereo[ch], numSamples, p->input[ch].data());
            std::fill_n (stereo[ch], numSamples, 0.0f);
        }
        // Moyenne des branches : des branches identiques redonnent exactement le gain unité.
        const float gain = 1.0f / static_cast<float> (stage.branches.size());
        for (auto& b : stage.branches)
        {
            float* channels[2] { b.buffer[0].data(), b.buffer[1].data() };
            for (size_t ch = 0; ch < 2; ++ch)
                std::copy_n (p->input[ch].data(), numSamples, channels[ch]);
            b.slot->process (channels, numSamples);
            total += b.slot->cpuLoad();
            for (size_t ch = 0; ch < 2; ++ch)
            {
                b.delay[ch].process (channels[ch], numSamples, b.alignment);
                for (int i = 0; i < numSamples; ++i)
                    stereo[ch][i] += channels[ch][i] * gain;
            }
        }
    }
    load.store (total, std::memory_order_relaxed);
}
} // namespace c1202
