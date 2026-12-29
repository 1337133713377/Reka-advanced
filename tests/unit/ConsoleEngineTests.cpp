#include "TestHelpers.h"

#include <doctest/doctest.h>

#include <numbers>
#include <thread>

using namespace c1202;
using test::EngineHarness;
using test::FakeEffect;

TEST_SUITE_BEGIN ("engine");

namespace
{
ConsoleState neutral()
{
    auto s = ConsoleState::makeDefault();
    for (auto& c : s.channels)
        c.auxPreFader = false;
    return s;
}
} // namespace

TEST_CASE ("à zéro, la console est transparente et n'ajoute aucune latence")
{
    EngineHarness h;
    h.engine.setState (neutral());
    h.settle();
    for (const int strip : { 0, 4, 5, 6, 7 })
    {
        CAPTURE (strip);
        const auto out = h.impulse ({ strip }, A1);
        CHECK (test::nonZeroPositions (out) == std::vector<size_t> { 0 });
        CHECK (out[0] == doctest::Approx (1.0f).epsilon (0.001));
    }
    CHECK (h.engine.latency().total() == EngineHarness::kGuard);
}

TEST_CASE ("avant préparation, l'audio passe sans traitement")
{
    ConsoleEngine engine;
    std::vector<float> l (64, 0.5f), r (64, 0.5f);
    StripBlock b;
    b.numSamples = 64;
    b.sampleRate = test::kRate;
    std::vector<std::vector<float>> others (14, std::vector<float> (64));
    b.channels[0] = { l.data(), r.data() };
    for (size_t s = 1; s < 8; ++s)
        b.channels[s] = { others[(s - 1) * 2].data(), others[(s - 1) * 2 + 1].data() };
    engine.processStrips (b);
    CHECK (l[63] == 0.5f);
}

TEST_CASE ("gain, PAD et source mono")
{
    EngineHarness h;
    auto s = neutral();
    s.channels[0].gainDb = 6.0206f;
    s.channels[0].pad = true;
    h.engine.setState (s);
    h.setInput (0, 0.4f, 0.0f);
    h.settle();
    CHECK (h.last (A1, 0) == doctest::Approx (0.08f).epsilon (0.01));
    CHECK (h.last (A1, 1) == doctest::Approx (0.08f).epsilon (0.01)); // voie mono : centrée

    s.channels[0].gainDb = 0.0f;
    s.channels[0].pad = false;
    s.channels[0].monoSource = MonoSource::sum;
    h.engine.setState (s);
    h.settle();
    CHECK (h.last (A1) == doctest::Approx (0.2f).epsilon (0.01));
    CHECK (h.engine.readChannelPeak (0) > 0.19f);
}

TEST_CASE ("panoramique des voies mono et balance des voies stéréo")
{
    EngineHarness h;
    auto s = neutral();
    s.channels[0].pan = -1.0f;
    s.channels[6].pan = 1.0f;
    h.engine.setState (s);
    h.setInput (0, 0.5f, 0.5f);
    h.settle();
    CHECK (h.last (A1, 0) == doctest::Approx (0.5f * std::sqrt (2.0f)).epsilon (0.01));
    CHECK (std::abs (h.last (A1, 1)) < 1e-4f);

    h.setInput (0, 0.0f, 0.0f);
    h.setInput (5, 0.5f, 0.3f);
    h.settle();
    CHECK (std::abs (h.last (A1, 0)) < 1e-3f);
    CHECK (h.last (A1, 1) == doctest::Approx (0.3f).epsilon (0.01));
}

