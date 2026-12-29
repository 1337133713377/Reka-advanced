#include "TestHelpers.h"

#include <doctest/doctest.h>

using namespace c1202;
using test::FakeEffect;

TEST_SUITE_BEGIN ("rack");

namespace
{
constexpr int kBlock = 128;

std::vector<float> run (Rack& rack, std::vector<float> left, int blocks)
{
    left.resize ((size_t) (kBlock * blocks), 0.0f);
    auto right = left;
    for (int b = 0; b < blocks; ++b)
    {
        float* stereo[2] { left.data() + b * kBlock, right.data() + b * kBlock };
        rack.process (stereo, kBlock);
    }
    return left;
}

float settledGain (Rack& rack)
{
    return run (rack, std::vector<float> (kBlock * 40, 1.0f), 40).back();
}
} // namespace

TEST_CASE ("série puis parallèle : gains et latences")
{
    Rack rack;
    rack.setEntries ({ test::entry (std::make_shared<FakeEffect> (0.5f, 10)),
                       test::entry (std::make_shared<FakeEffect> (1.0f, 100)),
                       test::entry (std::make_shared<FakeEffect> (3.0f, 30), true) });
    rack.prepare (test::kRate, kBlock);
    CHECK (rack.latencySamples() == 110);

    // 0,5 × moyenne (1 ; 3) = 1. Les deux branches, de latences différentes, retombent ensemble.
    const auto out = run (rack, { 1.0f }, 8);
    CHECK (test::nonZeroPositions (out) == std::vector<size_t> { 110 });
    CHECK (out[110] == doctest::Approx (1.0f));
}

TEST_CASE ("dry/wet aligné en latence, sans filtrage en peigne")
{
    auto e = test::entry (std::make_shared<FakeEffect> (1.0f, 64));
    e.slot->setWet (0.5f);
    Rack rack;
    rack.setEntries ({ e });
    rack.prepare (test::kRate, kBlock);
    const auto out = run (rack, { 1.0f }, 4);
    CHECK (test::nonZeroPositions (out) == std::vector<size_t> { 64 });
    CHECK (out[64] == doctest::Approx (1.0f));
}

TEST_CASE ("bypass : signal d'origine, même latence, et le plugin n'est plus appelé")
{
    auto effect = std::make_shared<FakeEffect> (0.25f, 32);
    auto e = test::entry (effect);
    Rack rack;
    rack.setEntries ({ e });
    rack.prepare (test::kRate, kBlock);
    CHECK (settledGain (rack) == doctest::Approx (0.25f));

    e.slot->setBypass (true);
    CHECK (settledGain (rack) == doctest::Approx (1.0f));
    const int calls = effect->calls;
    run (rack, {}, 4);
    CHECK (effect->calls == calls);
    CHECK (rack.latencySamples() == 32);

    e.slot->setBypass (false);
    rack.setBypass (true);
    CHECK (settledGain (rack) == doctest::Approx (1.0f));
}

TEST_CASE ("un plugin qui produit des NaN est isolé, puis réactivable")
{
    auto effect = std::make_shared<FakeEffect> (0.5f);
    auto e = test::entry (effect);
    Rack rack;
    rack.setEntries ({ e });
    rack.prepare (test::kRate, kBlock);
    effect->produceNaN = true;
    for (const float x : run (rack, std::vector<float> (kBlock * 4, 1.0f), 4))
        REQUIRE (std::isfinite (x));
    CHECK (e.slot->fault() == SlotFault::invalidOutput);

    effect->produceNaN = false;
    e.slot->setBypass (false);
    CHECK (e.slot->fault() == SlotFault::none);
    CHECK (settledGain (rack) == doctest::Approx (0.5f));
}

TEST_CASE ("un plugin trop gourmand est mis hors circuit après une seconde d'audio")
{
    auto effect = std::make_shared<FakeEffect> (0.5f);
    effect->burnSeconds = 0.004; // pour un bloc qui dure 2,7 ms
    auto e = test::entry (effect);
    e.slot->setCpuLimit (0.9f);
    Rack rack;
    rack.setEntries ({ e });
    rack.prepare (test::kRate, kBlock);
    run (rack, {}, 200); // 0,53 s
    CHECK (e.slot->fault() == SlotFault::none);
    CHECK (e.slot->cpuLoad() > 1.0f);
    run (rack, {}, 400);
    CHECK (e.slot->fault() == SlotFault::cpuOverload);
}

