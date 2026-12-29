#include "SoundLog.h"

#include "ConsoleController.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>
#include <utility>

namespace c1202
{
namespace
{
std::string number (double value, int decimals = 1)
{
    char text[48];
    std::snprintf (text, sizeof (text), "%.*f", decimals, value);
    return text;
}

std::string decibels (float peak) { return peak > 1.0e-4f ? number (20.0 * std::log10 (peak)) + " dB" : std::string ("silence"); }
std::string signedDb (float db) { return db <= kOffDb ? std::string ("coupé") : (db > 0.0f ? "+" : "") + number (db) + " dB"; }

std::string clockText (double seconds)
{
    const int s = (int) seconds;
    char text[48];
    std::snprintf (text, sizeof (text), "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
    return text;
}

std::string placeOf (RackId id)
{
    static constexpr std::array<const char*, spec::kNumChannels> kNames { "1", "2", "3", "4", "5", "6", "7/8", "9/10" };
    switch (id.kind)
    {
        case RackId::Kind::channelPre:  return std::string ("voie ") + kNames[(std::size_t) id.index];
        case RackId::Kind::channelPost: return std::string ("voie ") + kNames[(std::size_t) id.index] + ", après le fader";
        case RackId::Kind::usbReturn:   return "retour USB";
        case RackId::Kind::fx:          return "bus FX " + std::to_string (id.index + 1);
        case RackId::Kind::master:      break;
    }
    return "sortie principale";
}

const char* stateText (RouterState state)
{
    switch (state)
    {
        case RouterState::running:          return "le son passe";
        case RouterState::connectedNoAudio: return "connecté, sans son";
        case RouterState::connecting:       return "connexion";
        case RouterState::engineMissing:    return "moteur introuvable";
        case RouterState::engineNotRunning: return "moteur fermé";
        case RouterState::stopped:          return "arrêté";
        case RouterState::wrongEdition:     return "Voicemeeter Standard, trop petit";
        case RouterState::error:            break;
    }
    return "erreur";
}
} // namespace

void SoundLog::add (std::string what)
{
    events.push_back ({ now(), std::move (what) });
    if (events.size() > kMost)
        events.pop_front();
}

void SoundLog::watch (ConsoleController& c)
{
    const auto& status = c.status();
    auto& engine       = c.engine();
    if (std::exchange (state, (int) status.state) != (int) status.state)
        add (std::string ("Moteur : ") + stateText (status.state) + ".");
    if (status.state == RouterState::running && (status.blockSize != block || status.sampleRate != rate))
    {
        block = status.blockSize;
        rate  = status.sampleRate;
        add ("Blocs de " + std::to_string (block) + " à " + number (rate, 0) + " Hz.");
    }
    if (status.xruns > xruns)
        add ("DÉCROCHAGE de Voicemeeter ou de la carte son (" + std::to_string (status.xruns - xruns) + ").");
    xruns = status.xruns;
    if (const int wanted = engine.effectLead(); wanted != lead && engine.sampleRate() > 0.0)
    {
        add ("Avance demandée pour les VST : " + number (1000.0 * wanted / engine.sampleRate()) + " ms.");
        lead = wanted;
    }

    lowestGuard = std::min (lowestGuard, engine.takeGuardGain());

    const bool look = now() - lastLook >= 1.0;
    if (look)
        lastLook = now();
    if (look)
        watchOutputs (c);
    const auto ids = allRacks();
    for (std::size_t i = 0; i < ids.size(); ++i)
    {
        const auto& rack = c.liveRack (ids[i]);
        if (rack.lateCount() != racks[i].lates || (look && ! rack.isEmpty()))
            watchRack (c, i, look);
    }
}

void SoundLog::watchOutputs (ConsoleController& c)
{
    for (std::size_t b = 0; b < outputs.size(); ++b)
    {
        auto& seen       = outputs[b];
        const auto fresh = c.engine().takeOutput ((int) b);
        const bool heard = ! c.state().buses[b].mute;
        seen.peak.push (heard ? fresh.peak : 0.0f);
        if (! heard)
            continue;
        seen.highest = std::max (seen.highest, fresh.peak);
        seen.clipped += fresh.clipped;
        if (fresh.clipped > 0)
            seen.untold = std::max (seen.untold, fresh.peak);
        if (seen.untold > 0.0f && now() - seen.saidAt >= 10.0)
        {
            add (std::string ("SATURATION sur ") + kBusNames[b] + " : " + decibels (std::exchange (seen.untold, 0.0f)) + ", au-dessus du maximum : ça crépite.");
            seen.saidAt = now();
        }
    }
}

void SoundLog::watchRack (ConsoleController& c, std::size_t index, bool look)
{
    const auto id    = allRacks()[index];
    const auto& rack = c.liveRack (id);
    auto& seen       = racks[index];
    const auto rateNow = std::max (1.0, c.engine().sampleRate());
    const auto views   = c.slots (id);
    if (const auto lates = rack.lateCount(); lates != seen.lates)
    {
        std::string names;
        for (const auto& s : views)
            names += (names.empty() ? "" : ", ") + s.name + " (au pire " + number (s.longestMs, 0) + " ms)";
        add ("RETARD de VST, " + placeOf (id) + " : " + names + "."
             + (rack.lastMissed() > 0 ? " Il a manqué " + number (1000.0 * rack.lastMissed() / rateNow) + " ms." : ""));
        seen.lates = lates;
    }
    if (const int latency = rack.latencySamples() - rack.marginSamples(); std::exchange (seen.latency, latency) != latency)
        add ("Latence des effets, " + placeOf (id) + " : " + std::to_string (latency) + " échantillons.");
    for (const auto& s : views)
    {
        watchClicks (s.name, s.id, placeOf (id), s.heard.born, s.heard.skipped);
        if (s.slot == nullptr || ! look)
            continue;
        const auto [in, out] = s.slot->takePeaks();
        slots[s.id].in.push (in);
        slots[s.id].out.push (out);
    }
    std::string trouble;
    for (const auto& s : views)
        if (s.effect != nullptr && ! s.problem.empty())
            trouble += s.name + " : " + s.problem + " ";
    if (trouble != seen.trouble && ! trouble.empty())
        add ("COUPÉ, " + placeOf (id) + ". " + trouble);
    seen.trouble = std::move (trouble);
}

// Une ligne toutes les dix secondes au plus par effet : un effet qui craque sans arrêt ne doit pas effacer le reste.
void SoundLog::watchClicks (const std::string& name, std::uint64_t slot, const std::string& place, std::uint32_t born, std::uint32_t skipped)
{
    auto& seen = slots[slot];
    if ((born == seen.born && skipped == seen.skipped) || now() - seen.saidAt < 10.0)
        return;
    if (born != seen.born)
        add ("CRAQUEMENT né dans " + name + ", " + place + " (" + std::to_string (born - seen.born) + ").");
    if (skipped != seen.skipped)
        add ("BLOC NON RENDU par " + name + ", " + place + " (" + std::to_string (skipped - seen.skipped) + ").");
    seen.born    = born;
    seen.skipped = skipped;
    seen.saidAt  = now();
}

std::string SoundLog::report (ConsoleController& c) const
{
    const auto& status = c.status();
    auto& engine       = c.engine();
    const double hz    = std::max (1.0, engine.sampleRate());
    std::string text   = "Moteur : " + status.engineName + " " + status.engineVersion + ", " + stateText (status.state) + ", " + std::to_string (status.blockSize) + " à "
                     + number (status.sampleRate, 0) + " Hz\n";
    if (const auto t = c.backend().timing())
    {
        static constexpr std::array<const char*, 4> kDrivers { "MME", "WDM", "KS", "ASIO" };
        text += "Tampons :";
        for (std::size_t d = 0; d < kDrivers.size(); ++d)
            text += std::string (" ") + kDrivers[d] + " " + std::to_string (t->buffers[d]);
        text += std::string (", swift ") + (t->swiftInput ? "oui" : "non") + ", exclusif " + (t->exclusiveInput ? "oui" : "non") + "\n";
    }
    text += c.isSoundProtected() ? "Cœur audio : REKA Advanced, avance " + number (1000.0 * engine.effectLead() / hz) + " ms\n" : std::string ("Cœur audio : REKA, VST en direct\n");
    text += "Charge : " + number (100.0 * engine.cpuLoad(), 0) + " %. Décrochages : " + std::to_string (status.xruns) + ". Retards de VST : " + std::to_string (engine.lateCount()) + "\n";
    text += "Tour le plus long : " + number (100.0 * engine.worstLoad(), 0) + " % du bloc. Garde-fou : " + number (20.0 * std::log10 (std::max (1.0e-4f, lowestGuard))) + " dB au plus bas\n\nSorties, fader compris (0 dB est le maximum)\n";
    for (std::size_t b = 0; b < outputs.size(); ++b)
        if (const auto& o = outputs[b]; o.highest > 1.0e-4f)
            text += std::string ("  ") + kBusNames[b] + " : " + decibels (o.peak.highest()) + " sur la dernière minute, " + decibels (o.highest) + " au plus fort, " + std::to_string (o.clipped)
                  + " blocs saturés, fader " + signedDb (c.state().buses[b].gainDb) + (c.state().buses[b].mute ? ", coupée" : "") + "\n";
    text += "\nVoies\n";
    for (std::size_t i = 0; i < spec::kNumChannels; ++i)
    {
        const auto& v = c.state().channels[i];
        if (v.strip == kUnassigned || v.mute || c.slots ({ RackId::Kind::channelPre, (int) i }).empty())
            continue;
        text += "  " + placeOf ({ RackId::Kind::channelPre, (int) i }) + " : gain " + signedDb (v.gainDb) + ", fader " + signedDb (v.faderDb) + (v.monoSource == MonoSource::stereo || spec::isStereoChannel ((int) i) ? ", stéréo" : v.monoSource == MonoSource::sum ? ", gauche + droite" : v.monoSource == MonoSource::right ? ", côté droit seul" : ", côté gauche seul") + ", vers";
        for (std::size_t b = 0; b < v.routes.size(); ++b)
            text += v.routes[b] ? std::string (" ") + kBusNames[b] : "";
        text += "\n";
    }
    text += "\nEffets\n";
    bool any = false;
    for (const auto id : allRacks())
        for (const auto& s : c.slots (id))
            if (s.effect != nullptr && s.effect->mayStall())
            {
                any = true;
                text += "  " + placeOf (id) + " : " + s.name + ", " + number (100.0 * s.cpuLoad, 0) + " %, au pire " + number (s.longestMs) + " ms, latence " + std::to_string (s.latencySamples);
                if (const std::string_view by = s.effect->host(); ! by.empty())
                    text += ", hôte " + std::string (by);
                text += "\n";
                if (const auto seen = slots.find (s.id); seen != slots.end())
                    text += "      dernière minute : entrée " + decibels (seen->second.in.highest()) + ", sortie " + decibels (seen->second.out.highest()) + "\n";
                text += "      depuis le début : entrée " + decibels (s.heard.peakIn) + ", sortie " + decibels (s.heard.peakOut) + ", craquements : " + std::to_string (s.heard.born) + " nés ici, "
                      + std::to_string (s.heard.arriving) + " déjà à l'entrée\n";
            }
    for (const auto id : allRacks())
        if (const auto& rack = c.liveRack (id); rack.leastSpare() >= 0)
            text += "  " + placeOf (id) + " : il restait au moins " + number (1000.0 * rack.leastSpare() / hz) + " ms d'avance, " + std::to_string (rack.joinCount()) + " raccords\n";
    if (! any)
        text += "  aucun VST\n";
    text += "\nJournal (session ouverte depuis " + clockText (now()) + ")\n";
    for (const auto& e : events)
        text += "  " + clockText (e.at) + "  " + e.what + "\n";
    return text;
}
} // namespace c1202
