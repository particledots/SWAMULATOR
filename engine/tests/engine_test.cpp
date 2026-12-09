// Self-test for the Swarmulator engine. Run automatically by the build; the build fails if any check fails.
// (The measuring helpers, and the pitch-rule, voice, level, automation and CPU checks, follow TONALATOR's self-test.)

#include "swarmulator/Engine.h"
#include "swarmulator/Pitch.h"
#include "swarmulator/Presets.h"
#include "swarmulator/Scales.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace swarmulator;

static int failures = 0;
static int checks = 0;

#define CHECK(cond, ...)                                                   \
    do {                                                                   \
        ++checks;                                                          \
        if (! (cond)) {                                                    \
            std::printf ("FAIL line %d: %s   ", __LINE__, #cond);          \
            std::printf (__VA_ARGS__);                                     \
            std::printf ("\n");                                            \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

static const double kSr = 48000.0;
static const int kBlock = 256;
static const double kPi = 3.14159265358979323846;
// One oscillator's fundamental in the output at Volume 0 dB: a ramp of the engine's mix scale (0.12) has 2/pi of it.
static const double kOne = 0.12 * 2.0 / kPi;

// ------------------------------------------------------------------------------------------------ helpers

// A bare set-up to measure with: no detune, nothing patched, Drone (always sounding at the last note), Volume 0 dB.
static Params bare()
{
    Params p;
    p.detune[0] = p.detune[1] = p.detune[2] = 0.0f;
    p.fmFrom = PatOff;
    p.pwmFrom = PatOff;
    p.ctrlFrom = PatOff;
    p.ampMode = AmpDrone;
    p.volume = std::sqrt (0.5f);
    return p;
}

static std::vector<float> render (Engine& e, const Params& p, double seconds, std::vector<float>* right = nullptr,
                                  const std::function<float (double)>& sc = {})
{
    std::vector<float> out ((size_t) (seconds * kSr)), other (out.size()), side ((size_t) kBlock);
    static double scTime = 0.0;
    for (size_t pos = 0; pos < out.size(); pos += kBlock)
    {
        const int n = (int) std::min<size_t> (kBlock, out.size() - pos);
        float* ch[2] = { out.data() + pos, other.data() + pos };
        if (sc) for (int i = 0; i < n; ++i) { side[(size_t) i] = sc (scTime); scTime += 1.0 / kSr; }
        e.setParams (p);
        e.process (ch, right != nullptr ? 2 : 1, n, sc ? side.data() : nullptr);
    }
    if (right != nullptr) *right = other;
    return out;
}

static void start (Engine& e, const Params& p)
{
    e.setParams (p);
    e.prepare (kSr, kBlock);
}

static std::vector<float> renderNote (const Params& p, int note, double seconds, double skip = 0.25, float vel = 1.0f)
{
    Engine e;
    start (e, p);
    e.noteOn (note, vel);
    auto v = render (e, p, seconds + skip);
    return std::vector<float> (v.begin() + (long) (skip * kSr), v.end());
}

static double hz (double note) { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }
static double dB (double g) { return 20.0 * std::log10 (std::max (1.0e-12, g)); }

static double peak (const std::vector<float>& v)
{
    double m = 0.0;
    for (float s : v) m = std::max (m, (double) std::fabs (s));
    return m;
}
static double rms (const std::vector<float>& v, size_t from = 0, size_t to = ~(size_t) 0)
{
    to = std::min (to, v.size());
    double s = 0.0;
    for (size_t i = from; i < to; ++i) s += (double) v[i] * v[i];
    return std::sqrt (s / (double) std::max<size_t> (1, to - from));
}
static double maxStep (const std::vector<float>& v, size_t from = 1)
{
    double m = 0.0;
    for (size_t i = std::max<size_t> (from, 1); i < v.size(); ++i) m = std::max (m, (double) std::fabs (v[i] - v[i - 1]));
    return m;
}
static bool finite (const std::vector<float>& v)
{
    for (float x : v) if (! std::isfinite (x)) return false;
    return true;
}
static double difference (const std::vector<float>& a, const std::vector<float>& b)
{
    double d = 0.0;
    const size_t n = std::min (a.size(), b.size());
    for (size_t i = 0; i < n; ++i) d += (double) (a[i] - b[i]) * (a[i] - b[i]);
    return std::sqrt (d / (double) std::max<size_t> (1, n));
}

// The amplitude of the sine at frequency f in v (Hann window).
static double component (const std::vector<float>& v, double f)
{
    double re = 0.0, im = 0.0, wsum = 0.0;
    const double n = (double) v.size();
    for (size_t i = 0; i < v.size(); ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * kPi * (double) i / n);
        const double a = 2.0 * kPi * f * (double) i / kSr;
        re += w * v[i] * std::cos (a);
        im += w * v[i] * std::sin (a);
        wsum += w;
    }
    return 2.0 * std::sqrt (re * re + im * im) / wsum;
}

static void fft (std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -2.0 * kPi / (double) len;
        const std::complex<double> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w (1.0);
            for (size_t k = 0; k < len / 2; ++k)
            {
                auto u = a[i + k], t = a[i + k + len / 2] * w;
                a[i + k] = u + t;
                a[i + k + len / 2] = u - t;
                w *= wl;
            }
        }
    }
}

// Power NOT near a harmonic of f0 (aliasing and noise), relative to the power near the harmonics, in dB (20 Hz..20 kHz).
// (COMPLICATOR's measurement.)
static double aliasDb (const std::vector<float>& v, double f0)
{
    const size_t n = 32768;
    std::vector<std::complex<double>> a (n);
    for (size_t i = 0; i < n; ++i)
    {
        const double x = 2.0 * kPi * (double) i / (double) n;
        const double w = 0.35875 - 0.48829 * std::cos (x) + 0.14128 * std::cos (2.0 * x) - 0.01168 * std::cos (3.0 * x);
        a[i] = v[i] * w;
    }
    fft (a);
    double harm = 0.0, rest = 0.0;
    const double binHz = kSr / (double) n;
    for (size_t k = 1; k < n / 2; ++k)
    {
        const double f = (double) k * binHz;
        if (f < 20.0 || f > 20000.0) continue;
        const double pw = std::norm (a[k]);
        const double h = f / f0;
        const double dist = std::fabs (h - std::round (h)) * f0 / binHz;
        if (std::round (h) >= 1.0 && dist <= 6.0) harm += pw; else rest += pw;
    }
    return 10.0 * std::log10 ((rest + 1.0e-30) / (harm + 1.0e-30));
}

// The note (semitones above 'note', whole) the loudest sine in v is at, searching offsets -24..+48.
static int strongestAt (const std::vector<float>& v, int note, double* amp = nullptr)
{
    int best = -999;
    double bestA = 0.0;
    for (int s = -24; s <= 48; ++s)
    {
        const double a = component (v, hz (note + s));
        if (a > bestA) { bestA = a; best = s; }
    }
    if (amp != nullptr) *amp = bestA;
    return best;
}

// ------------------------------------------------------------------------------------------------ the oscillator

static void testRampIsCore()
{
    // Ramp is Core's ramp with the unused parts left out: sample for sample the same.
    std::mt19937 g (3u);
    std::uniform_real_distribution<double> u (0.0, 0.45);
    Core core;
    Ramp ramp;
    core.setPhase (0.3);
    ramp.setPhase (0.3);
    double inc = 0.01, worst = 0.0;
    for (int i = 0; i < 400000; ++i)
    {
        if (i % 97 == 0) inc = i % 3 == 0 ? u (g) : u (g) * 0.02;
        if (i % 5001 == 0) inc = 0.0;
        CoreOut c;
        core.process (inc, 0.5f, -1.0f, c, UseSaw);
        const float r = ramp.next (inc);
        if (i > 4) worst = std::max (worst, (double) std::fabs (c.saw - r));
    }
    CHECK (worst < 1.0e-6, "Ramp differs from Core's ramp by %g", worst);
}

// ------------------------------------------------------------------------------------------------ offsets, detune, tuning

// The four oscillators one at a time, through the Arpeggiator profile.
static std::vector<float> oneOsc (Params p, int osc, int note, double seconds = 0.4)
{
    p.profile = ProfArpeggiator;
    p.scan = (float) osc * 0.25f + 0.125f;
    return renderNote (p, note, seconds);
}