TEST_CASE ("un changement de latence du plugin est pris en compte")
{
    auto effect = std::make_shared<FakeEffect> (1.0f, 0);
    Rack rack;
    rack.setEntries ({ test::entry (effect) });
    rack.prepare (test::kRate, kBlock);
    effect->latency = 77;
    rack.service();
    CHECK (rack.latencySamples() == 77);
}

TEST_CASE ("ajouter, déplacer ou retirer un effet pendant que le son joue ne claque pas")
{
    Rack rack;
    rack.prepare (test::kRate, kBlock);
    const auto half = test::entry (std::make_shared<FakeEffect> (0.5f, 480)), inverted = test::entry (std::make_shared<FakeEffect> (-1.0f));
    std::vector<float> played;
    int position = 0;
    const auto play = [&] (std::vector<Rack::Entry> chain)
    {
        for (auto& e : chain)
            if (! e.slot->isPreparedFor (test::kRate, kBlock))
                e.slot->prepare (test::kRate, kBlock);
        rack.setEntries (std::move (chain));
        for (int b = 0; b < 30; ++b)
        {
            std::vector<float> l (kBlock), r (kBlock);
            for (size_t i = 0; i < l.size(); ++i)
                l[i] = r[i] = 0.8f * (float) std::sin (2.0 * std::numbers::pi * 440.0 * position++ / test::kRate);
            float* stereo[2] { l.data(), r.data() };
            rack.process (stereo, kBlock);
            played.insert (played.end(), l.begin(), l.end());
            rack.service();
        }
        return *std::max_element (played.end() - 480, played.end());
    };
    CHECK (play ({}) == doctest::Approx (0.8f).epsilon (0.01));
    CHECK (play ({ half }) == doctest::Approx (0.4f).epsilon (0.01));
    CHECK (rack.liveLatency() == 480);
    CHECK (play ({ half, inverted }) == doctest::Approx (0.4f).epsilon (0.01));
    CHECK (play ({ inverted, half }) == doctest::Approx (0.4f).epsilon (0.01));
    CHECK (play ({ inverted }) == doctest::Approx (0.8f).epsilon (0.01));
    CHECK (play ({}) == doctest::Approx (0.8f).epsilon (0.01));
    CHECK (rack.isIdle());
    CHECK (test::worstClick (played, 440.0) < 0.01); // sans fondu : de 0,4 à 1,6
}

namespace
{
// Joue une note à travers un rack, bloc par bloc. En temps normal le plugin a toujours fini : on l'attend.
struct Player
{
    explicit Player (std::vector<Rack::Entry> chain, bool dryWhenLate = true)
    {
        rack.setDryWhenLate (dryWhenLate);
        rack.setEntries (std::move (chain));
        rack.prepare (test::kRate, kBlock);
    }
    void play (int blocks, bool wait = true)
    {
        for (int b = 0; b < blocks; ++b)
        {
            std::vector<float> l (kBlock), r (kBlock);
            for (size_t i = 0; i < l.size(); ++i)
                l[i] = r[i] = 0.5f * (float) std::sin (2.0 * std::numbers::pi * 440.0 * position++ / test::kRate);
            float* stereo[2] { l.data(), r.data() };
            const auto start = std::chrono::steady_clock::now();
            rack.process (stereo, kBlock);
            longest = std::max (longest, std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count());
            played.insert (played.end(), l.begin(), l.end());
            rack.service();
            if (wait)
                rack.waitUntilIdle();
        }
    }
    float peak (size_t last = 480) const { return *std::max_element (played.end() - (std::ptrdiff_t) last, played.end()); }
    double click (size_t from = 0) const { return test::worstClick ({ played.begin() + (std::ptrdiff_t) from, played.end() }, 440.0); }