TEST_CASE ("PDC : des inserts de latences différentes restent alignés")
{
    EngineHarness h;
    h.engine.channelRack (0, ConsoleEngine::InsertPoint::preFader).setEntries ({ test::entry (std::make_shared<FakeEffect> (1.0f, 300)) });
    h.engine.channelRack (1, ConsoleEngine::InsertPoint::postFader).setEntries ({ test::entry (std::make_shared<FakeEffect> (1.0f, 45)) });
    auto s = neutral();
    h.engine.setState (s);
    h.settle();

    // Voies 1 et 2, une voie stéréo et le retour USB : tout doit sortir au même échantillon.
    auto out = h.impulse ({ 0, 1, 5, 7 }, A1);
    CHECK (test::nonZeroPositions (out) == std::vector<size_t> { 345 });
    CHECK (out[345] == doctest::Approx (4.0f).epsilon (0.01));
    CHECK (h.engine.latency().strips == 345);

    s.latencyCompensation = false;
    h.engine.setState (s);
    h.settle();
    out = h.impulse ({ 0, 1, 5 }, A1);
    CHECK (test::nonZeroPositions (out) == std::vector<size_t> { 0, 45, 300 });
}

TEST_CASE ("trop fort : la sortie ne sature pas, en tenant compte du fader du bus")
{
    EngineHarness h;
    h.engine.setState (neutral());
    for (const int strip : { 5, 7 })
        h.setInput (strip, 0.9f, 0.9f);
    h.busGain[A1] = 1.0f;
    h.settle();
    CHECK (h.last (A1) == doctest::Approx (1.0f).epsilon (0.001));
    h.busGain[A1] = 0.5f;
    h.settle (400);
    CHECK (h.last (A1) == doctest::Approx (1.8f).epsilon (0.001));
    h.busGain[A1] = 2.0f;
    h.settle (400);
    CHECK (h.last (A1) == doctest::Approx (0.5f).epsilon (0.001));
}

TEST_CASE ("PDC : le retour d'effet est aligné avec le signal direct")
{
    EngineHarness h;
    h.engine.fxRack (0).setEntries ({ test::entry (std::make_shared<FakeEffect> (1.0f, 200)) });
    auto s = neutral();
    s.channels[0].fxDb[0] = 0.0f;
    h.engine.setState (s);
    h.settle();
    const auto out = h.impulse ({ 0 }, A1);
    CHECK (test::nonZeroPositions (out) == std::vector<size_t> { 200 });
    CHECK (out[200] == doctest::Approx (2.0f).epsilon (0.01));
}

TEST_CASE ("retour USB : son insert traite le signal et reste aligné avec les voies")
{
    EngineHarness h;
    h.engine.usbReturnRack().setEntries ({ test::entry (std::make_shared<FakeEffect> (0.5f, 100)) });
    h.engine.setState (neutral());
    h.settle();
    CHECK (h.engine.latency().total() == 100 + EngineHarness::kGuard);
    for (const int strip : { 0, 7 })
    {
        CAPTURE (strip);
        const auto out = h.impulse ({ strip }, A1);
        CHECK (test::nonZeroPositions (out) == std::vector<size_t> { 100 });
        CHECK (out[100] == doctest::Approx (strip == 7 ? 0.5f : 1.0f).epsilon (0.001));
    }
}

TEST_CASE ("chaque bus d'effets a ses propres destinations")
{
    EngineHarness h;
    auto s = neutral();
    s.channels[0].fxDb = { kOffDb, 0.0f, 0.0f, kOffDb };
    h.strips[0].routes = {}; // seuls les retours arrivent aux bus
    for (const size_t f : { size_t { 1 }, size_t { 2 } })
    {
        s.fx[f].rack.slots = { SlotState {} };
        s.fx[f].routes = {};
        s.fx[f].routes[f == 1 ? A2 : B3] = true;
        h.engine.fxRack ((int) f).setEntries ({ test::entry (std::make_shared<FakeEffect> (f == 1 ? 1.0f : 0.5f)) });
    }
    h.engine.setState (s);
    h.setInput (0, 0.4f, 0.4f);
    h.settle();
    CHECK (h.last (A2) == doctest::Approx (0.4f).epsilon (0.01));
    CHECK (h.last (B3) == doctest::Approx (0.2f).epsilon (0.01));
    CHECK (std::abs (h.last (A1)) < 1e-4f);
}