static void testOffsets()
{
    // The manual's table, step by step: what oscillators 2, 3 and 4 play above oscillator 1.
    static const char* const rows[kNumOffsets] = {
        "RRR", "RR8", "RR5", "RR4", "R84", "R54", "584", "R8R", "R5R", "R4R",
        "84R", "54R", "845", "8RR", "5RR", "4RR", "4R8", "4R5", "458" };
    auto semis = [] (char c) { return c == 'R' ? 0 : (c == '8' ? 12 : (c == '5' ? 7 : -5)); };
    int wrong = 0;
    for (int step = 0; step < kNumOffsets; ++step)
    {
        Params p = bare();
        p.offset = step;
        for (int o = 0; o < kNumOsc; ++o)
        {
            const int want = o == 0 ? 0 : semis (rows[step][o - 1]);
            double a = 0.0;
            const auto v = oneOsc (p, o, 57);
            const int got = strongestAt (v, 57, &a);
            const bool ok = got == want && std::fabs (a / kOne - 1.0) < 0.06;
            if (! ok && ++wrong < 6) std::printf ("  step %d, oscillator %d: %+d semitones at %.2f (want %+d)\n", step, o + 1, got, a / kOne, want);
        }
    }
    CHECK (wrong == 0, "%d of the 76 oscillator pitches along the offset are wrong", wrong);

    // Global Detune scales the intervals smoothly from nothing to full
    for (float g : { 0.0f, 0.5f, 1.0f })
    {
        Params p = bare();
        p.offset = 6;                    // 5th, octave, 4th down
        p.globalDetune = g;
        Engine e;
        start (e, p);
        e.noteOn (60, 1.0f);
        render (e, p, 0.2);
        CHECK (std::fabs (e.shownPitch (0) - 60.0f) < 0.01f && std::fabs (e.shownPitch (1) - (60.0f + 7.0f * g)) < 0.01f
               && std::fabs (e.shownPitch (2) - (60.0f + 12.0f * g)) < 0.01f && std::fabs (e.shownPitch (3) - (60.0f - 5.0f * g)) < 0.01f,
               "Global Detune %.0f%%: %.2f %.2f %.2f %.2f", g * 100.0f, e.shownPitch (0), e.shownPitch (1), e.shownPitch (2), e.shownPitch (3));
        const double a = component (oneOsc (p, 2, 57, 1.0), hz (57 + 12.0 * g));
        CHECK (std::fabs (a / kOne - 1.0) < 0.06, "Global Detune %.0f%% is heard (%.2f)", g * 100.0f, a / kOne);
    }

    // Detune 2, 3, 4: cents on those oscillators only
    Params p = bare();
    p.detune[0] = 100.0f; p.detune[1] = -50.0f; p.detune[2] = 25.0f;
    const double cents[kNumOsc] = { 0.0, 100.0, -50.0, 25.0 };
    for (int o = 0; o < kNumOsc; ++o)
    {
        const double a = component (oneOsc (p, o, 69, 1.0), 440.0 * std::pow (2.0, cents[o] / 1200.0));
        CHECK (std::fabs (a / kOne - 1.0) < 0.05, "Detune of oscillator %d: %+.0f cents (%.2f)", o + 1, cents[o], a / kOne);
    }
    // Coarse, Fine and pitch bend move all four
    p = bare();
    p.coarse = 7.0f; p.fine = 0.5f;
    for (int o = 0; o < kNumOsc; ++o)
    {
        Params q = p;
        q.profile = ProfArpeggiator; q.scan = (float) o * 0.25f + 0.125f;
        Engine e;
        start (e, q);
        e.pitchBend (2.0f);
        e.noteOn (50, 1.0f);
        auto v = render (e, q, 0.9);
        v.erase (v.begin(), v.begin() + 12000);
        const double a = component (v, hz (50 + 9.5));
        CHECK (std::fabs (a / kOne - 1.0) < 0.05, "Coarse + Fine + bend on oscillator %d (%.2f)", o + 1, a / kOne);
    }
}

static void testPitchRules()
{
    using namespace pitch;
    CHECK (quantize (3.4f, SnapOff, 0, 0, 60) == 3.4f, "no snap, no scale: smooth");
    CHECK (quantize (3.4f, SnapSemitones, 0, 0, 60) == 3.0f, "semitones");
    CHECK (quantize (9.0f, SnapSteps, 0, 0, 60) == 7.0f, "steps");
    // every scale and key: the result is a note of the scale (or an octave of the played note)
    int wrong = 0;
    for (int s = 1; s <= scales::kNumScales; ++s)
        for (int key = 0; key < 12; ++key)
            for (float c = -48.0f; c <= 48.0f; c += 2.7f)
            {
                const int o = (int) quantize (c, SnapSemitones, s, key, 60);
                const int mask = scales::maskFor (s);
                if (! (wrap12 (o) == 0 || ((mask >> wrap12 (60 + o - key)) & 1))) ++wrong;
            }
    CHECK (wrong == 0, "%d quantised offsets outside the scale", wrong);
    CHECK (scales::kNumScales == 28, "28 scales");

    // In the engine: Pitch Snap and Scale act on Coarse only
    Params p = bare();
    p.coarse = 6.4f; p.snap = SnapSteps;
    Engine e;
    start (e, p);
    e.noteOn (60, 1.0f);
    render (e, p, 0.3);
    CHECK (std::fabs (e.playedCoarse() - 7.0f) < 0.001f && std::fabs (e.shownPitch (0) - 67.0f) < 0.001f, "Steps: Coarse 6.4 plays +7 (%.2f)", e.playedCoarse());
}

// ------------------------------------------------------------------------------------------------ mix profiles

static void testMixProfiles()
{
    // The oscillators fully on at each point of each profile, from the manual's pictures. (Smart Pairs: where the
    // manual's text and picture disagree, the picture.)
    struct Point { int profile; double at; const char* on; };
    static const Point points[] = {
        { ProfCascade, 0.0, "1234" }, { ProfCascade, 0.2, "1" }, { ProfCascade, 0.4, "2" }, { ProfCascade, 0.6, "3" }, { ProfCascade, 0.8, "4" }, { ProfCascade, 1.0, "" },
        { ProfBasicVca, 0.0, "" }, { ProfBasicVca, 1.0, "1234" },
        { ProfArpeggiator, 0.0, "1" }, { ProfArpeggiator, 0.3, "2" }, { ProfArpeggiator, 0.6, "3" }, { ProfArpeggiator, 0.8, "4" }, { ProfArpeggiator, 1.0, "4" },
        { ProfSubtraction, 0.0, "1234" }, { ProfSubtraction, 0.25, "123" }, { ProfSubtraction, 0.5, "12" }, { ProfSubtraction, 0.75, "1" }, { ProfSubtraction, 1.0, "" },
        { ProfOddsEvens, 0.0, "13" }, { ProfOddsEvens, 0.5, "1234" }, { ProfOddsEvens, 1.0, "24" },
        { ProfSmartPairs, 0.0, "" }, { ProfSmartPairs, 1.0 / 6, "14" }, { ProfSmartPairs, 2.0 / 6, "13" }, { ProfSmartPairs, 0.5, "1234" },
        { ProfSmartPairs, 4.0 / 6, "24" }, { ProfSmartPairs, 5.0 / 6, "23" }, { ProfSmartPairs, 1.0, "" },
        { ProfConstantRoot, 0.0, "12" }, { ProfConstantRoot, 1.0 / 3, "13" }, { ProfConstantRoot, 2.0 / 3, "14" }, { ProfConstantRoot, 1.0, "12" } };
    int wrong = 0;
    for (const auto& pt : points)
    {
        // heard: the four told apart by their Detune knobs, each measured in the output
        Params p = bare();
        p.detune[0] = -100.0f; p.detune[1] = 60.0f; p.detune[2] = 100.0f;
        p.profile = pt.profile;
        p.scan = (float) pt.at;
        const auto v = renderNote (p, 57, 1.5);
        const double semis[kNumOsc] = { 0.0, -1.0, 0.6, 1.0 };
        for (int o = 0; o < kNumOsc; ++o)
        {
            const bool on = std::string (pt.on).find ((char) ('1' + o)) != std::string::npos;
            const double a = component (v, hz (57 + semis[o])) / kOne;
            const bool ok = on ? std::fabs (a - 1.0) < 0.07 : a < 0.02;
            if (! ok && ++wrong < 8) std::printf ("  profile %d at %.3f: oscillator %d at %.2f, should be %s\n", pt.profile, pt.at, o + 1, a, on ? "on" : "off");
        }
    }
    CHECK (wrong == 0, "%d wrong oscillator levels at the %d points of the seven profiles", wrong, (int) (sizeof (points) / sizeof (points[0])));

    // Between two points: equal power (the squares add to 1), so a crossfade keeps its loudness
    float l[kNumOsc];
    tables::mixLevels (ProfCascade, 0.3f, l);
    CHECK (std::fabs (l[0] * l[0] + l[1] * l[1] - 1.0f) < 1.0e-4f && l[2] == 0.0f && l[3] == 0.0f, "Cascade 30%%: %.3f %.3f %.3f %.3f", l[0], l[1], l[2], l[3]);
    tables::mixLevels (ProfBasicVca, 0.25f, l);
    CHECK (l[0] == 0.25f && l[3] == 0.25f, "Basic VCA is a straight fade (%.3f)", l[0]);
    // every profile is continuous along the whole scan (the Arpeggiator switches; the engine smooths it)
    for (int pr = 0; pr < kNumProfiles; ++pr)
    {
        if (pr == ProfArpeggiator) continue;
        float before[kNumOsc], worst = 0.0f;
        tables::mixLevels (pr, 0.0f, before);
        for (int i = 1; i <= 2000; ++i)
        {
            tables::mixLevels (pr, (float) i / 2000.0f, l);
            for (int o = 0; o < kNumOsc; ++o) { worst = std::max (worst, std::fabs (l[o] - before[o])); before[o] = l[o]; }
        }
        CHECK (worst < 0.02f, "profile %d has a jump of %.3f", pr, worst);
    }
}