    Rack rack;
    std::vector<float> played;
    int position = 0;
    double longest = 0.0;
};
} // namespace

TEST_CASE ("un plugin calcule à part : une marge d'un bloc, comptée dans la latence")
{
    auto effect = std::make_shared<test::SlowEffect> (0.5f);
    Rack rack;
    rack.setEntries ({ test::entry (effect), test::entry (std::make_shared<FakeEffect> (1.0f, 10)) });
    rack.prepare (test::kRate, kBlock);
    CHECK (rack.marginSamples() == kBlock);
    CHECK (rack.latencySamples() == kBlock + 10);
    std::vector<float> out;
    for (int b = 0; b < 6; ++b)
    {
        std::vector<float> l (kBlock, 0.0f), r (kBlock, 0.0f);
        l[0] = r[0] = b == 0 ? 1.0f : 0.0f;
        float* stereo[2] { l.data(), r.data() };
        rack.process (stereo, kBlock);
        out.insert (out.end(), l.begin(), l.end());
        rack.waitUntilIdle();
    }
    CHECK (rack.liveLatency() == rack.latencySamples());
    CHECK (test::nonZeroPositions (out) == std::vector<size_t> { kBlock + 10 });
    CHECK (out[kBlock + 10] == doctest::Approx (0.5f));
    CHECK (rack.lateCount() == 0);

    rack.setProtected (false); // dans le moteur audio, comme avant
    CHECK (rack.marginSamples() == 0);
    CHECK (settledGain (rack) == doctest::Approx (0.5f));
    CHECK (rack.liveLatency() == 10);
}

TEST_CASE ("un plugin bloqué ne retient pas le son : pas de coupure, pas de claquement, même niveau")
{
    auto effect = std::make_shared<test::SlowEffect> (0.4f);
    Player p ({ test::entry (effect) });
    p.play (200);
    const auto calm = p.click (kBlock * 10);
    REQUIRE (p.peak() == doctest::Approx (0.2f).epsilon (0.01));

    p.longest = 0.0;
    for (const int length : { 1, 7, 300 }) // le dernier dépasse tout ce qui peut attendre
    {
        effect->held = true;
        p.play (length, false);
        CHECK (p.peak() == doctest::Approx (0.2f).epsilon (0.05)); // le signal d'origine, au niveau de l'effet
        effect->held = false;
        p.play (60);
        CHECK (p.peak() == doctest::Approx (0.2f).epsilon (0.02));
    }
    CHECK (p.longest < 0.25); // le moteur audio n'a jamais attendu
    CHECK (p.rack.lateCount() >= 2);
    CHECK (calm < 0.0005);
    CHECK (p.click (kBlock * 10) < 0.004); // une coupure nette ferait 0,2
    CHECK_FALSE (effect->overlapped);
}

namespace
{
// Un effet dont le son n'a rien à voir avec ce qu'il reçoit, comme un gate ou une voix changée de hauteur.
struct OtherNote final : IRackEffect
{
    std::string name() const override { return "Autre note"; }
    int latencySamples() const noexcept override { return 0; }
    void prepare (double, int) override {}
    bool mayStall() const noexcept override { return true; }
    void process (float* const* stereo, int n) noexcept override
    {
        while (held)
            std::this_thread::sleep_for (std::chrono::microseconds (200));
        for (int i = 0; i < n; ++i)
            stereo[0][i] = stereo[1][i] = 0.3f * (float) std::sin (2.0 * std::numbers::pi * kHz * position++ / test::kRate);
    }
    static constexpr double kHz = 187.0;
    std::atomic<bool> held { false };
    int position = 0;
};
} // namespace

