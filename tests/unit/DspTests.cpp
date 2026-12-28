#include "TestHelpers.h"
#include "core/dsp/MultiFx.h"
#include "core/util/FaderTaper.h"
#include "core/util/Utf16.h"

#include <doctest/doctest.h>

using namespace c1202;

TEST_SUITE_BEGIN ("dsp");

namespace
{
// Gain en dB d'un filtre à une fréquence donnée, mesuré avec une sinusoïde.
float responseDb (dsp::Biquad filter, float hz)
{
    double in = 0, out = 0;
    for (int i = 0; i < 48000; ++i)
    {
        const auto x = (float) std::sin (2.0 * 3.141592653589793 * hz * i / test::kRate);
        const float y = filter.process (x);
        if (i > 24000)
        {
            in += x * x;
            out += y * y;
        }
    }
    return (float) (10.0 * std::log10 (out / in));
}
} // namespace

TEST_CASE ("la loi de fader est réversible et 0 dB tombe à 76 % de la course")
{
    CHECK (faderPositionToDb (0.0f) == kFaderMinDb);
    CHECK (faderPositionToDb (1.0f) == kFaderMaxDb);
    CHECK (faderDbToPosition (0.0f) == doctest::Approx (0.76f));
    for (float db = -60.0f; db <= 12.0f; db += 0.37f)
        CHECK (faderPositionToDb (faderDbToPosition (db)) == doctest::Approx (db).epsilon (0.001));
}

TEST_CASE ("l'égaliseur suit la fiche technique : 80 Hz, 1 kHz, 12 kHz, ±10 dB")
{
    dsp::Biquad low, mid, high, cut;
    low.setLowShelf (test::kRate, spec::kEqLowHz, 10.0f);
    mid.setPeak (test::kRate, spec::kEqMidHz, -10.0f, spec::kEqMidQ);
    high.setHighShelf (test::kRate, spec::kEqHighHz, 10.0f);
    cut.setHighPass (test::kRate, spec::kLowCutHz);

    CHECK (responseDb (low, 20.0f) == doctest::Approx (10.0f).epsilon (0.05));
    CHECK (responseDb (low, spec::kEqLowHz) == doctest::Approx (5.0f).epsilon (0.05));
    CHECK (std::abs (responseDb (low, 2000.0f)) < 0.1f);
    CHECK (responseDb (mid, spec::kEqMidHz) == doctest::Approx (-10.0f).epsilon (0.02));
    CHECK (responseDb (high, spec::kEqHighHz) == doctest::Approx (5.0f).epsilon (0.05));
    CHECK (responseDb (high, 22000.0f) > 9.0f);
    CHECK (responseDb (cut, spec::kLowCutHz) == doctest::Approx (-3.0f).epsilon (0.05));
    CHECK (responseDb (cut, 20.0f) < -20.0f);
}

TEST_CASE ("la ligne à retard retarde exactement")
{
    dsp::DelayLine d;
    d.prepare (100);
    std::vector<float> x (256, 0.0f);
    x[0] = 1.0f;
    d.process (x.data(), 256, 100);
    CHECK (test::nonZeroPositions (x) == std::vector<size_t> { 100 });
}

TEST_CASE ("la ligne à retard change de retard sans claquer, même au milieu d'un changement")
{
    const auto tone = [] (int i) { return std::sin (2.0 * std::numbers::pi * 440.0 * i / test::kRate); };
    dsp::DelayLine d;
    d.prepare (480);
    std::vector<float> all;
    int position = 0;
    for (const int delay : { 0, 0, 0, 480, 480, 480, 480, 0, 200, 480, 0, 0, 0, 0 })
    {
        std::vector<float> x (240);
        for (auto& v : x)
            v = (float) tone (position++);
        d.process (x.data(), (int) x.size(), delay);
        all.insert (all.end(), x.begin(), x.end());
    }
    CHECK (test::worstClick (all, 440.0) < 0.01); // un saut : jusqu'à 2
    CHECK (all.back() == doctest::Approx (tone (position - 1)).epsilon (0.001)); // arrivé au dernier retard demandé
}

TEST_CASE ("les 16 programmes produisent un signal borné, puis s'éteignent")
{
    for (int program = 0; program < spec::kNumPrograms; ++program)
        for (const float parameter : { 0.0f, 1.0f })
        {
            CAPTURE (program);
            CAPTURE (parameter);
            MultiFx fx;
            fx.setProgram (program);
            fx.setParameter (parameter);
            fx.prepare (test::kRate, 480);

            std::vector<float> l (480), r (480);
            float* stereo[2] { l.data(), r.data() };
            float peak = 0.0f, tail = 0.0f;
            constexpr int kBlocks = 600; // 6 s, dont 0,5 s de signal
            bool finite = true;
            for (int b = 0; b < kBlocks; ++b)
            {
                for (size_t i = 0; i < 480; ++i)
                    l[i] = r[i] = b < 50 ? 0.5f * std::sin ((float) i * 0.0785398f) : 0.0f;
                fx.process (stereo, 480);
                for (size_t i = 0; i < 480; ++i)
                {
                    finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
                    peak = std::max ({ peak, std::abs (l[i]), std::abs (r[i]) });
                    if (b == kBlocks - 1)
                        tail = std::max ({ tail, std::abs (l[i]), std::abs (r[i]) });
                }
            }
            CHECK (finite);
            CHECK (peak > 0.02f);
            CHECK (peak < 2.0f);
            CHECK (tail < peak * 0.05f);
        }
}