// ------------------------------------------------------------------------------------------------ sub modes and PWM

static void testSubModes()
{
    for (int mode = SubRamp; mode <= SubPwm; ++mode)
    {
        Params p = bare();
        p.profile = ProfArpeggiator; p.scan = 0.1f;      // oscillator 1 alone
        p.subMode = mode;
        p.pwmDepth = 0.0f;
        const auto v = renderNote (p, 69, 0.5);
        const double low = component (v, 220.0) / kOne, at = component (v, 440.0) / kOne;
        {
            Engine e;
            start (e, p);
            e.noteOn (69, 1.0f);
            render (e, p, 0.1);
            const float want = mode == SubRamp ? 69.0f : 57.0f;
            CHECK (std::fabs (e.shownPitch (0) - want) < 0.01f, "sub mode %d: the read-out shows the note heard (%.1f)", mode, e.shownPitch (0));
        }
        if (mode == SubRamp) CHECK (std::fabs (at - 1.0) < 0.05 && low < 0.01, "Ramp: at the note (%.2f, %.2f below)", at, low);
        if (mode == SubSaw)  CHECK (std::fabs (low - 1.0) < 0.05, "Falling saw: an octave down (%.2f)", low);
        if (mode >= SubSquare) CHECK (std::fabs (low - 2.0) < 0.1 && at < 0.02, "Square: an octave down, no even harmonics (%.2f, %.3f)", low, at);
        // which way it slopes: count samples going up and going down
        int up = 0, down = 0;
        for (size_t i = 1; i < v.size(); ++i) { if (v[i] > v[i - 1]) ++up; else ++down; }
        if (mode == SubRamp) CHECK (up > 3 * down, "Ramp rises (%d up, %d down)", up, down);
        if (mode == SubSaw)  CHECK (down > 3 * up, "Falling saw falls (%d down, %d up)", down, up);
    }
    // the automatic PWM: the width swings 15%..85% at the default depth, 0.7 times a second
    Params p = bare();
    p.subMode = SubPwm;
    Engine e;
    start (e, p);
    e.noteOn (60, 1.0f);
    float lo = 1.0f, hi = 0.0f;
    int crossings = 0;
    bool above = true;
    std::vector<float> buf (64);
    float* ch[1] = { buf.data() };
    for (int b = 0; b < (int) (10.0 * kSr / 64); ++b)
    {
        e.setParams (p);
        e.process (ch, 1, 64);
        const float d = e.shownDuty();
        lo = std::min (lo, d); hi = std::max (hi, d);
        if (above && d < 0.45f) above = false;
        if (! above && d > 0.55f) { above = true; ++crossings; }
    }
    CHECK (std::fabs (lo - 0.15f) < 0.01f && std::fabs (hi - 0.85f) < 0.01f, "auto PWM width %.2f .. %.2f", lo, hi);
    CHECK (crossings >= 6 && crossings <= 8, "auto PWM 0.7 Hz: %d swings in 10 s", crossings);

    // the PWM input widens the square, and does nothing to a ramp
    for (int mode : { (int) SubRamp, (int) SubSaw, (int) SubSquare, (int) SubPwm })
    {
        Params q = bare();
        q.profile = ProfArpeggiator; q.scan = 0.1f;
        q.subMode = mode; q.pwmDepth = 0.0f;
        Params w = q;
        w.pwmFrom = PatVelocity; w.pwmAmount = 0.5f;
        const double d = difference (renderNote (q, 60, 0.3), renderNote (w, 60, 0.3));
        if (mode < SubSquare) CHECK (d < 1.0e-6, "PWM does nothing in sub mode %d (%g)", mode, d);
        else CHECK (d > 0.02, "PWM changes the pulse in sub mode %d (%g)", mode, d);
    }
}

// ------------------------------------------------------------------------------------------------ FM, CTRL, patch bay

static void testFmAndCtrl()
{
    // FM from the mod wheel at full: linear adds (knob^2 x 5) times the frequency; exponential knob^2 x 5 octaves
    for (int type : { (int) FmLinear, (int) FmExponential })
    {
        Params p = bare();
        p.fmFrom = PatModWheel; p.fmType = type; p.fmDepth = 0.4f;
        p.profile = ProfArpeggiator; p.scan = 0.1f;
        Engine e;
        e.modWheel (1.0f);
        start (e, p);
        e.noteOn (57, 1.0f);
        auto v = render (e, p, 0.8);
        v.erase (v.begin(), v.begin() + 9600);
        const double f = type == FmLinear ? 220.0 * (1.0 + 0.16 * 5.0) : 220.0 * std::pow (2.0, 0.16 * 5.0);
        const double a = component (v, f) / kOne;
        CHECK (std::fabs (a - 1.0) < 0.05, "%s FM: expected %.1f Hz (%.2f)", type == FmLinear ? "linear" : "exponential", f, a);
    }
    // linear FM stops at 0 Hz instead of turning round
    {
        Params p = bare();
        p.fmFrom = PatModWheel; p.fmDepth = 1.0f;
        p.pwmFrom = PatOff;
        Engine e;
        start (e, p);
        e.noteOn (57, 1.0f);
        p.fmFrom = PatSidechain;
        auto v = render (e, p, 0.5, nullptr, [] (double) { return -1.0f; });
        v.erase (v.begin(), v.begin() + 12000);
        CHECK (rms (v) < 0.01, "a steady -1 on linear FM stops the oscillators (%g)", rms (v));
    }
    // every source reaches every input
    for (int from = PatSource; from < kNumPatch; ++from)
    {
        for (int input = 0; input < 3; ++input)
        {
            Params p = bare();
            p.ampMode = AmpEnv;
            p.subMode = SubSquare;
            p.srcRatio = 5;
            p.detune[0] = 7.0f;
            Params q = p;
            if (input == 0) { q.fmFrom = from; q.fmDepth = 0.3f; }
            if (input == 1) { q.pwmFrom = from; q.pwmAmount = 0.7f; }
            if (input == 2) { q.ctrlFrom = from; q.ctrlAmount = 0.8f; }
            auto play = [&] (const Params& s)
            {
                Engine e;
                e.modWheel (0.7f);
                e.aftertouch (0.7f);
                start (e, s);
                e.noteOn (50, 0.8f);
                return render (e, s, 0.5, nullptr, [] (double t) { return 0.6f * (float) std::sin (2.0 * kPi * 173.0 * t); });
            };
            const double d = difference (play (p), play (q));
            CHECK (d > 0.002, "source %d into input %d changes nothing (%g)", from, input, d);
        }
    }
    // CTRL: what it moves, and how far. A one-way source at 100% covers the whole travel.
    auto ctrl = [] (int to, float amount, float wheel, Params p)
    {
        auto e = std::make_unique<Engine>();
        p.ctrlFrom = PatModWheel; p.ctrlTo = to; p.ctrlAmount = amount;
        e->modWheel (wheel);
        start (*e, p);
        e->noteOn (60, 1.0f);
        render (*e, p, 0.3);
        return e;
    };
    {
        Params p = bare();
        CHECK (std::fabs (ctrl (CtrlScan, 1.0f, 1.0f, p)->shownScan() - 1.0f) < 0.001f, "CTRL full: Mix Scan at the right end");
        CHECK (std::fabs (ctrl (CtrlScan, 1.0f, 0.5f, p)->shownScan() - 0.5f) < 0.005f, "CTRL half: Mix Scan in the middle");
        p.scan = 0.8f;
        CHECK (std::fabs (ctrl (CtrlScan, -1.0f, 0.5f, p)->shownScan() - 0.3f) < 0.005f, "a negative amount moves it back");
        p.scan = 0.0f;
        CHECK (ctrl (CtrlOffset, 1.0f, 1.0f, p)->shownOffset() == 18, "CTRL full: offset step 18");
        CHECK (ctrl (CtrlOffset, 1.0f, 0.5f, p)->shownOffset() == 9, "CTRL half: offset step 9");
        p.globalDetune = 0.0f;
        CHECK (std::fabs (ctrl (CtrlGlobal, 1.0f, 0.25f, p)->shownGlobal() - 0.25f) < 0.005f, "CTRL moves Global Detune");
        p.diatonic = true;
        CHECK (ctrl (CtrlDegree, 1.0f, 0.0f, p)->shownDegree() == 0, "CTRL at 0: the chord's own degree");
        CHECK (ctrl (CtrlDegree, 1.0f, 4.0f / 6.0f, p)->shownDegree() == 4, "CTRL moves the chord degree");
    }
    // a two-way source (the LFO) at 100% covers the whole travel from the middle
    {
        Params p = bare();
        p.scan = 0.5f; p.ctrlFrom = PatLfo; p.ctrlAmount = 1.0f; p.lfoRate = 2.0f;
        Engine e;
        start (e, p);
        e.noteOn (60, 1.0f);
        float lo = 1.0f, hi = 0.0f;
        std::vector<float> buf (64);
        float* ch[1] = { buf.data() };
        for (int b = 0; b < 1500; ++b) { e.setParams (p); e.process (ch, 1, 64); lo = std::min (lo, e.shownScan()); hi = std::max (hi, e.shownScan()); }
        CHECK (lo < 0.01f && hi > 0.99f, "LFO into CTRL sweeps %.2f .. %.2f", lo, hi);
    }
}