TEST_CASE ("un effet en retard se prolonge lui-même : on n'entend ni clic, ni le signal d'origine")
{
    auto effect = std::make_shared<OtherNote>();
    Player p ({ test::entry (effect) });
    p.play (200);
    const size_t from = p.played.size();
    for (const int length : { 1, 3, 7, 14 }) // jusqu'à 37 ms de trou
    {
        effect->held = true;
        p.play (length + 1, false);
        effect->held = false;
        p.rack.waitUntilIdle();
        p.play (37);
    }
    REQUIRE (p.rack.lateCount() >= 3);
    const std::vector<float> after (p.played.begin() + (std::ptrdiff_t) from, p.played.end());
    MESSAGE ("pire écart : " << test::worstClick (after, OtherNote::kHz));
    CHECK (test::worstClick (after, OtherNote::kHz) < 0.004); // l'original à la place : 0,02 à 0,3
    for (size_t at = 0; at + 480 <= after.size(); at += 480) // ni trou, ni bosse
        CHECK (*std::max_element (after.begin() + (std::ptrdiff_t) at, after.begin() + (std::ptrdiff_t) at + 480) == doctest::Approx (0.3f).epsilon (0.1));
}

TEST_CASE ("un trou pendant une montée du son ne crée pas de bosse")
{
    constexpr std::int64_t edge = 8000;
    GapFiller filler;
    filler.prepare (test::kRate);
    GapFiller::Ring ring;
    for (auto& side : ring)
    {
        side.assign (16384, 0.0f);
        for (size_t i = 7200; i < (size_t) edge; ++i) // silence, montée de 5 ms, plein, puis de nouveau une montée
            side[i] = std::min (1.0f, (float) ((i - 7200) % 560) / 240.0f);
    }
    for (std::int64_t at = edge - 700; at <= edge; at += 7)
    {
        filler.start (ring, at, 0);
        for (int i = 0; i < 4000; ++i)
        {
            const auto x = filler.next ({ 0.0f, 0.0f });
            REQUIRE (std::abs (x[0]) <= 1.021f); // sans limite, ça dépasse
        }
    }
}

TEST_CASE ("retards répétés : le rack dit ce qui a manqué, et ne change jamais sa marge de lui-même")
{
    auto effect = std::make_shared<test::SlowEffect> (1.0f);
    Player p ({ test::entry (effect) });
    p.play (400);
    for (int i = 0; i < 3; ++i)
    {
        effect->held = true;
        p.play (4, false);
        effect->held = false;
        p.rack.waitUntilIdle();
        p.play (40);
        CHECK (p.rack.takeMissed() >= 3 * kBlock);
        CHECK (p.rack.takeMissed() == 0);
        CHECK (p.rack.lastMissed() >= 3 * kBlock);
        CHECK (p.rack.marginSamples() == kBlock);
    }
    p.rack.beginBlock (kBlock, 5 * kBlock); // la console en donne plus
    p.play (40);
    CHECK (p.rack.liveLatency() == 5 * kBlock);
    const auto counted = p.rack.lateCount();
    effect->held = true;
    p.play (4, false);
    effect->held = false;
    p.rack.waitUntilIdle();
    p.play (40);
    CHECK (p.rack.lateCount() == counted); // le même retard tient dedans
    CHECK (p.click (kBlock * 10) < 0.04);  // sans raccord : 0,4
}

TEST_CASE ("un résultat presque prêt est attendu un instant ; un plugin bloqué, une seule fois")
{
    using namespace std::chrono_literals;
    auto effect = std::make_shared<test::SlowEffect> (1.0f);
    Rack rack;
    rack.setEntries ({ test::entry (effect) });
    rack.prepare (test::kRate, kBlock);
    std::vector<float> l (kBlock), r (kBlock);
    float* stereo[2] { l.data(), r.data() };
    const auto play = [&] (Rack::Clock::duration patience)
    {
        const auto start = Rack::Clock::now();
        rack.beginBlock (kBlock, 0, start + patience);
        rack.process (stereo, kBlock);
        return Rack::Clock::now() - start;
    };
    for (int i = 0; i < 200; ++i) // d'affilée, comme une carte qui se rattrape : le plugin n'a jamais le temps d'avance
        play (2s);
    CHECK (rack.lateCount() == 0);

    rack.waitUntilIdle();
    effect->held = true;
    play (0ms);
    CHECK (play (50ms) >= 50ms);
    CHECK (rack.lateCount() == 1);
    const auto start = Rack::Clock::now();
    for (int i = 0; i < 10; ++i)
        play (200ms);
    CHECK (Rack::Clock::now() - start < 200ms);
    effect->held = false;
}

