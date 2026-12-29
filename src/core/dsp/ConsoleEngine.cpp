#include "ConsoleEngine.h"

#include "core/util/Priority.h"
#include "core/util/ScopedNoDenormals.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>

namespace c1202
{
namespace
{
using Clock = std::chrono::steady_clock;

double secondsSince (Clock::time_point start) noexcept
{
    return std::chrono::duration<double> (Clock::now() - start).count();
}

// Plancher du gain utilisé par l'insert post-fader : au minimum du fader le moteur coupe de toute
// façon le signal, mais diviser par zéro n'est pas permis.
constexpr float kMinCompensatedGain = 1.0e-3f;

bool hasActiveSlot (const RackState& rack)
{
    return ! rack.bypass && std::any_of (rack.slots.begin(), rack.slots.end(), [] (const SlotState& s) { return ! s.bypass; });
}

void clear (std::vector<float>& v, int n) noexcept { std::fill_n (v.data(), n, 0.0f); }

float peakOf (const BusBlock& block, size_t bus) noexcept
{
    float top = 0.0f;
    for (const float* side : block.channels[bus])
        for (int i = 0; i < block.numSamples; ++i)
            top = std::max (top, std::abs (side[i]));
    return top;
}

// Une valeur impossible reçue d'un pilote ou d'un jeu resterait à jamais dans la mémoire des filtres.
void removeInvalid (float* x, int n) noexcept
{
    for (int i = 0; i < n; ++i)
        if (! std::isfinite (x[i]))
            x[i] = 0.0f;
}
} // namespace

ConsoleEngine::ConsoleEngine()
{
    for (auto& rack : fxRacks)
        rack.setDryWhenLate (false);
    setState (ConsoleState::makeDefault());
}

Rack& ConsoleEngine::channelRack (int channel, InsertPoint point)
{
    return point == InsertPoint::preFader ? preRacks[(size_t) channel] : postRacks[(size_t) channel];
}

// --- Thread de messages ---------------------------------------------------------------------
void ConsoleEngine::setState (const ConsoleState& s)
{
    Params p {};
    for (size_t c = 0; c < p.channels.size(); ++c)
    {
        const auto& in = s.channels[c];
        auto& out = p.channels[c];
        out.strip     = in.strip;
        out.source    = in.monoSource;
        out.stereo    = spec::isStereoChannel ((int) c);
        out.usb       = in.usbInput;
        out.lowCut    = in.lowCut;
        out.auxPre    = in.auxPreFader;
        out.pfl       = in.pfl;
        out.inputGain = dbToGain (in.gainDb + (in.pad ? spec::kPadDb : 0.0f));
        out.high      = in.eqHighDb;
        out.mid       = in.eqMidDb;
        out.low       = in.eqLowDb;
        out.aux       = dbToGain (in.auxDb);
        for (size_t f = 0; f < out.fx.size(); ++f)
            out.fx[f] = dbToGain (in.fxDb[f]);

        if (out.stereo || out.source == MonoSource::stereo) // balance : n'atténue que le côté opposé
        {
            out.panLeft  = std::min (1.0f, 1.0f - in.pan);
            out.panRight = std::min (1.0f, 1.0f + in.pan);
        }
        else // panoramique à puissance constante, unité au centre
        {
            const float angle = (in.pan + 1.0f) * dsp::kPi / 4.0f;
            out.panLeft  = std::sqrt (2.0f) * std::cos (angle);
            out.panRight = std::sqrt (2.0f) * std::sin (angle);
        }
        p.anyPfl = p.anyPfl || (in.pfl && in.strip != kUnassigned);

        preRacks[c].setBypass (s.rackBypass || in.preFaderInsert.bypass);
        postRacks[c].setBypass (s.rackBypass || in.postFaderInsert.bypass);
    }

    for (size_t f = 0; f < s.fx.size(); ++f)
    {
        const auto& bus = s.fx[f];
        // Sur un bus départ/retour, un rack en bypass laisserait passer le signal direct, qui
        // s'ajouterait au mixage. On coupe donc le retour au lieu de le court-circuiter.
        const bool bypassed = s.rackBypass || ! hasActiveSlot (bus.rack);
        const bool audible  = bus.on && ! bypassed;
        fxRacks[f].setBypass (bypassed);
        p.fxSend[f]  = bus.on ? dbToGain (bus.sendDb) : 0.0f;
        p.fxToMix[f] = audible ? dbToGain (bus.returnToMixDb) : 0.0f;
        p.fxToAux[f] = audible ? dbToGain (bus.returnToAuxDb) : 0.0f;
        p.fxRoutes[f] = bus.routes;
    }
    usbRack.setBypass (s.rackBypass || s.usbReturn.insert.bypass);
    master.setBypass (s.rackBypass || s.master.insert.bypass);

    p.auxMaster  = dbToGain (s.master.auxSendDb);
    p.usbStrip   = s.usbReturn.strip;
    p.mainBus    = s.master.mainBus;
    p.monitorBus = s.master.monitorBus;
    p.auxBus     = s.master.auxBus;
    p.compensate = s.latencyCompensation;
    params.write (p);
}

void ConsoleEngine::service()
{
    forEachRack (*this, [] (Rack& r) { r.service(); });
    if (pluginsProtected() && preparedRate > 0.0)
    {
        if (lead.lacked() > preparedMargin)
            setLearnedMargin (std::max (learned, lead.lacked() / preparedRate));
        else if (learned > 0.0 && lead.lacked() == 0 && audioSeconds.load (std::memory_order_relaxed) > kLongEnough)
        {
            // Dix minutes sans un retard : ce qui n'a jamais servi ne pèsera plus sur la voix au prochain démarrage.
            int spare = -1;
            forEachRack (*this, [&spare] (const Rack& r) { if (const int s = r.leastSpare(); s >= 0 && (spare < 0 || s < spare)) spare = s; });
            if (spare >= 0)
                setLearnedMargin (std::min (learned, (lead.wanted() - spare) / preparedRate + 0.010));
        }
    }

    const double rate = wantedRate.exchange (0.0);
    const int block   = wantedBlock.load();
    if (rate <= 0.0 || (rate == preparedRate && block <= preparedBlock))
        return;

    ready.store (false, std::memory_order_seq_cst);
    while (insideAudio.load (std::memory_order_seq_cst)) // au plus la fin d'un bloc
        std::this_thread::yield();
    prepare (rate, std::max (block, 256));
    ready.store (true, std::memory_order_seq_cst);
}

void ConsoleEngine::setPluginsProtected (bool wanted)
{
    protectPlugins.store (wanted, std::memory_order_relaxed);
    guardDelay.store (wanted && preparedRate > 0.0 ? dsp::PeakGuard::lookahead (preparedRate) : 0, std::memory_order_relaxed);
    if (! wanted)
        learned = 0.0; // éteindre puis rallumer la protection repart de l'avance la plus courte
    forEachRack (*this, [wanted] (Rack& r) { r.setProtected (wanted); });
}

std::uint32_t ConsoleEngine::lateCount() const noexcept
{
    std::uint32_t total = 0;
    forEachRack (*this, [&total] (const Rack& r) { total += r.lateCount(); });
    return total;
}

float ConsoleEngine::cpuLoad() const noexcept
{
    float worst = load.load (std::memory_order_relaxed);
    forEachRack (*this, [&worst] (const Rack& r) { worst = std::max (worst, r.cpuLoad()); });
    return worst;
}

ConsoleEngine::Latency ConsoleEngine::latency() const noexcept
{
    Latency l;
    int pre = usbRack.latencySamples(), post = 0;
    for (size_t c = 0; c < preRacks.size(); ++c)
    {
        pre  = std::max (pre, preRacks[c].latencySamples());
        post = std::max (post, postRacks[c].latencySamples());
    }
    for (auto& r : fxRacks)
        l.fx = std::max (l.fx, r.latencySamples());
    l.strips       = pre + post;
    l.preFader     = pre;
    l.masterInsert = master.latencySamples();
    l.guard        = guardDelay.load (std::memory_order_relaxed);
    return l;
}

void ConsoleEngine::prepare (double rate, int maxBlock)
{
    preparedRate  = rate;
    preparedBlock = maxBlock;
    active        = params.read();
    stripsDone    = false;

    // Avance donnée aux plugins : 21 ms au moins, et toujours 10 ms de plus que le bloc. Avec un seul bloc d'avance, un calcul
    // un peu long ou un réveil tardif de Windows suffisait à les mettre en retard.
    const auto samples = [rate] (double seconds) { return (int) std::lround (rate * seconds); };
    const int margin = std::max ({ samples (1024.0 / 48000.0), maxBlock + samples (512.0 / 48000.0), samples (learned) });
    preparedMargin = margin;
    lead.prepare (rate, margin);
    leadNow   = margin;
    audioSeconds.store (0.0);
    callbackPeak.store (0.0f);
    silentFor = 0;
    const auto allocate = [maxBlock] (std::vector<float>& v) { v.assign ((size_t) maxBlock, 0.0f); };
    for (size_t c = 0; c < channels.size(); ++c)
    {
        auto& ch = channels[c];
        for (auto* s : { &ch.fromLeft, &ch.fromRight, &ch.bothSides, &ch.input, &ch.auxPre, &ch.auxPost, &ch.panL, &ch.panR, &ch.fader, &ch.audible, &ch.usbMix, &ch.lowCutMix, &ch.pfl })
            s->prepare (rate);
        for (auto& f : ch.fx)
            f.prepare (rate);
        for (size_t side = 0; side < 2; ++side)
        {
            for (auto* filter : { &ch.lowCut[side], &ch.high[side], &ch.mid[side], &ch.low[side] })
                filter->reset();
            ch.lowCut[side].setHighPass (rate, spec::kLowCutHz);
            ch.alignPre[side].prepare (kMaxCompensatedLatency);
            ch.alignPost[side].prepare (kMaxCompensatedLatency);
        }
        ch.alignFader.prepare (kMaxCompensatedLatency);
        updateEq (ch, active.channels[c], maxBlock, true);
        preRacks[c].prepare (rate, maxBlock, margin);
        postRacks[c].prepare (rate, maxBlock, margin);
    }

    for (auto& strip : stripAlign)
        for (auto& d : strip)
            d.prepare (2 * kMaxCompensatedLatency);
    for (auto& bus : busAlign)
        for (auto& d : bus)
            d.prepare (kMaxCompensatedLatency);
    for (size_t f = 0; f < fxRacks.size(); ++f)
    {
        fxRacks[f].prepare (rate, maxBlock, margin);
        for (auto* s : { &fxSendGain[f], &fxMixGain[f], &fxAuxGain[f] })
            s->prepare (rate);
        for (auto& route : fxRouteGain[f])
            route.prepare (rate);
        for (size_t side = 0; side < 2; ++side)
        {
            fxAlign[f][side].prepare (kMaxCompensatedLatency);
            allocate (fxMix[f][side]);
        }
    }
    usbRack.prepare (rate, maxBlock, margin);
    master.prepare (rate, maxBlock, margin);
    for (auto& eq : correction)
        eq.prepare (rate);
    for (auto& guard : guards)
        guard.prepare (rate);
    guardMix.prepare (rate);
    guardMix.snap (pluginsProtected() ? 1.0f : 0.0f);
    guardDelay.store (pluginsProtected() ? dsp::PeakGuard::lookahead (rate) : 0, std::memory_order_relaxed);
    auxGain.prepare (rate);
    pflFade.prepare (rate);
    usbReturnGain.prepare (rate);
    usbReturnGain.snap (1.0f);
    for (size_t side = 0; side < 2; ++side)
    {
        allocate (pflMix[side]);
        allocate (usbRaw[side]);
    }
    allocate (auxPreMix);
    allocate (auxPostMix);
    allocate (faderRamp);
    allocate (faderBehind);
    allocate (guestScratch);
    auxPreAlign.prepare (kMaxCompensatedLatency);
    for (auto* guest : guests)
        guest->prepare (rate, maxBlock);
}

// --- Thread audio ---------------------------------------------------------------------------
bool ConsoleEngine::enter (double rate, int numSamples) noexcept
{
    insideAudio.store (true, std::memory_order_seq_cst);
    // Tant que ready est faux, prepare() est peut-être en cours : tout ce qui n'est pas atomique lui
    // appartient, y compris stripsDone, qu'il remet lui-même à false.
    if (ready.load (std::memory_order_seq_cst))
    {
        if (rate == preparedRate && numSamples <= preparedBlock)
            return true;
        stripsDone = false;
    }

    wantedBlock.store (numSamples);
    wantedRate.store (rate);
    leave();
    return false;
}

void ConsoleEngine::updateEq (Channel& ch, const ChannelParams& p, int numSamples, bool force) noexcept
{
    // Les gains glissent vers leur cible bloc par bloc (~15 ms) : pas de saut de coefficients.
    const float k = force ? 1.0f : 1.0f - std::exp (-(float) numSamples / (0.015f * (float) preparedRate));
    const std::array<float, 3> target { p.high, p.mid, p.low };
    for (size_t band = 0; band < 3; ++band)
    {
        float& current = ch.appliedEq[band];
        if (current == target[band] && ! force)
            continue;
        current += (target[band] - current) * k;
        if (std::abs (current - target[band]) < 0.02f)
            current = target[band];
        for (size_t side = 0; side < 2; ++side)
        {
            if (band == 0)      ch.high[side].setHighShelf (preparedRate, spec::kEqHighHz, current);
            else if (band == 1) ch.mid[side].setPeak (preparedRate, spec::kEqMidHz, current, spec::kEqMidQ);
            else                ch.low[side].setLowShelf (preparedRate, spec::kEqLowHz, current);
        }
    }
}

void ConsoleEngine::processStrips (const StripBlock& block) noexcept
{
    if (! enter (block.sampleRate, block.numSamples))
        return;

    const ScopedNoDenormals noDenormals;
    const auto start = Clock::now();
    const int n = block.numSamples;
    const auto patience = patienceFrom (start, n);
    lastBlock.store (n, std::memory_order_relaxed);
    active = params.read();
    if (pluginsProtected())
        priority::claimAudioThread();
    else
        active.compensate = false; // comme REKA : la latence d'un VST ne retarde que sa voie

    for (auto& strip : block.channels)
        for (auto* side : strip)
            removeInvalid (side, n);
    clear (auxPreMix, n);
    clear (auxPostMix, n);
    for (size_t side = 0; side < 2; ++side)
    {
        clear (pflMix[side], n);
        for (auto& mix : fxMix)
            clear (mix[side], n);
    }

    cueWanted = active.anyPfl;
    if (! guests.empty())
        welcomeGuests (block);

    leadNow = lead.update (n, block.period, isCalm (block));

    // Latence la plus longue à chaque étage : toutes les voies s'alignent dessus.
    for (auto* racks : { &preRacks, &postRacks })
        for (auto& rack : *racks)
            rack.beginBlock (n, leadNow, patience);
    usbRack.beginBlock (n, leadNow, patience);
    int maxPre = 0, maxPost = 0;
    if (active.compensate)
    {
        for (size_t c = 0; c < channels.size(); ++c)
            if (active.channels[c].strip != kUnassigned)
            {
                maxPre  = std::max (maxPre, preRacks[c].liveLatency());
                maxPost = std::max (maxPost, postRacks[c].liveLatency());
            }
        if (active.usbStrip != kUnassigned)
            maxPre = std::max (maxPre, usbRack.liveLatency());
    }

    // Signal du retour USB, capté avant tout traitement pour les sélecteurs LINE | USB.
    const bool usbAvailable = active.usbStrip != kUnassigned;
    bool usbTaken = false;
    if (usbAvailable)
        for (size_t side = 0; side < 2; ++side)
            std::copy_n (block.channels[(size_t) active.usbStrip][side], n, usbRaw[side].data());

    std::array<bool, kNumStrips> handled {};
    for (size_t c = 0; c < channels.size(); ++c)
    {
        const auto& p = active.channels[c];
        if (p.strip == kUnassigned)
            continue;
        handled[(size_t) p.strip] = true;
        usbTaken = usbTaken || (p.usb && usbAvailable);
        processChannel (c, p, block, usbAvailable, maxPre, maxPost);
    }

    int usbLatency = 0;
    if (usbAvailable)
    {
        usbReturnGain.setTarget (usbTaken ? 0.0f : 1.0f);
        const auto& io = block.channels[(size_t) active.usbStrip];
        for (int i = 0; i < n; ++i)
        {
            const float g = usbReturnGain.next();
            io[0][i] *= g;
            io[1][i] *= g;
        }
        float* stereo[2] { io[0], io[1] };
        if (usbRack.process (stereo, n))
            usbLatency = usbRack.liveLatency();
    }

    // Le retour USB et les strips hors console restent alignés avec les voies.
    for (size_t s = 0; s < handled.size(); ++s)
        if (! handled[s])
            for (size_t side = 0; side < 2; ++side)
                stripAlign[s][side].process (block.channels[s][side], n, maxPre + maxPost - ((int) s == active.usbStrip ? usbLatency : 0));

    // Les départs pré-fader rejoignent les départs post-fader, prélevés maxPost plus tard.
    auxPreAlign.process (auxPreMix.data(), n, maxPost);

    stripsDone   = true;
    blockSeconds = secondsSince (start);
    leave();
}

// Rien n'entre depuis une seconde, invités compris : ce que gardent les retards est sorti aussi.
bool ConsoleEngine::isCalm (const StripBlock& block) noexcept
{
    constexpr float kInaudible = 3.0e-4f; // -70 dB
    float peak = 0.0f;
    for (const auto& strip : block.channels)
        for (const float* side : strip)
            for (int i = 0; i < block.numSamples; ++i)
                peak = std::max (peak, std::abs (side[i]));
    silentFor = peak > kInaudible ? 0 : std::min (silentFor + block.numSamples, 1 << 28);
    return silentFor > preparedRate;
}

// Au plus le quart du bloc dans chaque moitié du tour, calcul compris : le reste est à Voicemeeter.
std::chrono::steady_clock::time_point ConsoleEngine::patienceFrom (std::chrono::steady_clock::time_point start, int numSamples) const noexcept
{
    return start + std::chrono::duration_cast<Clock::duration> (std::chrono::duration<double> (0.25 * numSamples / preparedRate));
}

void ConsoleEngine::welcomeGuests (const StripBlock& block) noexcept
{
    const int n = block.numSamples;
    for (auto* guest : guests)
        guest->beginBlock (n);
    // Chacun écoute d'abord les entrées réelles : un enregistrement ne contient jamais l'autre invité.
    for (size_t c = 0; c < channels.size(); ++c)
    {
        const auto& p = active.channels[c];
        if (p.strip == kUnassigned)
            continue;
        const float* left  = block.channels[(size_t) p.strip][0];
        const float* right = block.channels[(size_t) p.strip][1];
        if (! p.stereo && p.source == MonoSource::sum)
        {
            for (int i = 0; i < n; ++i)
                guestScratch[(size_t) i] = 0.5f * (left[i] + right[i]);
            left = right = guestScratch.data();
        }
        else if (! p.stereo && p.source != MonoSource::stereo)
            left = right = p.source == MonoSource::right ? right : left;
        for (auto* guest : guests)
            guest->captureInput ((int) c, left, right, n);
    }

    GuestMix mix;
    mix.numSamples = n;
    mix.sampleRate = block.sampleRate;
    mix.cue        = { pflMix[0].data(), pflMix[1].data() };
    for (size_t d = 0; d < mix.targets.size(); ++d)
    {
        const bool usb  = (int) d == kUsbDestination;
        const int strip = usb ? active.usbStrip : active.channels[d].strip;
        if (strip != kUnassigned)
            mix.targets[d] = { block.channels[(size_t) strip], ! usb && ! active.channels[d].stereo && active.channels[d].source != MonoSource::stereo };
    }
    for (auto* guest : guests)
        cueWanted = guest->render (mix) || cueWanted;
}

void ConsoleEngine::processChannel (size_t index, const ChannelParams& p, const StripBlock& block, bool usbAvailable,
                                    int maxPre, int maxPost) noexcept
{
    auto& ch = channels[index];
    const auto strip = (size_t) p.strip;
    const auto& io = block.channels[strip];
    float* const left = io[0];
    float* const right = io[1];
    const int n = block.numSamples;

    // --- Étage d'entrée ---
    updateEq (ch, p, n, false);
    ch.fromLeft.setTarget (p.source == MonoSource::left || p.source == MonoSource::stereo ? 1.0f : p.source == MonoSource::sum ? 0.5f : 0.0f);
    ch.fromRight.setTarget (p.source == MonoSource::right ? 1.0f : p.source == MonoSource::sum ? 0.5f : 0.0f);
    ch.bothSides.setTarget (p.source == MonoSource::stereo ? 1.0f : 0.0f);
    ch.input.setTarget (p.inputGain);
    ch.lowCutMix.setTarget (p.lowCut ? 1.0f : 0.0f);
    ch.usbMix.setTarget (p.usb && usbAvailable ? 1.0f : 0.0f);

    for (int i = 0; i < n; ++i)
    {
        float l = left[i], r = right[i];
        if (p.stereo)
        {
            const float u = ch.usbMix.next();
            if (u > 0.0f)
            {
                l += (usbRaw[0][(size_t) i] - l) * u;
                r += (usbRaw[1][(size_t) i] - r) * u;
            }
        }
        else
        {
            const float mono = l * ch.fromLeft.next() + r * ch.fromRight.next(), both = ch.bothSides.next();
            r = both == 1.0f ? r : mono + (r - mono) * both;
            l = mono;
        }

        const float gain = ch.input.next(), cut = ch.lowCutMix.next();
        const auto stage = [&] (size_t side, float x)
        {
            x *= gain;
            const float filtered = ch.lowCut[side].process (x);
            x += (filtered - x) * cut;
            x = ch.high[side].process (x);
            if (! p.stereo)
                x = ch.mid[side].process (x);
            return ch.low[side].process (x);
        };
        left[i]  = stage (0, l);
        right[i] = stage (1, r);
    }
    channelMeters[index].push (left, n);
    channelMeters[index].push (right, n);

    float* stereo[2] { left, right };

    // --- Insert pré-fader, puis alignement ---
    const int preLatency = preRacks[index].process (stereo, n) ? preRacks[index].liveLatency() : 0;
    for (size_t side = 0; side < 2; ++side)
        ch.alignPre[side].process (stereo[side], n, maxPre - preLatency);
    for (auto* guest : guests)
        guest->captureChannel ((int) index, left, right, n);

    ch.pfl.setTarget (p.pfl ? 1.0f : 0.0f);
    ch.auxPre.setTarget (p.auxPre ? p.aux : 0.0f);
    for (int i = 0; i < n; ++i)
    {
        const auto k = (size_t) i;
        const float pfl = ch.pfl.next(), aux = ch.auxPre.next();
        pflMix[0][k] += left[i] * pfl;
        pflMix[1][k] += right[i] * pfl;
        auxPreMix[k] += 0.5f * (left[i] + right[i]) * aux;
    }

    // --- Insert post-fader ---
    // Le fader est appliqué par le moteur, après nous. On présente au plugin le niveau qu'il verrait
    // derrière le fader, puis on retire ce gain, que le moteur réappliquera.
    ch.fader.setTarget (block.faderGain[strip]);
    for (int i = 0; i < n; ++i)
        faderRamp[(size_t) i] = ch.fader.next();
    // Le son ressort plus tard qu'il n'est entré : on retire le gain qu'il avait reçu, pas celui de maintenant. Sinon,
    // baisser le fader d'un coup diviserait par presque rien un son encore fort.
    std::copy_n (faderRamp.data(), n, faderBehind.data());
    ch.alignFader.process (faderBehind.data(), n, postRacks[index].liveLatency());

    int postLatency = 0;
    if (! postRacks[index].isIdle())
    {
        for (int i = 0; i < n; ++i)
        {
            const float g = std::max (kMinCompensatedGain, faderRamp[(size_t) i]);
            left[i] *= g;
            right[i] *= g;
        }
        if (postRacks[index].process (stereo, n))
            postLatency = postRacks[index].liveLatency();
        for (int i = 0; i < n; ++i)
        {
            const float g = 1.0f / std::max (kMinCompensatedGain, faderBehind[(size_t) i]);
            left[i] *= g;
            right[i] *= g;
        }
    }
    for (size_t side = 0; side < 2; ++side)
        ch.alignPost[side].process (stereo[side], n, maxPost - postLatency);

    // --- Départs post-fader et panoramique ---
    ch.audible.setTarget (block.audible[strip] ? 1.0f : 0.0f);
    ch.auxPost.setTarget (p.auxPre ? 0.0f : p.aux);
    ch.panL.setTarget (p.panLeft);
    ch.panR.setTarget (p.panRight);
    for (size_t f = 0; f < ch.fx.size(); ++f)
        ch.fx[f].setTarget (p.fx[f]);

    for (int i = 0; i < n; ++i)
    {
        const auto k = (size_t) i;
        const float post = faderRamp[k] * ch.audible.next();
        const float l = left[i] * post, r = right[i] * post;
        auxPostMix[k] += 0.5f * (l + r) * ch.auxPost.next();
        for (size_t f = 0; f < ch.fx.size(); ++f)
        {
            const float send = ch.fx[f].next();
            fxMix[f][0][k] += l * send;
            fxMix[f][1][k] += r * send;
        }
        left[i] *= ch.panL.next();
        right[i] *= ch.panR.next();
    }
}

void ConsoleEngine::processBuses (const BusBlock& block) noexcept
{
    if (! enter (block.sampleRate, block.numSamples))
        return;
    if (! stripsDone) // préparation intervenue entre les deux appels
    {
        leave();
        return;
    }
    stripsDone = false;

    const ScopedNoDenormals noDenormals;
    const auto start = Clock::now();
    const int n = block.numSamples;
    const auto patience = patienceFrom (start, n);

    for (auto& bus : block.channels)
        for (auto* side : bus)
            removeInvalid (side, n);

    int maxFx = 0;
    for (auto& rack : fxRacks)
    {
        rack.beginBlock (n, leadNow, patience);
        if (active.compensate)
            maxFx = std::max (maxFx, rack.liveLatency());
    }

    // --- AUX SEND (mono, comme sur la console), puis alignement de tous les bus sur les effets ---
    auxGain.setTarget (active.auxMaster);
    for (int i = 0; i < n; ++i)
    {
        const float aux = (auxPreMix[(size_t) i] + auxPostMix[(size_t) i]) * auxGain.next();
        if (active.auxBus != kUnassigned)
        {
            block.channels[(size_t) active.auxBus][0][i] += aux;
            block.channels[(size_t) active.auxBus][1][i] += aux;
        }
    }
    for (size_t b = 0; b < busAlign.size(); ++b)
        for (size_t side = 0; side < 2; ++side)
            busAlign[b][side].process (block.channels[b][side], n, maxFx);

    // --- Bus d'effets ---
    for (size_t f = 0; f < fxRacks.size(); ++f)
    {
        float* stereo[2] { fxMix[f][0].data(), fxMix[f][1].data() };
        fxSendGain[f].setTarget (active.fxSend[f]);
        for (int i = 0; i < n; ++i)
        {
            const float g = fxSendGain[f].next();
            stereo[0][i] *= g;
            stereo[1][i] *= g;
        }
        fxMeters[f].push (stereo[0], n);
        fxMeters[f].push (stereo[1], n);

        fxMixGain[f].setTarget (active.fxToMix[f]);
        fxAuxGain[f].setTarget (active.fxToAux[f]);
        if (! fxRacks[f].process (stereo, n))
            continue; // rack vide : pas de retour, sinon le signal direct doublerait

        for (size_t side = 0; side < 2; ++side)
            fxAlign[f][side].process (stereo[side], n, maxFx - fxRacks[f].liveLatency());

        for (int i = 0; i < n; ++i)
        {
            const float toMix = fxMixGain[f].next(), toAux = fxAuxGain[f].next();
            if (active.auxBus != kUnassigned)
            {
                const float mono = 0.5f * (stereo[0][i] + stereo[1][i]) * toAux;
                block.channels[(size_t) active.auxBus][0][i] += mono;
                block.channels[(size_t) active.auxBus][1][i] += mono;
            }
            stereo[0][i] *= toMix;
            stereo[1][i] *= toMix;
        }
        for (size_t b = 0; b < fxRouteGain[f].size(); ++b)
        {
            auto& route = fxRouteGain[f][b];
            route.setTarget (active.fxRoutes[f][b] ? 1.0f : 0.0f);
            if (! route.isSmoothing() && route.value() == 0.0f)
                continue;
            for (int i = 0; i < n; ++i)
            {
                const float g = route.next();
                block.channels[b][0][i] += stereo[0][i] * g;
                block.channels[b][1][i] += stereo[1][i] * g;
            }
        }
    }

    // --- Insert master et écoute PFL ---
    master.beginBlock (n, leadNow, patience);
    master.process (block.channels[(size_t) active.mainBus].data(), n);

    int missed = 0; // plusieurs racks en retard au même moment : un seul accident
    forEachRack (*this, [&missed] (Rack& r) { missed = std::max (missed, r.takeMissed()); });
    if (missed > 0)
        lead.missed (missed);

    pflFade.setTarget (cueWanted ? 1.0f : 0.0f);
    if (active.monitorBus != kUnassigned && (cueWanted || pflFade.isSmoothing() || pflFade.value() > 0.0f))
    {
        const auto& monitor = block.channels[(size_t) active.monitorBus];
        for (int i = 0; i < n; ++i)
        {
            const float f = pflFade.next();
            for (size_t side = 0; side < 2; ++side)
                monitor[side][i] += (pflMix[side][(size_t) i] - monitor[side][i]) * f;
        }
    }

    for (auto* guest : guests)
        guest->captureBuses (block, active.mainBus);

    const auto& eqs = outputEqs.read();
    for (size_t b = 0; b < correction.size(); ++b)
        correction[b].process (eqs[b], block.channels[b][0], block.channels[b][1], n);

    watchOverload (block);
    guardBuses (block);
    measureBuses (block);

    const auto used = (float) ((blockSeconds + secondsSince (start)) * block.sampleRate / n);
    const double played = audioSeconds.load (std::memory_order_relaxed) + n / block.sampleRate;
    audioSeconds.store (played, std::memory_order_relaxed);
    if (played > 1.0 && used > callbackPeak.load (std::memory_order_relaxed)) // le démarrage est toujours lent
        callbackPeak.store (used, std::memory_order_relaxed);
    const float previous = load.load (std::memory_order_relaxed);
    const float k = std::min (1.0f, (float) n / (0.2f * (float) block.sampleRate));
    load.store (previous + (used - previous) * k, std::memory_order_relaxed);
    leave();
}

// Plus rien ne dépasse le maximum, compte tenu du fader que le moteur appliquera au bus.
void ConsoleEngine::guardBuses (const BusBlock& block) noexcept
{
    const auto n = (size_t) block.numSamples;
    const bool wanted = pluginsProtected(), idle = guardMix.value() == 0.0f && ! guardMix.isSmoothing();
    if (! wanted && idle)
    {
        guardHeard = 0;
        return;
    }
    if (wanted && idle && guardHeard == 0)
        for (auto& guard : guards)
            guard.reset();
    // Avant de l'entendre, il faut que le son qu'il retient soit déjà là.
    guardMix.setTarget (wanted && (! idle || guardHeard >= dsp::PeakGuard::lookahead (preparedRate)) ? 1.0f : 0.0f);
    guardHeard = std::min (guardHeard + block.numSamples, 1 << 28);
    const bool passing = guardMix.isSmoothing() || guardMix.value() != 1.0f;
    for (size_t i = 0; passing && i < n; ++i)
        faderRamp[i] = guardMix.next();

    float lowest = guardGain.load (std::memory_order_relaxed);
    for (size_t b = 0; b < guards.size(); ++b)
    {
        const auto& io = block.channels[b];
        if (passing)
        {
            std::copy_n (io[0], n, faderBehind.data());
            std::copy_n (io[1], n, guestScratch.data());
        }
        guards[b].process (io[0], io[1], block.numSamples, 1.0f / std::clamp (block.gain[b], 0.25f, 100.0f));
        for (size_t i = 0; passing && i < n; ++i)
        {
            io[0][i] = faderBehind[i] + (io[0][i] - faderBehind[i]) * faderRamp[i];
            io[1][i] = guestScratch[i] + (io[1][i] - guestScratch[i]) * faderRamp[i];
        }
        lowest = std::min (lowest, guards[b].currentGain());
    }
    guardGain.store (lowest, std::memory_order_relaxed);
}

void ConsoleEngine::watchOverload (const BusBlock& block) noexcept
{
    for (size_t b = 0; b < rawPeaks.size(); ++b)
    {
        const float top = peakOf (block, b);
        if (top > rawPeaks[b].load (std::memory_order_relaxed))
            rawPeaks[b].store (top, std::memory_order_relaxed);
        if (top * block.gain[b] > 1.001f)
            overloads[b].fetch_add (1, std::memory_order_relaxed);
    }
}

void ConsoleEngine::measureBuses (const BusBlock& block) noexcept
{
    for (size_t b = 0; b < outPeaks.size(); ++b)
    {
        const float top = peakOf (block, b) * block.gain[b];
        if (top > outPeaks[b].load (std::memory_order_relaxed))
            outPeaks[b].store (top, std::memory_order_relaxed);
        if (top > 1.001f)
            outClipped[b].fetch_add (1, std::memory_order_relaxed);
    }
}
} // namespace c1202