// ------------------------------------------------------------------------------------------------ diatonic

static std::string spell (const int* v, int base)
{
    std::string s;
    for (int i = 0; i < 4; ++i) s += (i ? " " : "") + std::to_string (v[i] - base);
    return s;
}

static void testDiatonic()
{
    using tables::diatonicChord;
    auto is = [] (const tables::Chord& c, int base, int a, int b, int d, int e, const char* what)
    {
        const bool ok = c.pitch[0] == base + a && c.pitch[1] == base + b && c.pitch[2] == base + d && c.pitch[3] == base + e;
        CHECK (ok, "%s: %s, expected %d %d %d %d", what, spell (c.pitch, base).c_str(), a, b, d, e);
    };
    // the manual's four voicings of a major seventh (page 23)
    is (diatonicChord (60, ChordMajor, 0, 0, VoiceClose, 0, 0), 60, 0, 4, 7, 11, "Cmaj7 close");
    is (diatonicChord (60, ChordMajor, 0, 0, VoiceDrop2, 0, 0), 60, 0, 7, 11, 16, "Cmaj7 drop 2");
    is (diatonicChord (60, ChordMajor, 0, 0, VoiceDrop3, 0, 0), 60, 0, 11, 16, 19, "Cmaj7 drop 3");
    is (diatonicChord (60, ChordMajor, 0, 0, VoiceOpen, 0, 0), 60, 0, 7, 16, 23, "Cmaj7 open");
    // C major, key by key: maj7 m7 m7 maj7 7 m7 m7b5
    const int notes[7] = { 60, 62, 64, 65, 67, 69, 71 };
    const int major[7][3] = { { 4, 7, 11 }, { 3, 7, 10 }, { 3, 7, 10 }, { 4, 7, 11 }, { 4, 7, 10 }, { 3, 7, 10 }, { 3, 6, 10 } };
    for (int d = 0; d < 7; ++d)
        is (diatonicChord (notes[d], ChordMajor, 0, 0, VoiceClose, 0, 0), notes[d], 0, major[d][0], major[d][1], major[d][2], "C major scale");
    // A minor: m7 m7b5 maj7 m7 m7 maj7 7
    const int mnotes[7] = { 57, 59, 60, 62, 64, 65, 67 };
    const int minor[7][3] = { { 3, 7, 10 }, { 3, 6, 10 }, { 4, 7, 11 }, { 3, 7, 10 }, { 3, 7, 10 }, { 4, 7, 11 }, { 4, 7, 10 } };
    for (int d = 0; d < 7; ++d)
        is (diatonicChord (mnotes[d], ChordMinor, 0, 0, VoiceClose, 0, 9), mnotes[d], 0, minor[d][0], minor[d][1], minor[d][2], "A minor scale");
    // a fixed degree puts that degree's chord on whatever key is played
    is (diatonicChord (66, ChordMajor, 5, 0, VoiceClose, 0, 0), 66, 0, 4, 7, 10, "degree V on F sharp");
    // outside the key: a borrowed seventh chord on that very note
    for (int pc : { 1, 3, 6, 8, 10 })
    {
        const auto c = diatonicChord (60 + pc, ChordMajor, 0, 0, VoiceClose, 0, 0);
        CHECK (c.pitch[0] == 60 + pc && c.degree == -1 && c.pitch[1] - c.pitch[0] >= 3 && c.pitch[1] - c.pitch[0] <= 4
               && c.pitch[3] - c.pitch[0] >= 9 && c.pitch[3] - c.pitch[0] <= 11, "borrowed chord on %d: %s", pc, spell (c.pitch, 60 + pc).c_str());
    }
    // Key + Scale: every other note of the chosen scale; a key outside it moves into it
    is (diatonicChord (62, ChordKeyScale, 0, 0, VoiceClose, 2, 2), 62, 0, 3, 7, 10, "D Dorian, D");
    is (diatonicChord (63, ChordKeyScale, 0, 0, VoiceClose, 1, 0), 62, 0, 3, 7, 10, "Eb in C major moves to D");
    is (diatonicChord (60, ChordKeyScale, 0, 0, VoiceClose, 17, 0), 60, 0, 4, 9, 14, "C major pentatonic");
    is (diatonicChord (60, ChordKeyScale, 0, 0, VoiceClose, 0, 0), 60, 0, 4, 7, 11, "no scale chosen: major");
    is (diatonicChord (60, ChordKeyScale, 0, 0, VoiceClose, 28, 0), 60, 0, 4, 7, 11, "chromatic: major");
    // every scale, key, note, degree, CTRL shift and voicing gives four sensible notes
    int bad = 0;
    for (int cs = 0; cs < 3; ++cs)
        for (int sc = 0; sc <= scales::kNumScales; ++sc)
            for (int key = 0; key < 12; ++key)
                for (int note = 36; note < 48; ++note)
                    for (int deg = 0; deg <= 7; ++deg)
                        for (int shift : { -6, 0, 3 })
                        {
                            const auto c = diatonicChord (note, cs, deg, shift, (deg + note) % 4, sc, key);
                            bool ok = std::abs (c.root - note) <= 3 && c.pitch[0] == c.root;
                            for (int k = 1; k < 4; ++k) ok = ok && c.pitch[k] > c.pitch[k - 1] && c.pitch[k] - c.root <= 40;
                            if (! ok) ++bad;
                        }
    CHECK (bad == 0, "%d chords are not four rising notes from the root", bad);

    // in the engine: one key plays the whole chord, heard; the offset is out of the way
    Params p = bare();
    p.diatonic = true; p.offset = 6; p.voicing = VoiceDrop2;
    Engine e;
    start (e, p);
    e.noteOn (62, 1.0f);
    auto v = render (e, p, 0.6);
    v.erase (v.begin(), v.begin() + 9600);
    for (int semis : { 0, 7, 10, 15 })
        CHECK (component (v, hz (62 + semis)) > 0.8 * kOne, "Dm7 drop 2 has %+d", semis);
    // changing the key menu while held moves the chord
    p.key = 2;                           // D major
    render (e, p, 0.1);
    CHECK (std::fabs (e.shownPitch (3) - (62.0f + 16.0f)) < 0.01f, "in D major the same key is Dmaj7 (%.1f)", e.shownPitch (3));
}

// ------------------------------------------------------------------------------------------------ chord notes

static bool playing (const Engine& e, int a, int b, int c, int d)
{
    const int want[4] = { a, b, c, d };
    for (int o = 0; o < 4; ++o) if (std::fabs (e.shownPitch (o) - (float) want[o]) > 0.01f) return false;
    return true;
}
static std::string pitches (const Engine& e)
{
    std::string s;
    for (int o = 0; o < 4; ++o) s += std::to_string ((int) std::lround (e.shownPitch (o))) + " ";
    return s;
}
static std::string levels (const Engine& e)
{
    std::string s;
    for (int o = 0; o < 4; ++o) s += std::to_string (e.shownLevel (o)).substr (0, 4) + " ";
    return s;
}