TEST_CASE ("un bus d'effets coupé, vide ou en bypass ne double jamais le signal direct")
{
    EngineHarness h;
    auto e = test::entry (std::make_shared<FakeEffect> (1.0f));
    h.engine.fxRack (0).setEntries ({ e });
    auto s = neutral();
    s.channels[0].fxDb[0] = 0.0f;
    h.setInput (0, 0.25f, 0.25f);

    h.engine.setState (s);
    h.settle();
    CHECK (h.last (A1) == doctest::Approx (0.5f).epsilon (0.01));

    SUBCASE ("bus coupé") { s.fx[0].on = false; }
    SUBCASE ("bypass global") { s.rackBypass = true; }
    SUBCASE ("bypass du rack") { s.fx[0].rack.bypass = true; }
    SUBCASE ("seul slot en bypass") { s.fx[0].rack.slots[0].bypass = true; e.slot->setBypass (true); }
    SUBCASE ("rack vidé") { h.engine.fxRack (0).setEntries ({}); }
    h.engine.setState (s);
    h.settle();
    CHECK (h.last (A1) == doctest::Approx (0.25f).epsilon (0.01));
}

TEST_CASE ("AUX pré-fader indépendant du fader et du mute, post-fader non")
{
    EngineHarness h;
    auto s = neutral();
    s.channels[0].auxDb = 0.0f;
    s.channels[0].auxPreFader = true;
    s.channels[1].auxDb = 0.0f;
    h.engine.setState (s);
    h.strips[0].gainDb = -20.0f;
    h.strips[1].gainDb = -20.0f;

    h.setInput (0, 0.5f, 0.5f);
    h.settle();
    CHECK (h.last (A3) == doctest::Approx (0.5f).epsilon (0.01));
    h.strips[0].mute = true;
    h.settle();
    CHECK (h.last (A3) == doctest::Approx (0.5f).epsilon (0.01));

    h.setInput (0, 0.0f, 0.0f);
    h.setInput (1, 0.5f, 0.5f);
    h.settle();
    CHECK (h.last (A3) == doctest::Approx (0.05f).epsilon (0.02));
    h.strips[1].mute = true;
    h.settle();
    CHECK (std::abs (h.last (A3)) < 1e-4f);
}

TEST_CASE ("insert post-fader : le plugin voit le niveau après fader, la sortie est inchangée")
{
    EngineHarness h;
    auto effect = std::make_shared<FakeEffect> (0.5f);
    h.engine.channelRack (0, ConsoleEngine::InsertPoint::postFader).setEntries ({ test::entry (effect) });
    h.engine.setState (neutral());
    h.strips[0].gainDb = -20.0f;
    h.setInput (0, 0.8f, 0.8f);
    h.settle();
    effect->peakSeen = 0.0f;
    h.settle (4);
    CHECK (effect->peakSeen == doctest::Approx (0.08f).epsilon (0.01));
    CHECK (h.last (A1) == doctest::Approx (0.04f).epsilon (0.01));

    h.strips[0].gainDb = kFaderMinDb; // fader au plancher : silence, sans division par zéro
    h.settle();
    CHECK (h.last (A1) == 0.0f);
}

TEST_CASE ("PFL : remplace l'écoute, sans toucher au mixage principal")
{
    EngineHarness h;
    auto s = neutral();
    s.channels[0].pfl = true;
    h.engine.setState (s);
    h.strips[0].mute = true;
    h.strips[1].routes[A2] = true;
    h.setInput (0, 0.3f, 0.3f);
    h.setInput (1, 0.1f, 0.1f);
    h.settle();
    CHECK (h.last (A2) == doctest::Approx (0.3f).epsilon (0.01));
    CHECK (h.last (A1) == doctest::Approx (0.1f).epsilon (0.01));

    s.channels[0].pfl = false;
    h.engine.setState (s);
    h.settle();
    CHECK (h.last (A2) == doctest::Approx (0.1f).epsilon (0.01));
}