TEST_CASE ("changer de programme en cours de route ne produit pas de saut")
{
    MultiFx fx;
    fx.setProgram (7);
    fx.prepare (test::kRate, 64);
    std::vector<float> l (64), r (64);
    float* stereo[2] { l.data(), r.data() };
    float previous = 0.0f, biggestStep = 0.0f;
    for (int b = 0; b < 3000; ++b)
    {
        if (b % 200 == 0)
            fx.setProgram ((b / 200) % spec::kNumPrograms);
        for (size_t i = 0; i < 64; ++i)
            l[i] = r[i] = 0.5f * std::sin ((float) (b * 64 + (int) i) * 0.02f);
        fx.process (stereo, 64);
        for (const float x : l)
        {
            biggestStep = std::max (biggestStep, std::abs (x - previous));
            previous = x;
        }
    }
    CHECK (biggestStep < 0.12f);
}

TEST_CASE ("saturation : rien ne dépasse le plafond, sans déformer ni toucher ce qui est en dessous")
{
    dsp::PeakGuard guard;
    guard.prepare (test::kRate);
    int position = 0;
    const auto play = [&] (float level, double seconds, float ceiling = 1.0f)
    {
        std::vector<float> all;
        for (int b = 0; b < (int) (seconds * test::kRate / 128); ++b)
        {
            std::vector<float> l (128), r (128);
            for (size_t i = 0; i < l.size(); ++i)
            {
                l[i] = level * (float) std::sin (2.0 * std::numbers::pi * 200.0 * position++ / test::kRate);
                r[i] = 0.5f * l[i];
            }
            guard.process (l.data(), r.data(), 128, ceiling);
            CHECK (std::abs (r[64] - 0.5f * l[64]) < 1.0e-6f); // l'image stéréo ne bouge pas
            all.insert (all.end(), l.begin(), l.end());
        }
        return all;
    };
    const auto peak = [] (const std::vector<float>& v) { return std::abs (*std::max_element (v.begin(), v.end(), [] (float a, float b) { return std::abs (a) < std::abs (b); })); };

    CHECK (peak (play (1.0f, 0.2)) == doctest::Approx (1.0f).epsilon (0.001));
    CHECK (guard.currentGain() == 1.0f); // le plein niveau passe intact
    const auto loud = play (2.5f, 0.5);
    CHECK (peak (loud) <= 1.0001f);
    // Une fois le gain posé, l'onde garde sa forme. Coupée net à 1, son écart à la sinusoïde serait mille fois plus grand.
    const std::vector<float> settled { loud.begin() + 4800, loud.end() };
    CHECK (test::worstClick (settled, 200.0) < 0.002);
    CHECK (peak (settled) > 0.95f);

    play (0.5f, 1.6);
    CHECK (guard.currentGain() == 1.0f); // et tout revient
    play (2.0f, 1.0, 4.0f);
    CHECK (peak (play (2.0f, 0.1, 4.0f)) == doctest::Approx (2.0f).epsilon (0.001)); // le fader du bus baissera assez
    play (1.0f, 0.1, 0.5f);
    CHECK (peak (play (1.0f, 0.1, 0.5f)) <= 0.5001f);
}

TEST_CASE ("saturation : une pointe soudaine est vue venir, le gain descend sans marche")
{
    dsp::PeakGuard guard;
    guard.prepare (test::kRate);
    const int ahead = dsp::PeakGuard::lookahead (test::kRate);
    std::vector<float> l (4800), r;
    for (size_t i = 0; i < l.size(); ++i)
        l[i] = (i > 2000 && i < 2400 ? 3.0f : 0.3f) * (float) std::sin (2.0 * std::numbers::pi * 440.0 * (double) i / test::kRate);
    l[4000] = std::numeric_limits<float>::infinity();
    r = l;
    const auto before = l;
    for (size_t at = 0; at < l.size(); at += 160)
        guard.process (l.data() + at, r.data() + at, 160, 1.0f);
    float worst = 0.0f, previous = 1.0f;
    for (size_t i = (size_t) ahead; i < l.size(); ++i)
    {
        CHECK (std::abs (l[i]) <= 1.0001f);
        if (const float x = before[i - (size_t) ahead]; std::isfinite (x) && std::abs (x) > 0.05f)
        {
            const float gain = l[i] / x;
            worst    = std::max (worst, std::abs (gain - previous));
            previous = gain;
        }
    }
    CHECK (worst < 0.12f); // coupé à l'instant de la pointe : 0,6 d'un coup
    CHECK (l[(size_t) ahead + 100] == before[100]); // sous le plafond, rien n'est touché
}

TEST_CASE ("les conversions UTF-16 couvrent accents et caractères rares")
{
    const std::string text = "Périphérique – 高音質 🎚";
    CHECK (utf16ToUtf8 (utf8ToUtf16 (text)) == text);
    CHECK (utf8ToUtf16 ("\xFF").size() == 1);
    CHECK (utf8ToUtf16 ("\xE9").size() == 1); // séquence tronquée
}

TEST_SUITE_END();