static void testChordNotes()
{
    Params p = bare();
    p.ampMode = AmpEnv;
    p.notes = NotesChord;
    p.envAttack = 0.1f; p.envSustain = 1.0f; p.envRelease = 0.6f;
    auto fresh = [&] (std::initializer_list<int> keys)
    {
        auto e = std::make_unique<Engine>();
        start (*e, p);
        for (int k : keys) e->noteOn (k, 0.8f);
        render (*e, p, 0.2);
        return e;
    };
    // one key per oscillator, lowest first, in whatever order they arrive
    auto e = fresh ({ 67, 60, 71, 64 });
    CHECK (playing (*e, 60, 64, 67, 71), "four keys: %s", pitches (*e).c_str());
    CHECK (e->runningVoices() == 1, "a chord is one voice (%d)", e->runningVoices());
    CHECK (playing (*fresh ({ 64 }), 64, 64, 64, 64), "one key: all four on it");
    CHECK (playing (*fresh ({ 64, 60 }), 60, 64, 60, 60), "two keys: the spares double the lowest");
    CHECK (playing (*fresh ({ 60, 64, 67 }), 60, 64, 67, 60), "three keys: the spare doubles the lowest");
    CHECK (playing (*fresh ({ 48, 60, 64, 67, 71, 74 }), 48, 67, 71, 74), "six keys: the lowest and the three highest");
    // heard: four separate pitches
    {
        Engine h;
        start (h, p);
        for (int k : { 57, 60, 64, 67 }) h.noteOn (k, 1.0f);
        auto v = render (h, p, 0.8);
        v.erase (v.begin(), v.begin() + 9600);
        for (int k : { 57, 60, 64, 67 }) CHECK (component (v, hz (k)) > 0.6 * kOne, "chord note %d is heard (%.2f)", k, component (v, hz (k)) / kOne);
    }
    // offsets still apply on top (the manual's Tensions)
    p.offset = 5;      // R 5 4
    CHECK (playing (*fresh ({ 60, 64, 67, 71 }), 60, 64, 74, 66), "chord notes plus offset: %s", pitches (*fresh ({ 60, 64, 67, 71 })).c_str());
    p.offset = 0;

    // one key let go: its oscillator fades with Release, the others stay
    e = fresh ({ 60, 64, 67, 71 });
    e->noteOff (64);
    render (*e, p, 0.06);
    CHECK (e->shownLevel (1) < 0.9f && e->shownLevel (1) > 0.1f, "released key: on its way out (%s)", levels (*e).c_str());
    render (*e, p, 1.5);
    CHECK (e->shownLevel (1) < 0.01f && e->shownLevel (0) > 0.99f && e->shownLevel (2) > 0.99f && e->shownLevel (3) > 0.99f
           && playing (*e, 60, 64, 67, 71), "... then gone, the rest unchanged (%s)", levels (*e).c_str());
    // a key added while others are held joins, with no new attack
    e->noteOn (65, 0.8f);
    render (*e, p, 0.1);
    CHECK (playing (*e, 60, 65, 67, 71) && e->shownLevel (1) > 0.99f && e->runningVoices() == 1, "added key joins: %s / %s", pitches (*e).c_str(), levels (*e).c_str());
    // all let go: the chord rings out as it is
    e->noteOff (60); e->noteOff (65); e->noteOff (67); e->noteOff (71);
    auto tail = render (*e, p, 0.2);
    CHECK (playing (*e, 60, 65, 67, 71) && e->shownLevel (0) > 0.99f && rms (tail, 0, 2400) > 0.02, "ring-out keeps its notes: %s", pitches (*e).c_str());
    render (*e, p, 3.0);
    CHECK (e->runningVoices() == 0, "and ends (%d running)", e->runningVoices());

    // a legato change that overlaps: the new chord takes over
    e = fresh ({ 48, 52, 55, 59 });
    for (int k : { 53, 57, 60, 64 }) e->noteOn (k, 0.8f);
    for (int k : { 48, 52, 55, 59 }) e->noteOff (k);
    render (*e, p, 0.1);
    CHECK (playing (*e, 53, 57, 60, 64) && e->shownLevel (0) > 0.99f && e->shownLevel (3) > 0.99f, "overlapping change: %s / %s", pitches (*e).c_str(), levels (*e).c_str());

    // chords overlap up to the Voices setting; Mono keeps one
    for (int voices : { 0, 3 })
    {
        Params q = p;
        q.voices = voices;
        q.envRelease = 0.9f;
        Engine h;
        start (h, q);
        for (int c = 0; c < 6; ++c)
        {
            for (int k : { 0, 4, 7, 11 }) h.noteOn (48 + c + k, 0.8f);
            render (h, q, 0.2);
            for (int k : { 0, 4, 7, 11 }) h.noteOff (48 + c + k);
        }
        render (h, q, 0.05);
        CHECK (h.runningVoices() == voices + 1, "six chords, Voices %d: %d running", voices + 1, h.runningVoices());
    }
    // Diatonic overrides the Notes switch: two keys are two chords
    {
        Params q = p;
        q.diatonic = true;
        Engine h;
        start (h, q);
        h.noteOn (60, 0.8f); h.noteOn (67, 0.8f);
        render (h, q, 0.1);
        CHECK (h.runningVoices() == 2, "diatonic: each key its own voice (%d)", h.runningVoices());
    }
}

// ------------------------------------------------------------------------------------------------ voices, notes

static void testVoices()
{
    Params p = bare();
    p.ampMode = AmpEnv;
    for (int voices : { 1, 3, 7 })
    {
        p.voices = voices;
        Engine e;
        start (e, p);
        for (int k = 0; k < 12; ++k) { e.noteOn (40 + 3 * k, 0.8f); render (e, p, 0.03); }
        CHECK (e.runningVoices() == voices + 1, "%d voices asked, %d running", voices + 1, e.runningVoices());
    }
    // Mono: last note wins, letting go returns to the held one
    p.voices = 0;
    Engine e;
    start (e, p);
    e.noteOn (60, 0.8f);
    render (e, p, 0.1);
    e.noteOn (67, 0.8f);
    render (e, p, 0.1);
    CHECK (std::fabs (e.shownPitch (0) - 67.0f) < 0.01f, "mono: the new note (%.1f)", e.shownPitch (0));
    e.noteOff (67);
    render (e, p, 0.1);
    CHECK (std::fabs (e.shownPitch (0) - 60.0f) < 0.01f && e.runningVoices() == 1, "mono: back to the held note (%.1f)", e.shownPitch (0));
    // Glide slides
    p.glide = 0.8f;
    e.noteOn (72, 0.8f);
    render (e, p, 0.1);
    CHECK (e.shownPitch (0) > 61.0f && e.shownPitch (0) < 71.0f, "glide: on the way (%.1f)", e.shownPitch (0));
    // Drone: sounds with no note, at note 48
    {
        Params d = bare();
        Engine h;
        start (h, d);
        auto v = render (h, d, 0.6);
        v.erase (v.begin(), v.begin() + 9600);
        CHECK (component (v, hz (48)) > 1.4 * kOne, "drone with no note plays note 48 (%.2f)", component (v, hz (48)) / kOne);
    }
    // Env: silent with no note; velocity changes the loudness by the Velocity amount
    {
        Params q;
        Engine h;
        start (h, q);
        auto v = render (h, q, 0.3);
        CHECK (peak (v) == 0.0, "env with no note: silent (%g)", peak (v));
        q.velocity = 1.0f;
        const double loud = rms (renderNote (q, 60, 0.5, 0.4, 1.0f)), soft = rms (renderNote (q, 60, 0.5, 0.4, 0.5f));
        CHECK (std::fabs (dB (soft / loud) - dB (0.5)) < 0.3, "velocity 100%%: half velocity is %.1f dB", dB (soft / loud));
        q.velocity = 0.0f;
        const double l2 = rms (renderNote (q, 60, 0.5, 0.4, 1.0f)), s2 = rms (renderNote (q, 60, 0.5, 0.4, 0.2f));
        CHECK (std::fabs (dB (s2 / l2)) < 0.05, "velocity 0%%: same loudness (%.2f dB)", dB (s2 / l2));
    }
}

// Random playing with every note released in the end: nothing may be left sounding.
static void testNoStuckNotes()
{
    std::mt19937 g (11u);
    auto pick = [&g] (int n) { return (int) (g() % (unsigned) n); };
    int stuck = 0;
    for (int run = 0; run < 60; ++run)
    {
        Params p;
        p.notes = run % 3 == 1 ? NotesChord : NotesSuperSaw;
        p.diatonic = run % 3 == 2;
        p.voices = pick (8);
        p.envRelease = 0.3f; p.envAttack = 0.1f;
        Engine e;
        start (e, p);
        std::vector<int> held;
        std::vector<float> buf (64);
        float* ch[1] = { buf.data() };
        for (int step = 0; step < 300; ++step)
        {
            const int what = pick (10);
            if (what < 4) { const int k = 40 + pick (24); held.push_back (k); e.noteOn (k, 0.8f); }
            else if (what < 8 && ! held.empty()) { const int i = pick ((int) held.size()); e.noteOff (held[(size_t) i]); held.erase (held.begin() + i); }
            else if (what == 8 && run % 2 == 0) { if (pick (8) == 0) p.voices = pick (8); if (pick (12) == 0) p.notes = pick (2); if (pick (12) == 0) p.diatonic = ! p.diatonic; }
            e.setParams (p);
            if (pick (3) != 0) e.process (ch, 1, 1 + pick (64));
        }
        for (int k : held) e.noteOff (k);
        const auto tail = render (e, p, 2.0);
        if (e.runningVoices() != 0 || peak (std::vector<float> (tail.end() - 4800, tail.end())) > 1.0e-4)
            ++stuck;
    }
    CHECK (stuck == 0, "%d of 60 random performances left a note sounding", stuck);
}