TEST_CASE ("sélecteur LINE | USB : la voie stéréo prend le retour USB, sans doublon")
{
    EngineHarness h;
    auto s = neutral();
    h.setInput (6, 0.5f, 0.5f);  // LINE de la voie 9/10
    h.setInput (7, 0.2f, 0.2f);  // retour USB
    h.engine.setState (s);
    h.settle();
    CHECK (h.last (A1) == doctest::Approx (0.7f).epsilon (0.01));

    s.channels[7].usbInput = true;
    s.channels[7].gainDb = 6.0206f;
    h.engine.setState (s);
    h.settle();
    CHECK (h.last (A1) == doctest::Approx (0.4f).epsilon (0.01));
}

TEST_CASE ("invités : leur son entre dans la voie, avant ses réglages, et rien d'autre ne bouge")
{
    struct Guest final : IConsoleGuest
    {
        void prepare (double, int block) override { left.assign ((size_t) block, 0.4f); right.assign ((size_t) block, 0.2f); }
        void captureInput (int channel, const float* l, const float*, int) noexcept override { seen[(size_t) channel] = l[0]; }
        bool render (const GuestMix& mix) noexcept override
        {
            mix.add (destination, left.data(), right.data());
            for (int i = 0; cue && i < mix.numSamples; ++i)
                mix.cue[0][i] += 0.7f;
            return cue;
        }
        void captureChannel (int channel, const float* l, const float*, int) noexcept override { after[(size_t) channel] = l[0]; }
        void captureBuses (const BusBlock& b, int main) noexcept override { mainLevel = b.channels[(size_t) main][0][0]; }
        std::vector<float> left, right;
        std::array<float, spec::kNumChannels> seen {}, after {};
        float mainLevel = 0.0f;
        int destination = 7;
        bool cue = false;
    } guest;
    EngineHarness h (&guest);
    auto s = neutral();
    s.channels[7].gainDb = 6.0206f;
    h.engine.setState (s);
    h.setInput (6, 0.1f, 0.1f); // l'entrée de la voie 9/10 reste audible
    h.settle();
    CHECK (h.last (A1, 0) == doctest::Approx (1.0f).epsilon (0.01));
    CHECK (h.last (A1, 1) == doctest::Approx (0.6f).epsilon (0.01));
    CHECK (guest.seen[7] == doctest::Approx (0.1f)); // l'entrée captée est celle du monde extérieur
    CHECK (guest.after[7] == doctest::Approx (1.0f).epsilon (0.01));
    CHECK (guest.mainLevel == doctest::Approx (h.last (A1)).epsilon (0.01));

    h.strips[6].mute = true; // le mélangeur garde la main
    h.settle();
    CHECK (h.last (A1) == 0.0f);

    guest.destination = 0; // voie mono : somme des deux côtés
    h.settle();
    CHECK (h.last (A1, 0) == doctest::Approx (0.3f).epsilon (0.01));
    CHECK (h.last (A1, 1) == doctest::Approx (0.3f).epsilon (0.01));

    guest.destination = kUsbDestination;
    h.settle();
    CHECK (h.last (A1, 0) == doctest::Approx (0.4f).epsilon (0.01));

    h.strips[7].routes[A2] = true;
    guest.cue = true; // écoute au casque
    h.settle();
    CHECK (h.last (A2) == doctest::Approx (0.7f).epsilon (0.01));
    guest.cue = false;
    h.settle();
    CHECK (h.last (A2) == doctest::Approx (0.4f).epsilon (0.01));

    guest.destination = 3;
    s.channels[3].strip = kUnassigned; // voie sans entrée : silence, pas de plantage
    h.engine.setState (s);
    h.settle();
    CHECK (h.last (A1) == 0.0f);
}

TEST_CASE ("changement de fréquence ou de taille de bloc : préparation puis reprise")
{
    EngineHarness h;
    auto effect = std::make_shared<FakeEffect> (0.5f);
    h.engine.masterRack().setEntries ({ test::entry (effect) });
    h.engine.setState (neutral());
    const int before = effect->prepared;

    std::array<std::array<std::vector<float>, 2>, 8> data;
    StripBlock sb;
    BusBlock bb;
    sb.numSamples = bb.numSamples = 1024;
    sb.sampleRate = bb.sampleRate = 96000.0;
    for (size_t s = 0; s < 8; ++s)
        for (size_t side = 0; side < 2; ++side)
        {
            data[s][side].assign (1024, 0.0f);
            sb.channels[s][side] = bb.channels[s][side] = data[s][side].data();
        }
    h.engine.processStrips (sb);
    h.engine.processBuses (bb);
    CHECK (effect->prepared == before);
    h.engine.service();
    CHECK (effect->prepared == before + 1);
    CHECK (h.engine.sampleRate() == 96000.0);
}