TEST_CASE ("craquements : attribués à l'effet qui les crée, pas à celui qui les reçoit ni aux consonnes")
{
    struct Breaking final : IRackEffect // casse l'onde toutes les 100 ms, sur demande
    {
        std::string name() const override { return "Casse"; }
        void prepare (double, int) override {}
        int latencySamples() const noexcept override { return 100; }
        void process (float* const* stereo, int n) noexcept override
        {
            for (int i = 0; i < n; ++i, at = (at + 1) % 4800)
                for (size_t ch = 0; ch < 2; ++ch)
                    stereo[ch][i] = std::exchange (delay[ch][(size_t) (at % 100)], stereo[ch][i]) + (breaks && at < 3 ? 0.2f : 0.0f);
        }
        std::array<std::array<float, 100>, 2> delay {};
        bool breaks = false;
        int at = 0;
    };
    auto clean = std::make_shared<Breaking>(), broken = std::make_shared<Breaking>(), last = std::make_shared<Breaking>();
    broken->breaks = true;
    std::vector<Rack::Entry> chain { test::entry (clean), test::entry (broken), test::entry (last) };
    Rack rack;
    rack.setEntries (chain);
    rack.prepare (test::kRate, kBlock);
    std::vector<float> l (kBlock), r (kBlock);
    float* stereo[2] { l.data(), r.data() };
    std::uint32_t noise = 1;
    for (int b = 0, t = 0; b < 4 * 48000 / kBlock; ++b)
    {
        for (size_t i = 0; i < l.size(); ++i, ++t) // une voix : des voyelles, et des consonnes qui éclatent
        {
            noise = noise * 1664525u + 1013904223u;
            const float s = (float) noise / 4294967296.0f - 0.5f;
            const bool consonant = t % 9600 < 1500;
            l[i] = r[i] = 0.4f * (float) std::sin (2.0 * std::numbers::pi * 150.0 * t / test::kRate) + (consonant ? 0.4f : 0.002f) * s;
        }
        rack.process (stereo, kBlock);
    }
    CHECK (chain[0].slot->heard().born == 0);
    CHECK (chain[0].slot->heard().arriving >= 10); // les consonnes
    CHECK (chain[1].slot->heard().born >= 14);     // une trentaine, mais la moitié tombe sur une consonne
    CHECK (chain[2].slot->heard().born == 0);
    CHECK (chain[1].slot->heard().peakOut == doctest::Approx (0.6f).epsilon (0.05));
}

TEST_CASE ("craquements : un effet qui retarde un côté (Haas) n'en est pas accusé")
{
    dsp::ClickWatch watch;
    watch.prepare (test::kRate);
    std::vector<float> voice (48000 * 4), late (voice.size());
    std::uint32_t noise = 1;
    for (size_t i = 0; i < voice.size(); ++i)
    {
        noise = noise * 1664525u + 1013904223u;
        voice[i] = 0.1f * (float) std::sin (2.0 * std::numbers::pi * 150.0 * (double) i / test::kRate) * ((i + 9000) % 14400 > 5000 && i > 5400 ? 1.0f : 0.0f)
                 + ((i + 9000) % 14400 < 60 ? 0.2f : 0.0001f) * ((float) noise / 4294967296.0f - 0.5f);
        late[i] = i >= 1200 ? voice[i - 1200] : 0.0f; // 25 ms
    }
    int born = 0, arriving = 0;
    for (size_t i = 0; i + kBlock <= voice.size(); i += kBlock)
    {
        const float* const in[2] { &voice[i], &voice[i] };
        const float* const out[2] { &voice[i], &late[i] };
        const auto found = watch.process (in, out, kBlock);
        born += found.born;
        arriving += found.arriving;
    }
    CHECK (born == 0);
    CHECK (arriving >= 20);
}