// ------------------------------------------------------------------------------------------------ aliasing

static void testAliasing()
{
    const char* const names[4] = { "ramp", "falling saw", "square", "PWM" };
    double worst = -200.0;
    for (int mode = 0; mode < 4; ++mode)
    {
        Params p = bare();
        p.subMode = mode;
        p.pwmDepth = 0.0f;
        p.profile = ProfArpeggiator; p.scan = 0.1f;
        for (int q = 0; q < 3; ++q)
        {
            p.quality = q;
            const double note = 100.3;                     // about 2.7 kHz
            p.fine = 0.3f;
            const double a = aliasDb (renderNote (p, 100, 0.75), hz (note) * (mode == 0 ? 1.0 : 0.5));
            std::printf ("aliasing, %s at 2.7 kHz, %dx: %.1f dB\n", names[mode], Engine::factorFor (q), a);
            const double limit = q == 0 ? -35.0 : (q == 1 ? -45.0 : -55.0);
            CHECK (a < limit, "%s at %dx: aliasing %.1f dB (limit %.0f)", names[mode], Engine::factorFor (q), a, limit);
            if (q == 1) worst = std::max (worst, a);
        }
    }
    std::printf ("aliasing at 4x, worst of the four shapes: %.1f dB\n", worst);
}

// ------------------------------------------------------------------------------------------------ first load, levels

static void testDefaults()
{
    Params p;          // exactly the first-load settings
    auto v = renderNote (p, 60, 1.0, 0.0, 100.0f / 127.0f);
    const double r = rms (v, (size_t) (0.3 * kSr), v.size());
    std::printf ("first load, one note C4: %.1f dB RMS, peak %.2f\n", dB (r), peak (v));
    CHECK (r > 0.04 && peak (v) < 0.6, "the first-load sound is clear (rms %.3f, peak %.2f)", r, peak (v));
    CHECK (rms (v, 0, (size_t) (0.1 * kSr)) > 0.03, "and starts at once");
    {
        Engine e;
        start (e, p);
        e.noteOn (48, 0.8f); e.noteOn (55, 0.8f); e.noteOn (60, 0.8f); e.noteOn (64, 0.8f);
        auto w = render (e, p, 3.0);
        std::printf ("first load, four-note chord: peak %.2f\n", peak (w));
        CHECK (peak (w) < 1.0, "a four-note chord stays below full scale (%.2f)", peak (w));
        const float lamp = e.takeOutputPeak();
        CHECK (std::fabs (lamp - peak (w)) < 0.001, "the output lamps see the peak (%.3f)", lamp);
        CHECK (e.takeOutputPeak() == 0.0f, "and start again from zero");
    }
    Params q;
    q.voices = 7;
    q.subMode = SubSquare;
    Engine e;
    start (e, q);
    for (int k = 0; k < 8; ++k) e.noteOn (40 + 7 * k, 1.0f);
    auto w = render (e, q, 1.0);
    std::printf ("8 notes, square sub mode: peak %.2f\n", peak (w));
    CHECK (peak (w) < 3.0, "8 notes: peak %.2f", peak (w));
}

// ------------------------------------------------------------------------------------------------ stereo

static void testSpread()
{
    Params p;
    Engine e;
    start (e, p);
    e.noteOn (57, 0.8f);
    std::vector<float> r;
    auto l = render (e, p, 0.5, &r);
    CHECK (l == r, "Spread 0: left and right are identical");
    p.spread = 1.0f;
    auto l2 = render (e, p, 0.5, &r);
    CHECK (difference (l2, r) > 0.01, "Spread: left and right differ (%g)", difference (l2, r));
    CHECK (std::fabs (dB (rms (l2) / rms (l))) < 2.5 && std::fabs (dB (rms (r) / rms (l))) < 2.5, "about as loud: %.1f, %.1f dB", dB (rms (l2) / rms (l)), dB (rms (r) / rms (l)));
    p.spread = 0.0f;
    render (e, p, 1.5, &r);
    auto l3 = render (e, p, 0.3, &r);
    CHECK (l3 == r, "back to 0: identical again");
    // a mono output ignores Spread
    p.spread = 0.0f;
    const auto a = renderNote (p, 57, 0.3);
    p.spread = 1.0f;
    CHECK (a == renderNote (p, 57, 0.3), "mono output: Spread has no effect");
}

// ------------------------------------------------------------------------------------------------ clicks and automation

// A click is a change that arrives all at once. Two identical engines play; one is changed. The difference between them
// must grow from nothing, not appear whole.
static void checkEases (const char* what, const Params& before, const Params& after, int note, double warm = 0.4)
{
    Engine a, b;
    start (a, before);
    start (b, before);
    a.noteOn (note, 0.8f);
    b.noteOn (note, 0.8f);
    render (a, before, warm);
    render (b, before, warm);
    const auto x = render (a, before, 0.05);
    const auto y = render (b, after, 0.05);
    const int late = (int) std::ceil (a.latencySamples());
    double early = 0.0, whole = 0.0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double d = std::fabs (x[i] - y[i]);
        if ((int) i < late + 12) early = std::max (early, d);       // the first quarter of a millisecond
        whole = std::max (whole, d);
    }
    CHECK (whole > 0.005, "%s: the change is heard (%g)", what, whole);
    CHECK (early < 0.30 * whole, "%s eases in: %.4f in the first moment, %.4f in all", what, early, whole);
}