TEST_CASE ("les bus ne sont traités que si leurs strips l'ont été, sans préparation entre les deux")
{
    EngineHarness h;
    auto effect = std::make_shared<FakeEffect> (0.5f);
    h.engine.masterRack().setEntries ({ test::entry (effect) });
    h.engine.setState (neutral());

    std::array<std::array<std::vector<float>, 2>, 8> data;
    StripBlock sb;
    BusBlock bb;
    sb.numSamples = bb.numSamples = EngineHarness::kBlock;
    for (size_t s = 0; s < 8; ++s)
        for (size_t side = 0; side < 2; ++side)
        {
            data[s][side].assign ((size_t) EngineHarness::kBlock, 0.0f);
            sb.channels[s][side] = bb.channels[s][side] = data[s][side].data();
        }
    const auto strips = [&] (double rate) { sb.sampleRate = rate; h.engine.processStrips (sb); };
    const auto busesProcessed = [&] (double rate)
    {
        const int before = effect->calls;
        bb.sampleRate = rate;
        h.engine.processBuses (bb);
        return effect->calls > before;
    };

    strips (test::kRate);
    CHECK (busesProcessed (test::kRate));
    CHECK_FALSE (busesProcessed (test::kRate)); // strips déjà consommés

    // La fréquence change entre les deux appels : ces strips-là sont perdus.
    strips (test::kRate);
    CHECK_FALSE (busesProcessed (96000.0));
    CHECK_FALSE (busesProcessed (test::kRate));

    // Une préparation a lieu entre les deux appels.
    strips (96000.0);
    strips (test::kRate);
    h.engine.service();
    REQUIRE (h.engine.sampleRate() == 96000.0);
    CHECK_FALSE (busesProcessed (96000.0));
    strips (96000.0);
    CHECK (busesProcessed (96000.0));
}

TEST_CASE ("aucun geste ne fait claquer le son en cours")
{
    EngineHarness h;
    auto s = neutral();
    s.channels[0].fxDb[0] = 0.0f; // l'effet A renvoie la voie 1 vers A1
    h.engine.fxRack (0).setEntries ({ test::entry (std::make_shared<FakeEffect> (0.5f)) });

    std::vector<float> played;
    int position = 0;
    const auto play = [&] (int blocks)
    {
        h.engine.setState (s);
        for (int b = 0; b < blocks; ++b)
        {
            for (size_t i = 0; i < (size_t) EngineHarness::kBlock; ++i)
            {
                const auto v = 0.3f * (float) std::sin (2.0 * std::numbers::pi * 440.0 * position++ / test::kRate);
                h.in[0][0][i] = v;
                h.in[0][1][i] = -v; // l'autre moitié de la prise mono, en opposition
            }
            h.runBlock();
            played.insert (played.end(), h.out[A1][0].begin(), h.out[A1][0].end());
        }
        h.engine.service();
    };
    play (60);
    played.clear();

    const auto slow = [] { return std::vector<Rack::Entry> { test::entry (std::make_shared<FakeEffect> (1.0f, 480)) }; };
    const std::vector<std::pair<const char*, std::function<void()>>> gestures {
        { "retour d'effet retiré de A1", [&] { s.fx[0].routes[A1] = false; } },
        { "retour d'effet remis", [&] { s.fx[0].routes[A1] = true; } },
        { "prise droite", [&] { s.channels[0].monoSource = MonoSource::right; } },
        { "prise gauche", [&] { s.channels[0].monoSource = MonoSource::left; } },
        { "prise stéréo", [&] { s.channels[0].monoSource = MonoSource::stereo; } },
        { "plugin lent sur une AUTRE voie", [&] { h.engine.channelRack (1, ConsoleEngine::InsertPoint::preFader).setEntries (slow()); } },
        { "plugin lent sur cette voie, après le fader", [&] { h.engine.channelRack (0, ConsoleEngine::InsertPoint::postFader).setEntries (slow()); } },
        { "plugin lent sur un autre bus d'effets", [&] { h.engine.fxRack (1).setEntries (slow()); } },
        { "plugin lent sur le master", [&] { h.engine.masterRack().setEntries (slow()); } },
        { "compensation coupée", [&] { s.latencyCompensation = false; } },
        { "compensation remise", [&] { s.latencyCompensation = true; } },
        { "plugins retirés", [&]
          {
              h.engine.channelRack (1, ConsoleEngine::InsertPoint::preFader).setEntries ({});
              h.engine.channelRack (0, ConsoleEngine::InsertPoint::postFader).setEntries ({});
              h.engine.fxRack (1).setEntries ({});
              h.engine.masterRack().setEntries ({});
          } },
    };
    for (const auto& [name, act] : gestures)
    {
        CAPTURE (name);
        act();
        play (20);
        CHECK (test::worstClick (played, 440.0) < 0.01); // les claquements d'avant : de 0,1 à 0,9
        played.clear();
    }
    CHECK (h.engine.latency().total() == EngineHarness::kGuard);
}

