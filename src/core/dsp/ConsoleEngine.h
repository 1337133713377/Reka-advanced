// Traitement audio de la console, réparti sur les deux points d'insertion du moteur de routage.
//
//  processStrips : entrée, PAD, gain, coupe-bas, EQ, inserts, pan, prélèvement des départs et du PFL
//  processBuses  : bus FX, retours, AUX SEND, insert master, écoute PFL, correction des sorties
//
// Le fader, le mute, le solo et les routes sont appliqués par le moteur ENTRE les deux appels.
#pragma once

#include "ConsoleGuest.h"
#include "DspPrimitives.h"
#include "ParametricEq.h"
#include "core/rack/Rack.h"
#include "core/util/RealtimeSwap.h"
#include "routing/IRouterAudioProcessor.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <vector>

namespace c1202
{
class ConsoleEngine final : public IRouterAudioProcessor
{
public:
    enum class InsertPoint { preFader, postFader };

    ConsoleEngine();

    // Avant le démarrage du moteur de routage. L'invité doit survivre à l'audio.
    void addGuest (IConsoleGuest& guest) { guests.push_back (&guest); }

    // --- Thread de messages ------------------------------------------------------------------
    void setState (const ConsoleState&);          // copie les réglages vers le thread audio
    // Correction du casque ou des enceintes branchés sur A1..A5. Dernier maillon : un enregistrement n'en garde rien.
    using OutputEqs = std::array<EqSettings, kNumHardwareBuses>;
    void setOutputEqs (const OutputEqs& eqs) { outputEqs.write (eqs); }
    // Vrai au départ : les plugins calculent à part, avec une marge (voir Rack), et PeakGuard retient les pointes.
    // Faux, le cœur audio de REKA : chaque plugin est calculé dans le bloc reçu, sans marge, sans rien sur les bus, sans
    // retarder les autres voies et sans toucher à la priorité du thread de Voicemeeter.
    void setPluginsProtected (bool);
    bool pluginsProtected() const noexcept { return protectPlugins.load (std::memory_order_relaxed); }
    std::uint32_t lateCount() const noexcept; // retards de plugins rattrapés
    // Avance dont les plugins de cette machine ont eu besoin, en secondes. La rendre au démarrage suivant évite de la
    // réapprendre à coups de retards.
    double learnedMargin() const noexcept { return learned; }
    // Avance demandée en ce moment, en échantillons. Nulle si la protection est éteinte.
    int effectLead() const noexcept { return pluginsProtected() ? lead.wanted() : 0; }
    void setLearnedMargin (double seconds) noexcept { learned = std::clamp (seconds, 0.0, kMostLearned); } // avant le démarrage
    Rack& channelRack (int channel, InsertPoint); // propriété du moteur, valable à vie
    Rack& fxRack (int bus) { return fxRacks[(size_t) bus]; }
    Rack& usbReturnRack() { return usbRack; }
    Rack& masterRack() { return master; }

    // À appeler périodiquement. (Re)prépare la chaîne si le moteur a changé de fréquence ou de taille
    // de bloc. Tant que ce n'est pas fait l'audio traverse la console sans traitement.
    void service();

    double sampleRate() const noexcept { return preparedRate; }
    int blockSize() const noexcept { return lastBlock.load (std::memory_order_relaxed); }

    // preFader : part de `strips` due aux inserts placés avant le fader.
    struct Latency
    {
        int strips = 0, fx = 0, masterInsert = 0, preFader = 0, guard = 0; // guard : anticipation du garde-fou
        int total() const { return strips + fx + masterInsert + guard; }
    };
    Latency latency() const noexcept;

    float readChannelPeak (int channel) noexcept { return channelMeters[(size_t) channel].read(); }
    float readFxPeak (int bus) noexcept { return fxMeters[(size_t) bus].read(); }
    // Part de la durée d'un bloc consommée par la console, ou par son rack le plus chargé (moyenne glissante).
    float cpuLoad() const noexcept;
    // Pour le journal du son : plus long tour de la console, en part du bloc ; plus forte baisse du garde-fou depuis l'appel précédent.
    float worstLoad() const noexcept { return callbackPeak.load (std::memory_order_relaxed); }
    // Ce qui part vers une sortie, fader compris, depuis l'appel précédent. Au-dessus de 1, le haut de l'onde est coupé.
    struct Output { float peak = 0.0f; std::uint32_t clipped = 0; }; // clipped : blocs où cela arrive
    Output takeOutput (int bus) noexcept { return { outPeaks[(size_t) bus].exchange (0.0f), outClipped[(size_t) bus].exchange (0) }; }
    float takeGuardGain() noexcept { return guardGain.exchange (1.0f); }
    // Le même bus avant son fader et avant le garde-fou, et les blocs où le fader ne suffisait pas à le tenir sous le maximum.
    Output takeOverload (int bus) noexcept { return { rawPeaks[(size_t) bus].exchange (0.0f), overloads[(size_t) bus].exchange (0) }; }