static void testNoClicks()
{
    // gain-like changes: oscillators at fixed pitches, only their levels or shapes change
    Params base;
    base.envSustain = 1.0f;
    for (int pr = 1; pr < kNumProfiles; ++pr)
    {
        Params a = base, b = base;
        a.profile = ProfCascade; a.scan = 0.2f;
        b.profile = pr; b.scan = pr == ProfBasicVca ? 0.1f : 0.8f;
        checkEases (("changing to profile " + std::to_string (pr)).c_str(), a, b, 45);
    }
    {
        Params a = base, b = base;
        a.scan = 0.0f; b.scan = 1.0f;
        checkEases ("jumping the scan", a, b, 45);
        a.profile = b.profile = ProfArpeggiator; a.scan = 0.1f; b.scan = 0.9f;
        checkEases ("an Arpeggiator step", a, b, 45);
    }
    for (int from = 0; from < 4; ++from)
        for (int to = 0; to < 4; ++to)
        {
            if (from == to) continue;
            Params a = base;
            a.profile = ProfArpeggiator; a.scan = 0.1f; a.pwmRate = 3.0f;
            a.subMode = from;
            Params b = a;
            b.subMode = to;
            // (the square and the PWM differ only in width, which has not moved yet at the start)
            checkEases (("sub mode " + std::to_string (from) + " to " + std::to_string (to)).c_str(), a, b, 45, from + to >= 5 ? 0.55 : 0.4);
        }

    // pitch changes (offset, chord, notes joining) keep every oscillator's phase: no step bigger than a ramp's own
    Params s;
    s.envSustain = 1.0f;
    Engine e;
    start (e, s);
    e.noteOn (48, 0.7f);
    render (e, s, 0.3);
    const auto steady = render (e, s, 1.0);
    std::vector<float> all;
    for (int t = 0; t < 80; ++t)
    {
        s.offset = (t * 7) % kNumOffsets;
        s.globalDetune = (t % 3) * 0.5f;
        if (t % 5 == 0) s.diatonic = ! s.diatonic;
        s.voicing = t % 4;
        s.fmType = (t / 9) % 2;
        s.pwmFrom = (t % 4) == 0 ? PatOff : PatLfo;
        if (t % 7 == 3) s.quality = (t / 7) % 3;
        if (t == 40) s.ampMode = AmpDrone;
        if (t == 50) s.ampMode = AmpEnv;
        if (t == 60) s.voices = 0;
        if (t == 70) s.voices = 5;
        if (t % 11 == 5) s.spread = s.spread > 0 ? 0.0f : 1.0f;
        auto v = render (e, s, 0.05);
        all.insert (all.end(), v.begin(), v.end());
    }
    const double ref = maxStep (steady), sw = maxStep (all);
    std::printf ("switching offsets, chords, quality, Env / Drone while playing: biggest step %.4f (steady %.4f)\n", sw, ref);
    CHECK (sw < 1.5 * ref + 0.002, "switching: biggest step %.4f vs %.4f", sw, ref);

    // Heavy random automation of everything, with a noisy side chain, at several project rates
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        std::mt19937 g (9u + (unsigned) rate);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        auto pick = [&] (int n) { return std::min (n - 1, (int) (u (g) * (float) n)); };
        Params a;
        Engine ea;
        ea.setParams (a);
        ea.prepare (rate, 512);
        double worst = 0.0;
        bool ok = true;
        std::vector<float> left (512), right (512), side (512);
        float* ch[2] = { left.data(), right.data() };
        const int blocks = rate > 100000.0 ? 250 : 500;
        for (int b = 0; b < blocks; ++b)
        {
            auto often = [&] { return u (g) < 0.15f; };
            if (often()) a.coarse = (u (g) - 0.5f) * 96.0f;
            if (often()) a.fine = u (g) * 2.0f - 1.0f;
            if (often()) a.subMode = pick (4);
            for (float& d : a.detune) if (often()) d = u (g) * 200.0f - 100.0f;
            if (often()) a.profile = pick (kNumProfiles);
            if (often()) a.scan = u (g);
            if (often()) a.offset = pick (kNumOffsets);
            if (often()) a.globalDetune = u (g);
            if (u (g) < 0.05f) a.diatonic = ! a.diatonic;
            if (often()) a.chordScale = pick (3);
            if (often()) a.chordDegree = pick (8);
            if (often()) a.voicing = pick (4);
            if (u (g) < 0.05f) a.notes = pick (2);
            if (often()) a.pwmRate = 0.02f + u (g) * 19.0f;
            if (often()) a.pwmDepth = u (g);
            if (often()) a.fmFrom = pick (kNumPatch);
            if (often()) a.fmDepth = u (g);
            if (often()) a.fmType = pick (2);
            if (often()) a.pwmFrom = pick (kNumPatch);
            if (often()) a.pwmAmount = u (g) * 2.0f - 1.0f;
            if (often()) a.ctrlFrom = pick (kNumPatch);
            if (often()) a.ctrlAmount = u (g) * 2.0f - 1.0f;
            if (often()) a.ctrlTo = pick (4);
            if (often()) a.srcRatio = pick (kNumRatios);
            if (often()) a.srcFine = u (g) * 2.0f - 1.0f;
            if (often()) a.srcWave = pick (4);
            if (often()) a.srcKeys = u (g) < 0.7f;
            if (often()) a.lfoRate = 0.02f + u (g) * 29.98f;
            if (often()) a.lfoWave = pick (6);
            if (often()) a.scGain = u (g) * 24.0f;
            if (often()) a.spread = u (g) < 0.3f ? 0.0f : u (g);
            if (often()) a.volume = u (g) * 0.7f;
            if (often()) a.envAttack = u (g) * 0.5f;
            if (often()) a.envRelease = u (g) * 0.6f;
            if (u (g) < 0.03f) a.ampMode = pick (2);
            if (u (g) < 0.05f) a.voices = pick (8);
            if (often()) a.glide = u (g) < 0.5f ? 0.0f : u (g);
            if (u (g) < 0.05f) a.quality = pick (3);
            if (u (g) < 0.05f) a.snap = pick (3);
            if (u (g) < 0.05f) a.scale = pick (29);
            if (u (g) < 0.05f) a.key = pick (12);
            if (u (g) < 0.2f) ea.noteOn (30 + pick (60), u (g));
            if (u (g) < 0.15f) ea.noteOff (30 + pick (60));
            if (u (g) < 0.02f) ea.allNotesOff();
            if (u (g) < 0.1f) ea.pitchBend (u (g) * 4.0f - 2.0f);
            if (u (g) < 0.1f) ea.modWheel (u (g));
            if (u (g) < 0.1f) ea.aftertouch (u (g));
            for (float& x : side) x = u (g) * 2.0f - 1.0f;
            ea.setParams (a);
            ea.process (ch, 2, 512, side.data());
            if (! finite (left) || ! finite (right)) ok = false;
            worst = std::max (worst, std::max (peak (left), peak (right)));
        }
        std::printf ("heavy random automation of every setting at %.0f Hz: finite %s, loudest peak %.2f\n", rate, ok ? "yes" : "NO", worst);
        CHECK (ok && worst < 8.0, "heavy automation: finite and bounded (peak %.2f)", worst);
    }
}

// Quality settings sound the same (level and pitch)
static void testQuality()
{
    Params p;
    double r[3];
    for (int q = 0; q < 3; ++q) { p.quality = q; r[q] = rms (renderNote (p, 57, 1.0)); }
    CHECK (std::fabs (dB (r[0] / r[1])) < 0.5 && std::fabs (dB (r[2] / r[1])) < 0.3,
           "2x, 4x, 8x levels: %.2f, 0, %.2f dB", dB (r[0] / r[1]), dB (r[2] / r[1]));
}

// ------------------------------------------------------------------------------------------------ presets

struct Stereo { std::vector<float> l, r; };

static Stereo renderAt (const Params& p, double sr, int note, double len, double skip, float wheel = 0.0f, bool chord = false)
{
    Engine e;
    e.setParams (p);
    e.modWheel (wheel);
    e.prepare (sr, kBlock);
    e.noteOn (note, 100.0f / 127.0f);
    if (chord) { e.noteOn (note + 7, 100.0f / 127.0f); e.noteOn (note + 12, 100.0f / 127.0f); e.noteOn (note + 16, 100.0f / 127.0f); }
    std::vector<float> l ((size_t) ((len + skip) * sr)), r (l.size());
    for (size_t pos = 0; pos < l.size(); pos += kBlock)
    {
        const int n = (int) std::min<size_t> (kBlock, l.size() - pos);
        float* ch[2] = { l.data() + pos, r.data() + pos };
        e.process (ch, 2, n);
    }
    return { std::vector<float> (l.begin() + (long) (skip * sr), l.end()), std::vector<float> (r.begin() + (long) (skip * sr), r.end()) };
}
static double loud (const Stereo& s) { return std::sqrt (0.5 * (rms (s.l) * rms (s.l) + rms (s.r) * rms (s.r))); }
static double top (const Stereo& s) { return std::max (peak (s.l), peak (s.r)); }