TEST_CASE ("fader baissé d'un coup, avec un plugin après lui : aucune pointe de son")
{
    EngineHarness h;
    h.busGain.fill (0.01f); // le garde-fou masquerait la pointe
    h.engine.setState (neutral());
    h.engine.channelRack (0, ConsoleEngine::InsertPoint::postFader).setEntries ({ test::entry (std::make_shared<FakeEffect> (1.0f, 480)) });
    h.setInput (0, 0.5f, 0.5f);
    h.settle();
    h.engine.service();
    h.settle();
    REQUIRE (h.last (A1) == doctest::Approx (0.5f).epsilon (0.001));

    StripBlock sb;
    std::vector<float> l, r;
    float loudest = 0.0f;
    for (int b = 0; b < 10; ++b) // le son tel qu'il ressort vers le fader du moteur, qui n'a pas encore bougé
    {
        std::array<std::array<std::vector<float>, 2>, kNumStrips> data;
        for (size_t s = 0; s < data.size(); ++s)
            for (size_t side = 0; side < 2; ++side)
            {
                data[s][side].assign ((size_t) EngineHarness::kBlock, s == 0 ? 0.5f : 0.0f);
                sb.channels[s][side] = data[s][side].data();
            }
        sb.numSamples = EngineHarness::kBlock;
        sb.sampleRate = test::kRate;
        sb.audible.fill (true);
        sb.faderGain.fill (0.0f);
        h.engine.processStrips (sb);
        for (const float x : data[0][0])
            loudest = std::max (loudest, std::abs (x));
    }
    CHECK (loudest < 0.55f); // sans la correction : 500
}

TEST_CASE ("une valeur impossible reçue d'une entrée ou d'un bus ne fait pas taire la suite")
{
    EngineHarness h;
    auto s = neutral();
    s.channels[0].eqLowDb = 6.0f; // des filtres, qui garderaient la valeur en mémoire
    h.engine.setState (s);
    h.setInput (0, 0.25f, 0.25f);
    h.settle();
    const float before = h.last (A1);
    REQUIRE (before > 0.2f);
    for (const float bad : { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity() })
    {
        h.in[0][0][3] = h.in[1][1][5] = bad;
        h.runBlock();
        for (const auto& side : h.out[A1])
            CHECK (std::all_of (side.begin(), side.end(), [] (float x) { return std::isfinite (x); }));
        h.setInput (0, 0.25f, 0.25f);
        h.setInput (1, 0.0f, 0.0f);
        h.settle();
        CHECK (h.last (A1) == doctest::Approx (before).epsilon (0.001));
    }
}