    // --- Thread audio ------------------------------------------------------------------------
    void processStrips (const StripBlock&) noexcept override;
    void processBuses (const BusBlock&) noexcept override;

private:
    struct ChannelParams
    {
        int strip;
        MonoSource source;
        bool stereo, usb, lowCut, auxPre, pfl;
        float inputGain, high, mid, low, aux, panLeft, panRight;
        std::array<float, kNumFxBuses> fx;
    };
    struct Params // copiable octet par octet : passe par le TripleBuffer
    {
        std::array<ChannelParams, spec::kNumChannels> channels;
        std::array<float, kNumFxBuses> fxSend, fxToMix, fxToAux;
        float auxMaster;
        int usbStrip, mainBus, monitorBus, auxBus;
        std::array<RouteMask, kNumFxBuses> fxRoutes;
        bool anyPfl, compensate;
    };
    struct Channel // état audio d'une voie
    {
        std::array<dsp::Biquad, 2> lowCut, high, mid, low;
        std::array<float, 3> appliedEq {}; // gains (dB) actuellement chargés dans les filtres
        dsp::Smoothed fromLeft, fromRight, bothSides; // source d'une voie mono ; bothSides : à 1, elle garde sa stéréo
        dsp::Smoothed input, auxPre, auxPost, panL, panR, fader, audible, usbMix, lowCutMix, pfl;
        std::array<dsp::Smoothed, kNumFxBuses> fx;
        std::array<dsp::DelayLine, 2> alignPre, alignPost;
        dsp::DelayLine alignFader; // gain donné à l'entrée du rack post-fader, à retirer à sa sortie
    };
    using StereoBuffer = std::array<std::vector<float>, 2>;

    // Porte séparant traitement et préparation, sans verrou côté audio.
    bool enter (double rate, int numSamples) noexcept;
    void leave() noexcept { insideAudio.store (false, std::memory_order_seq_cst); }
    void prepare (double rate, int maxBlock);
    void processChannel (size_t index, const ChannelParams&, const StripBlock&, bool usbAvailable, int maxPre, int maxPost) noexcept;
    void updateEq (Channel&, const ChannelParams&, int numSamples, bool force) noexcept;
    void welcomeGuests (const StripBlock&) noexcept;
    bool isCalm (const StripBlock&) noexcept;
    void guardBuses (const BusBlock&) noexcept;
    void watchOverload (const BusBlock&) noexcept;
    void measureBuses (const BusBlock&) noexcept;
    std::chrono::steady_clock::time_point patienceFrom (std::chrono::steady_clock::time_point start, int numSamples) const noexcept;
    template <typename Self, typename Visitor> static void forEachRack (Self& self, Visitor&& visit)
    {
        for (auto& r : self.preRacks) visit (r);
        for (auto& r : self.postRacks) visit (r);
        for (auto& r : self.fxRacks) visit (r);
        visit (self.usbRack);
        visit (self.master);
    }

    TripleBuffer<Params> params;
    TripleBuffer<OutputEqs> outputEqs;
    std::array<ParametricEq, kNumHardwareBuses> correction;
    std::array<dsp::PeakGuard, kNumBuses> guards;
    Params active {}; // thread audio
    static constexpr double kLongEnough  = 600.0;
    std::atomic<double> audioSeconds { 0.0 }; // depuis la préparation
    std::atomic<float> callbackPeak { 0.0f }, guardGain { 1.0f };
    static constexpr double kMostLearned = 2048.0 / 48000.0; // un gros accident ne doit pas alourdir toutes les sessions à venir
    std::atomic<bool> protectPlugins { true };
    std::array<std::atomic<float>, kNumBuses> outPeaks {}, rawPeaks {};
    std::array<std::atomic<std::uint32_t>, kNumBuses> outClipped {}, overloads {};
    dsp::Smoothed guardMix; // thread audio : 1, le garde-fou agit ; 0, les bus sortent tels quels
    int guardHeard = 0;     // échantillons qu'il a reçus depuis qu'il est rallumé
    double learned = 0.0;

    std::array<Rack, spec::kNumChannels> preRacks, postRacks;
    std::array<Rack, kNumFxBuses> fxRacks;
    Rack usbRack, master;

    std::array<Channel, spec::kNumChannels> channels;
    std::array<std::array<dsp::DelayLine, 2>, kNumStrips> stripAlign; // strips hors console et retour USB
    dsp::Smoothed usbReturnGain; // retour USB coupé quand une voie stéréo le prend en entrée
    std::array<StereoBuffer, kNumFxBuses> fxMix;
    std::array<std::array<dsp::DelayLine, 2>, kNumFxBuses> fxAlign;
    std::array<std::array<dsp::DelayLine, 2>, kNumBuses> busAlign;
    std::array<dsp::Smoothed, kNumFxBuses> fxSendGain, fxMixGain, fxAuxGain;
    std::array<std::array<dsp::Smoothed, kNumBuses>, kNumFxBuses> fxRouteGain;
    dsp::Smoothed auxGain, pflFade;
    StereoBuffer pflMix, usbRaw;
    std::vector<float> auxPreMix, auxPostMix, faderRamp, faderBehind;
    dsp::DelayLine auxPreAlign;

    std::array<dsp::PeakMeter, spec::kNumChannels> channelMeters;
    std::array<dsp::PeakMeter, kNumFxBuses> fxMeters;

    // Demande de (re)préparation émise par le thread audio.
    std::atomic<double> wantedRate { 0.0 };
    std::atomic<int> wantedBlock { 0 };
    std::atomic<bool> ready { false }, insideAudio { false };
    double preparedRate = 0.0;
    int preparedBlock = 0;
    int preparedMargin = 0;
    bool stripsDone = false; // processStrips() a bien précédé processBuses() dans ce bloc
    std::vector<IConsoleGuest*> guests;
    std::vector<float> guestScratch;
    bool cueWanted = false; // PFL d'une voie, ou écoute demandée par un invité
    double blockSeconds = 0.0;
    EffectLead lead;     // thread audio
    int leadNow = 0;     // pour tout le bloc en cours
    int silentFor = 0;   // échantillons depuis la dernière entrée audible
    std::atomic<float> load { 0.0f };
    std::atomic<int> lastBlock { 0 }, guardDelay { 0 };
};
} // namespace c1202