static void testPresets()
{
    using namespace presets;
    CHECK (kNumPresets == 15 && kNumManual == 6, "Init, 6 from the manual and 8 more (%d)", kNumPresets);
    for (int i = 0; i < kNumPresets; ++i)
        for (int j = i + 1; j < kNumPresets; ++j)
            CHECK (std::string (name (i)) != name (j), "preset names %d and %d are the same", i, j);
    CHECK (renderAt (get (0), kSr, 60, 0.3, 0.0).l == renderAt (Params(), kSr, 60, 0.3, 0.0).l, "Init is the first-load sound");

    const Params def;
    std::printf ("presets (C4, velocity 100; dB against Init, 48 kHz; peak of a four-note chord):\n");
    for (int i = 0; i < kNumPresets; ++i)
    {
        const Params p = get (i);
        CHECK (p.snap == def.snap && p.scale == def.scale && p.key == def.key && p.quality == def.quality,
               "preset %d (%s) touches Pitch Snap, Scale, Key or Quality", i, name (i));
        CHECK (p.fmFrom != PatSidechain && p.pwmFrom != PatSidechain && p.ctrlFrom != PatSidechain, "preset %d (%s) needs the side chain", i, name (i));
        // every setting inside its range
        auto unit = [] (float v) { return v >= 0.0f && v <= 1.0f; };
        auto in = [] (int v, int n) { return v >= 0 && v < n; };
        const bool ok = std::fabs (p.coarse) <= 48 && std::fabs (p.fine) <= 1 && in (p.subMode, 4) && std::fabs (p.detune[0]) <= 100
            && std::fabs (p.detune[1]) <= 100 && std::fabs (p.detune[2]) <= 100 && in (p.profile, kNumProfiles) && unit (p.scan)
            && in (p.offset, kNumOffsets) && unit (p.globalDetune) && in (p.chordScale, 3) && in (p.chordDegree, 8) && in (p.voicing, 4)
            && in (p.notes, 2) && p.pwmRate >= 0.02f && p.pwmRate <= 20.0f && unit (p.pwmDepth) && in (p.fmFrom, kNumPatch) && unit (p.fmDepth)
            && in (p.fmType, 2) && in (p.pwmFrom, kNumPatch) && std::fabs (p.pwmAmount) <= 1 && in (p.ctrlFrom, kNumPatch)
            && std::fabs (p.ctrlAmount) <= 1 && in (p.ctrlTo, 4) && in (p.srcRatio, kNumRatios) && std::fabs (p.srcFine) <= 1
            && in (p.srcWave, 4) && p.lfoRate >= 0.02f && p.lfoRate <= 30.0f && in (p.lfoWave, 6) && unit (p.spread) && unit (p.volume)
            && unit (p.envAttack) && unit (p.envDecay) && unit (p.envSustain) && unit (p.envRelease) && unit (p.velocity)
            && in (p.voices, 8) && unit (p.glide);
        CHECK (ok, "preset %d (%s): a setting is out of range", i, name (i));

        // Struck sounds (little or no sustain) are measured over the start of the note; slow ones over a longer stretch.
        const bool drone = p.ampMode == AmpDrone;
        const bool struck = ! drone && p.envSustain < 0.2f;
        const double skip = struck ? 0.0 : (p.envAttack > 0.6f ? 1.5 : 0.6);
        const double len = struck ? 0.3 : (drone ? 12.5 : (p.profile == ProfOddsEvens ? 8.4 : (p.envAttack > 0.6f ? 3.0 : 2.0)));
        double d60 = 0.0;
        for (double rate : { 44100.0, 48000.0, 96000.0 })
            for (int note : { 36, 60, 84 })
            {
                if (rate != 48000.0 && note != 60) continue;
                const auto v = renderAt (p, rate, note, len, skip);
                const double d = dB (loud (v) / loud (renderAt (init(), rate, note, len, skip)));
                const double limit = note == 60 ? 1.5 : 3.5;
                CHECK (finite (v.l) && finite (v.r) && top (v) < 0.8, "preset %d (%s) at %.0f Hz, note %d: peak %.2f", i, name (i), rate, note, top (v));
                CHECK (std::fabs (d) < limit, "preset %d (%s) at %.0f Hz, note %d: %+.1f dB against Init", i, name (i), rate, note, d);
                if (rate == 48000.0 && note == 60) d60 = d;
            }
        const double chord = top (renderAt (p, kSr, 48, 3.0, 0.0, 0.0f, true));
        CHECK (chord < 1.0, "preset %d (%s): a four-note chord peaks at %.2f", i, name (i), chord);
        std::printf ("  %-24s %+5.1f dB, chord peak %.2f\n", name (i), d60, chord);
        CHECK (loud (renderAt (p, kSr, 60, 1.0, 0.0)) > 0.02, "preset %d (%s): quiet in the first second", i, name (i));
        // the same loudness at the other qualities
        const double ref = loud (renderAt (p, kSr, 60, std::min (len, 2.0), skip));
        for (int q : { 0, 2 })
        {
            Params pq = p; pq.quality = q;
            const double d = dB (loud (renderAt (pq, kSr, 60, std::min (len, 2.0), skip)) / ref);
            CHECK (std::fabs (d) < 1.0, "preset %d (%s) at quality %d: %+.2f dB from 4x", i, name (i), q, d);
        }
        CHECK (renderAt (p, kSr, 60, 0.3, 0.2).l == renderAt (p, kSr, 60, 0.3, 0.2).l, "preset %d is not repeatable", i);
    }

    // The manual's six do what the manual says.
    {
        const Params voice = get (1), bass = get (2), vib = get (3), vca = get (4), arp = get (5), ten = get (6);
        CHECK (voice.profile == ProfCascade && voice.scan == 0.0f && voice.detune[0] != 0 && voice.detune[1] != 0 && voice.detune[2] != 0, "East Coast Synth Voice");
        CHECK (bass.profile == ProfCascade && bass.scan == 0.0f && bass.offset > 0 && bass.globalDetune == 1.0f && bass.subMode != SubRamp, "East Coast Bass Voice");
        CHECK (vib.fmFrom == PatLfo && vib.fmType == FmLinear && vib.lfoWave == LfoTri && vib.lfoRate >= 3 && vib.lfoRate <= 7 && vib.fmDepth > 0 && vib.offset > 0, "Chord Vibrato");
        CHECK (vca.profile == ProfBasicVca && vca.scan == 0.0f && vca.ctrlFrom == PatEnvelope && vca.ctrlTo == CtrlScan && vca.ctrlAmount == 1.0f, "Basic VCA");
        CHECK (arp.profile == ProfArpeggiator && arp.ctrlFrom == PatLfo && arp.lfoWave == LfoTri && arp.ctrlAmount == 1.0f && arp.ctrlTo == CtrlScan, "Arpeggiator");
        CHECK (ten.notes == NotesChord && ten.offset > 0 && ten.profile == ProfCascade && ten.scan == 0.0f, "Tensions");
        // the Arpeggiator preset really visits all four oscillators
        Engine e;
        start (e, arp);
        e.noteOn (60, 0.8f);
        bool seen[4] = {};
        std::vector<float> buf (64);
        float* ch[1] = { buf.data() };
        for (int b = 0; b < 800; ++b)
        {
            e.setParams (arp); e.process (ch, 1, 64);
            for (int o = 0; o < 4; ++o) if (e.shownLevel (o) > 0.9f) seen[o] = true;
        }
        CHECK (seen[0] && seen[1] && seen[2] && seen[3], "Arpeggiator: all four take their turn");
    }
    auto find = [] (const char* n) { for (int i = 0; i < kNumPresets; ++i) if (std::string (name (i)) == n) return i; return 0; };
    {
        const Params p = get (find ("Wheel Offsets"));
        const double w = difference (renderAt (p, kSr, 60, 1.0, 0.5, 1.0f).l, renderAt (p, kSr, 60, 1.0, 0.5).l);
        CHECK (w > 0.02, "Wheel Offsets: the mod wheel changes the sound (%.3f)", w);
    }
}

// ------------------------------------------------------------------------------------------------ CPU

static double cpuPercent (const Params& p, int notes, bool scopeOn, double seconds = 5.0)
{
    Engine e;
    e.setParams (p);
    e.prepare (48000.0, 512);
    e.setScopeActive (scopeOn);
    for (int k = 0; k < notes; ++k) e.noteOn (40 + 5 * k, 0.9f);
    std::vector<float> left (512), right (512), side (512);
    for (size_t i = 0; i < side.size(); ++i) side[i] = (float) std::sin (2.0 * kPi * (double) i / 109.0);
    float* ch[2] = { left.data(), right.data() };
    for (int b = 0; b < 20; ++b) e.process (ch, 2, 512, side.data());
    const int blocks = (int) (seconds * 48000.0 / 512.0);
    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < blocks; ++b) { e.setParams (p); e.process (ch, 2, 512, side.data()); }
    const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    return secs / seconds * 100.0;
}

static void testCpu()
{
    // The heaviest set-up: PWM sub mode, the Source into exponential FM, PWM and CTRL patched, diatonic, stereo.
    Params busy;
    busy.voices = 7;
    busy.subMode = SubPwm;
    busy.diatonic = true;
    busy.spread = 1.0f;
    busy.fmFrom = PatSource; busy.fmDepth = 0.3f; busy.fmType = FmExponential;
    busy.pwmFrom = PatSidechain; busy.pwmAmount = 0.5f;
    busy.ctrlFrom = PatLfo; busy.ctrlAmount = 0.7f;
    std::printf ("cpu (%% of one core, 48 kHz, 512-sample blocks, heaviest set-up):\n");
    std::printf ("  quality   1 voice   4 voices   8 voices   per voice\n");
    double c4at4 = 0.0, c8at4 = 0.0, c8at8 = 0.0;
    for (int q = 0; q < 3; ++q)
    {
        busy.quality = q;
        const double c1 = cpuPercent (busy, 1, false), c4 = cpuPercent (busy, 4, false), c8 = cpuPercent (busy, 8, false);
        std::printf ("  %dx        %5.2f     %5.2f      %5.2f      %5.2f\n", Engine::factorFor (q), c1, c4, c8, c8 / 8.0);
        if (q == 1) { c4at4 = c4; c8at4 = c8; }
        if (q == 2) c8at8 = c8;
    }
    Params first;
    std::printf ("  first-load sound, 4x, 4 voices: %.2f\n", cpuPercent (first, 4, false));
    CHECK (c4at4 < 15.0, "4 voices at 4x cost %.2f%% (limit 15%%)", c4at4);
    CHECK (c8at4 < 25.0, "8 voices at 4x cost %.2f%% (limit 25%%)", c8at4);
    CHECK (c8at8 < 45.0, "8 voices at 8x cost %.2f%% (limit 45%%)", c8at8);
    const double ci = cpuPercent (first, 0, false);
    std::printf ("  no note playing (Env, panel closed): %.2f\n", ci);
    CHECK (ci < 1.0, "no note playing costs %.2f%% (only the smoothing runs)", ci);
    std::printf ("  no note playing, panel open (one voice runs for the panel): %.2f\n", cpuPercent (first, 0, true));
}

int main()
{
    testRampIsCore();
    testPitchRules();
    testOffsets();
    testMixProfiles();
    testSubModes();
    testFmAndCtrl();
    testDiatonic();
    testChordNotes();
    testVoices();
    testNoStuckNotes();
    testAliasing();
    testDefaults();
    testSpread();
    testNoClicks();
    testQuality();
    testPresets();
    testCpu();
    std::printf ("engine tests: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