TEST_CASE ("réglages et service pendant que l'audio tourne")
{
    EngineHarness h;
    std::atomic<bool> stop { false }, broken { false };
    h.setInput (0, 0.5f, 0.5f);
    std::thread audio ([&]
    {
        while (! stop)
        {
            h.runBlock();
            broken = broken || ! std::isfinite (h.last (A1));
        }
    });
    auto s = neutral();
    for (int i = 0; i < 2000; ++i)
    {
        s.channels[0].eqHighDb = (float) (i % 20) - 10.0f;
        s.channels[0].pfl = i % 5 == 0;
        s.channels[0].fxDb[0] = i % 2 == 0 ? 0.0f : kOffDb;
        h.engine.setState (s);
        h.engine.service();
    }
    stop = true;
    audio.join();
    CHECK_FALSE (broken);
}

TEST_CASE ("plugins : 21 ms d'avance dès le départ, et ce que la machine a demandé de plus est retenu")
{
    const auto effect = std::make_shared<test::SlowEffect> (1.0f);
    double learned = 0.0;
    {
        test::EngineHarness h;
        h.engine.masterRack().setEntries ({ test::entry (effect) });
        CHECK (h.engine.masterRack().marginSamples() == 1024);
        const auto play = [&] (int blocks)
        {
            for (int i = 0; i < blocks; ++i)
            {
                h.runBlock();
                h.engine.service();
                if (! effect->held)
                    h.engine.masterRack().waitUntilIdle();
            }
        };
        play (250);
        for (int i = 0; i < 2; ++i) // un retard peut arriver ; deux, c'est une habitude
        {
            effect->held = true;
            play (5);
            effect->held = false;
            h.engine.masterRack().waitUntilIdle();
            play (20);
        }
        learned = h.engine.learnedMargin();
        CHECK (learned * test::kRate > 1024.0);
        CHECK (learned * test::kRate == doctest::Approx (h.engine.effectLead()));
        CHECK (h.engine.masterRack().marginSamples() == h.engine.effectLead()); // rien ne joue : appliquée aussitôt
    }
    ConsoleEngine next;
    next.setLearnedMargin (learned);
    next.masterRack().setEntries ({ test::entry (effect) });
    StripBlock block;
    block.numSamples = 256;
    block.sampleRate = test::kRate;
    next.processStrips (block); // demande la préparation
    next.service();
    CHECK (next.masterRack().marginSamples() == doctest::Approx (learned * test::kRate));
    next.setLearnedMargin (10.0); // un accident n'alourdit pas toutes les sessions
    CHECK (next.learnedMargin() < 0.05);
}

TEST_CASE ("cœur de REKA : le VST est calculé dans le bloc reçu, et rien d'autre ne touche au son")
{
    struct Vst final : IRackEffect
    {
        std::string name() const override { return "Vst"; }
        void prepare (double, int) override {}
        bool mayStall() const noexcept override { return true; }
        int latencySamples() const noexcept override { return 100; }
        void process (float* const* stereo, int n) noexcept override
        {
            thread = std::this_thread::get_id();
            for (int i = 0; i < n; ++i, at = (at + 1) % 100)
                for (size_t ch = 0; ch < 2; ++ch)
                    stereo[ch][i] = std::exchange (delay[ch][at], stereo[ch][i]) * 0.5f;
        }
        std::array<std::array<float, 100>, 2> delay {};
        size_t at = 0;
        std::thread::id thread;
    };
    EngineHarness h;
    h.engine.setPluginsProtected (false);
    h.engine.setState (neutral());
    auto vst = std::make_shared<Vst>();
    h.engine.channelRack (0, ConsoleEngine::InsertPoint::preFader).setEntries ({ test::entry (vst) });
    h.settle();
    h.engine.service();
    h.settle();
    CHECK (h.engine.latency().guard == 0);
    CHECK (h.engine.latency().total() == 100); // la latence du plugin, et c'est tout
    CHECK (vst->thread == std::this_thread::get_id());

    const auto first = [&] (int strip)
    {
        h.clearInputs();
        h.in[(size_t) strip][0][0] = h.in[(size_t) strip][1][0] = 1.0f;
        h.runBlock();
        const auto out = h.out[A1][0];
        h.clearInputs();
        h.settle (4);
        return test::nonZeroPositions (out);
    };
    CHECK (first (0) == std::vector<size_t> { 100 });
    CHECK (first (4) == std::vector<size_t> { 0 }); // les autres voies sortent aussitôt

    // Trop fort : ça passe tel quel, comme dans REKA.
    h.busGain.fill (1.0f);
    h.setInput (4, 1.5f, 1.5f);
    h.settle (4);
    CHECK (h.last (A1) == doctest::Approx (1.5f));
    CHECK (h.engine.takeGuardGain() == 1.0f);
}