TEST_CASE ("avance des effets : elle ne bouge ni pour un retard isolé, ni pendant que le son joue")
{
    constexpr int second = (int) test::kRate;
    EffectLead lead;
    lead.prepare (test::kRate, 1024);
    const auto play = [&] (int samples, bool calm = false) { return lead.update (samples, kBlock, calm); };
    lead.missed (500); // un plugin qui démarre
    CHECK (play (10 * second) == 1024);
    lead.missed (500);
    CHECK (lead.wanted() == 1024);
    play (60 * second);
    CHECK (lead.lacked() == 0);
    lead.missed (500); // une habitude : on le retient
    const int wanted = lead.wanted();
    CHECK (lead.lacked() == wanted);
    CHECK (wanted >= 1524);
    CHECK (play (second) == 1024); // mais le son joue
    CHECK (play (kBlock, true) == wanted);

    play (60 * second);
    for (int i = 0; i < 3; ++i) // ils s'enchaînent : tout de suite, et d'un seul coup
    {
        CHECK (play (second) == wanted);
        lead.missed (300);
    }
    CHECK (play (kBlock) == lead.wanted());
    CHECK (lead.current() > wanted);

    lead.prepare (test::kRate, 1024);
    CHECK (lead.update (kBlock, 2048, false) == 2048); // au démarrage, la carte montre ce qu'elle livre d'un coup
    CHECK (lead.lacked() == 0);                        // rien à retenir pour la prochaine fois : ses tampons peuvent changer
    lead.update (10 * second, 2048, false);
    CHECK (lead.update (kBlock, 3072, false) == 2048);
    CHECK (lead.update (kBlock, 100000, true) == EffectLead::kLongestPeriod);
}

TEST_CASE ("effet qui se reconfigure : le signal d'origine le remplace, aligné et sans claquer")
{
    auto effect = std::make_shared<FakeEffect> (0.4f, 100);
    Player p ({ test::entry (effect) });
    for (int i = 0; i < 6; ++i)
    {
        p.play (50);
        effect->busy = ! effect->busy;
    }
    p.play (50);
    CHECK (p.click (kBlock * 10) < 0.04); // sans raccord : 0,3
}

TEST_CASE ("retards sans fin, même avec la plus longue marge : l'effet s'arrête, le son reste entier")
{
    auto effect = std::make_shared<test::SlowEffect> (1.0f);
    const auto slot = test::entry (effect);
    Player p ({ slot });
    p.rack.prepare (test::kRate, kBlock, EffectLead::kLongest);
    p.play (400);
    for (int i = 0; i < 40 && slot.slot->fault() == SlotFault::none; ++i)
    {
        effect->held = true;
        p.play (EffectLead::kLongest / kBlock + 4, false);
        effect->held = false;
        p.rack.waitUntilIdle();
        p.play (60);
    }
    CHECK (slot.slot->fault() == SlotFault::cpuOverload);
    CHECK (p.rack.marginSamples() == EffectLead::kLongest);
}

TEST_CASE ("bus d'effets : pendant un long retard, le retour se tait au lieu de doubler le son direct")
{
    auto effect = std::make_shared<test::SlowEffect> (1.0f);
    Player p ({ test::entry (effect) }, false);
    p.play (50);
    effect->held = true;
    p.play (40, false); // le prolongement dure moins de 80 ms
    CHECK (p.peak() < 0.001f);
    effect->held = false;
}

TEST_CASE ("un gros bloc du serveur, livré en morceaux, tient dans la marge")
{
    auto effect = std::make_shared<test::SlowEffect> (1.0f);
    Rack rack;
    rack.setEntries ({ test::entry (effect) });
    rack.prepare (test::kRate, kBlock);
    std::vector<float> l (kBlock), r (kBlock);
    float* stereo[2] { l.data(), r.data() };
    rack.beginBlock (kBlock, 4 * kBlock);
    CHECK (rack.liveLatency() == 4 * kBlock);
    rack.process (stereo, kBlock);
    CHECK (rack.latencySamples() == 4 * kBlock);
}

TEST_CASE ("des effets trop lourds ensemble : le plus lourd s'arrête, le son continue")
{
    auto light = std::make_shared<test::SlowEffect> (1.0f), heavy = std::make_shared<test::SlowEffect> (1.0f);
    const auto a = test::entry (light), b = test::entry (heavy);
    for (auto* s : { a.slot.get(), b.slot.get() })
        s->setCpuLimit (0.9f);
    light->burnSeconds = 0.0013; // sur 2,7 ms
    heavy->burnSeconds = 0.0020;
    Player p ({ a, b });
    const auto start = std::chrono::steady_clock::now();
    for (int block = 0; block < 1500 && b.slot->fault() == SlotFault::none; ++block)
    {
        p.play (1, false);
        std::this_thread::sleep_until (start + block * std::chrono::microseconds (2667));
    }
    CHECK (b.slot->fault() == SlotFault::cpuOverload);
    CHECK (a.slot->fault() == SlotFault::none);
}

TEST_CASE ("plugins ajoutés, retirés et passés d'un rack à l'autre pendant que le son joue")
{
    std::array<Rack, 2> racks;
    for (auto& r : racks)
        r.prepare (test::kRate, kBlock);
    std::atomic<bool> stop { false }, broken { false };
    std::thread audio ([&]
    {
        std::vector<float> l (kBlock), r (kBlock);
        float* stereo[2] { l.data(), r.data() };
        while (! stop)
        {
            for (auto& rack : racks)
            {
                std::fill (l.begin(), l.end(), 1.0f);
                std::fill (r.begin(), r.end(), 1.0f);
                rack.process (stereo, kBlock);
                for (const float x : l)
                    if (! std::isfinite (x) || std::abs (x) > 1.05f)
                        broken = true;
            }
            std::this_thread::sleep_for (std::chrono::microseconds (100));
        }
    });
    std::vector<std::shared_ptr<test::SlowEffect>> effects;
    std::vector<Rack::Entry> chain;
    for (int i = 0; i < 4; ++i)
        chain.push_back (test::entry (effects.emplace_back (std::make_shared<test::SlowEffect> (1.0f))));
    for (int i = 0; i < 600; ++i)
    {
        const auto cut = chain.begin() + i % 5;
        racks[0].setEntries ({ chain.begin(), cut });
        racks[1].setEntries ({ cut, chain.end() });
        racks[(size_t) i % 2].setBypass (i % 7 == 0);
        if (i % 50 == 0)
            racks[0].setProtected (i % 100 == 0);
        for (auto& r : racks)
            r.service();
        std::this_thread::sleep_for (std::chrono::microseconds (300));
    }
    stop = true;
    audio.join();
    CHECK_FALSE (broken);
    for (auto& e : effects)
        CHECK_FALSE (e->overlapped); // jamais calculé par deux threads à la fois
}

TEST_CASE ("rack vide : signal intact, latence nulle")
{
    Rack rack;
    rack.prepare (test::kRate, kBlock);
    CHECK (settledGain (rack) == 1.0f);
    CHECK (rack.isEmpty());
    CHECK (rack.latencySamples() == 0);
}

TEST_CASE ("modifier la chaîne pendant que l'audio tourne")
{
    Rack rack;
    rack.prepare (test::kRate, kBlock);
    std::atomic<bool> stop { false }, broken { false };
    std::thread audio ([&]
    {
        std::vector<float> l (kBlock), r (kBlock);
        float* stereo[2] { l.data(), r.data() };
        while (! stop)
        {
            std::fill (l.begin(), l.end(), 1.0f);
            std::fill (r.begin(), r.end(), 1.0f);
            rack.process (stereo, kBlock);
            for (const float x : l)
                if (! std::isfinite (x) || std::abs (x) > 1.01f)
                    broken = true;
        }
    });

    std::vector<Rack::Entry> chain;
    for (int i = 0; i < 1500; ++i)
    {
        if (chain.size() < 4)
            chain.push_back (test::entry (std::make_shared<FakeEffect> (1.0f, i % 50), i % 3 == 0));
        else
            chain.erase (chain.begin() + i % 4);
        rack.setEntries (chain);
        rack.setBypass (i % 7 == 0);
        rack.service();
    }
    stop = true;
    audio.join();
    CHECK_FALSE (broken);
}

TEST_SUITE_END();