TEST_CASE ("cœur de REKA : une voie au neutre rend le même son que REKA, des deux côtés")
{
    struct Vst final : IRackEffect // sa sortie dépend de tout ce qu'il a entendu : le moindre écart se verrait
    {
        std::string name() const override { return "Vst"; }
        void prepare (double, int) override {}
        bool mayStall() const noexcept override { return true; }
        int latencySamples() const noexcept override { return 0; }
        void process (float* const* stereo, int n) noexcept override
        {
            for (int i = 0; i < n; ++i)
                for (size_t ch = 0; ch < 2; ++ch)
                    stereo[ch][i] = memory[ch] = 0.3f * memory[ch] + 0.8f * stereo[ch][i];
        }
        std::array<float, 2> memory {};
    };
    for (const int voice : { 1, 6 }) // une voie mono réglée sur « Stéréo », et une voie stéréo
    {
        CAPTURE (voice);
        EngineHarness h;
        h.engine.setPluginsProtected (false);
        auto s = neutral();
        s.channels[(size_t) voice].monoSource = MonoSource::stereo;
        h.engine.setState (s);
        h.engine.channelRack (voice, ConsoleEngine::InsertPoint::preFader).setEntries ({ test::entry (std::make_shared<Vst>()) });
        h.settle();
        h.engine.service();
        h.settle();

        auto& in = h.in[(size_t) s.channels[(size_t) voice].strip];
        Vst reka; // la boucle de REKA : le bloc reçu, donné tel quel au VST
        double worst = 0.0, t = 0.0;
        for (int b = 0; b < 60; ++b)
        {
            for (size_t i = 0; i < (size_t) EngineHarness::kBlock; ++i, ++t)
            {
                in[0][i] = 0.4f * (float) std::sin (0.031 * t);
                in[1][i] = 0.3f * (float) std::sin (0.077 * t);
            }
            auto expected = in;
            float* sides[2] { expected[0].data(), expected[1].data() };
            reka.process (sides, EngineHarness::kBlock);
            h.runBlock();
            for (size_t side = 0; b >= 10 && side < 2; ++side)
                for (size_t i = 0; i < expected[side].size(); ++i)
                    worst = std::max (worst, (double) std::abs (h.out[A1][side][i] - expected[side][i]));
        }
        CHECK (worst < 1.0e-6);
    }
}

TEST_CASE ("passer d'un cœur audio à l'autre pendant que le son joue ne claque pas")
{
    EngineHarness h;
    h.engine.setState (neutral());
    std::vector<float> played;
    double t = 0.0;
    const auto play = [&] (int blocks)
    {
        for (int b = 0; b < blocks; ++b)
        {
            for (size_t i = 0; i < (size_t) EngineHarness::kBlock; ++i, ++t)
                h.in[0][0][i] = h.in[0][1][i] = 0.5f * (float) std::sin (2.0 * std::numbers::pi * 440.0 * t / test::kRate);
            h.runBlock();
            h.engine.service();
            played.insert (played.end(), h.out[A1][0].begin(), h.out[A1][0].end());
        }
    };
    play (60);
    for (const bool wanted : { false, true, false, true })
    {
        CAPTURE (wanted);
        played.clear();
        h.engine.setPluginsProtected (wanted);
        play (30);
        CHECK (test::worstClick (played, 440.0) < 0.01);
    }
}

TEST_SUITE_END();
