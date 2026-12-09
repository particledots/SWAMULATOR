#include "swarmulator/Engine.h"
#include "swarmulator/Pitch.h"

#include <algorithm>
#include <cmath>

// Voices, the envelope, smoothing, Quality switching, the patch bay, the LFO, the side chain and the scope are copied from
// TONALATOR's engine (which has them from TESALATOR, Triune and COMPLICATOR). The sound path of a voice is Swarmulator's:
// four ramps (oscillator 1 with its sub modes), the mix profiles, the offsets, the chords and the shared-out notes.

namespace swarmulator
{
namespace
{
    // Linear FM at full: a full-size input moves each frequency by +-5 times that frequency (it stops at 0 Hz).
    constexpr float kFmRange = 5.0f;
    // Exponential FM at full: a full-size input moves each pitch by +-5 octaves.
    constexpr float kExpRange = 5.0f;
    // Each oscillator into the mix is scaled by this (four of them add up).
    constexpr float kMixScale = 0.12f;
    // The note of the Source oscillator when it does not follow the keys (MIDI 48, about 130.8 Hz).
    constexpr int kFreeNote = 48;
    // The side chain after Gain is kept within this.
    constexpr float kBoundSidechain = 4.0f;
    // The highest frequency an oscillator may have, as a fraction of the oversampled rate.
    constexpr double kMaxInc = 0.45;
    // Free-running start positions, so four oscillators on one note do not start as one.
    constexpr double kStartPhase[kNumOsc] = { 0.0, 0.94, 0.25, 0.40 };

    inline float noteToHz (float note) { return 440.0f * std::exp2 ((note - 69.0f) * (1.0f / 12.0f)); }
    inline float envTime (float knob) { return 0.001f * std::pow (10000.0f, std::clamp (knob, 0.0f, 1.0f)); }   // 1 ms .. 10 s
    inline float smoothCoef (double seconds, double rate) { return (float) (1.0 - std::exp (-1.0 / (seconds * rate))); }
    inline float glideSeconds (float knob) { return 0.002f * std::pow (1000.0f, std::clamp (knob, 0.0f, 1.0f)); }
    inline float rand01 (uint32_t& s) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); }
    inline int clampInt (int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
    inline float toward (float v, float target, float step)
    {
        return v < target ? std::min (target, v + step) : std::max (target, v - step);
    }
    // Sources that swing both ways move CTRL half its travel each way at 100%.
    inline float ctrlScale (int source) { return source == PatSource || source == PatSidechain || source == PatLfo || source == PatMix ? 0.5f : 1.0f; }
}

float Engine::Envelope::next (float attackStep, float decayCoef, float sustain, float releaseCoef)
{
    switch (stage)
    {
        case Attack:
            level += attackStep;
            if (level >= 1.0f) { level = 1.0f; stage = Decay; }
            break;
        case Decay:
        case Sustain:
            level = sustain + (level - sustain) * decayCoef;
            if (stage == Decay && std::fabs (level - sustain) < 1.0e-4f) stage = Sustain;
            break;
        case Release:
            level *= releaseCoef;
            if (level < 1.0e-5f) { level = 0.0f; stage = Idle; }
            break;
        case Idle:
        default:
            level = 0.0f;
            break;
    }
    return level;
}

Engine::Engine()
{
    for (auto& buf : scopeBuf)
        for (auto& v : buf)
            v.store (0.0f, std::memory_order_relaxed);
    for (int o = 0; o < kNumOsc; ++o)
    {
        aLevel[o].store (0.0f, std::memory_order_relaxed);
        aPitch[o].store (48.0f, std::memory_order_relaxed);
    }
}

int Engine::voiceLimit() const
{
    if (params.ampMode == AmpDrone) return 1;
    return clampInt (params.voices + 1, 1, kMaxVoices);
}

void Engine::prepare (double sampleRate, int /*maxBlockSize*/)
{
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    for (int side = 0; side < 2; ++side)
        for (int k = 0; k < 3; ++k) decim[side][k].prepare (sr, 1 << (k + 1));    // 2x, 4x, 8x
    factor = factorFor (params.quality);
    decimIdx = factor == 2 ? 0 : (factor == 4 ? 1 : 2);
    osRate = sr * factor;
    qGain = 1.0f;
    qStep = (float) (1.0 / (0.004 * sr));            // 4 ms fade when the quality changes
    stealStep = (float) (1.0 / (0.003 * sr));        // 3 ms fade of a stolen voice
    routeStep = (float) (1.0 / (0.006 * sr));        // 6 ms cross-fade of a changed patch or sub mode

    const float knob = smoothCoef (0.015, sr);
    auto start = [knob] (Smooth& s, float v) { s.coef = knob; s.v = v; };
    start (sCoarse, params.coarse);
    start (sFine, params.fine);
    for (int i = 0; i < 3; ++i) start (sDetune[i], params.detune[i]);
    start (sScan, params.scan);
    start (sGlobal, params.globalDetune);
    start (sPwmDepth, params.pwmDepth);
    start (sFmDepth, params.fmDepth);
    start (sPwmAmount, params.pwmAmount);
    start (sCtrlAmount, params.ctrlAmount);
    start (sSrcFine, params.srcFine);
    start (sScGain, params.scGain);
    start (sSpread, params.spread);
    start (sVolume, params.volume);
    sBend.coef = smoothCoef (0.005, sr); sBend.v = bendTarget;
    sWheel.coef = smoothCoef (0.01, sr); sWheel.v = wheel;
    sTouch.coef = smoothCoef (0.01, sr); sTouch.v = touch;
    velCoef = smoothCoef (0.002, sr);
    ampCoef = smoothCoef (0.001, sr);
    levelCoef = smoothCoef (0.0012, sr);             // mix levels: no click when a profile or the scan jumps
    shiftCoef = smoothCoef (0.0015, sr);
    keepCoef = smoothCoef (0.002, sr);
    lfoCoef = smoothCoef (0.0004, sr);               // rounds the corners of the square, ramp and random waves
    dcCoef = (float) (1.0 - 2.0 * 3.14159265358979 * 5.0 / sr);   // removes DC (below about 5 Hz)

    auto route = [] (Route& r, int wanted) { wanted = clampInt (wanted, 0, kNumPatch - 1); r = { wanted, wanted, 1.0f }; };
    route (rFm, params.fmFrom);
    route (rPwm, params.pwmFrom);
    route (rCtrl, params.ctrlFrom);
    fmExp = params.fmType == FmExponential ? 1.0f : 0.0f;
    wRamp = params.subMode == SubRamp ? 1.0f : 0.0f;
    wSaw = params.subMode == SubSaw ? 1.0f : 0.0f;
    wPulse = params.subMode >= SubSquare ? 1.0f : 0.0f;
    wAuto = params.subMode == SubPwm ? 1.0f : 0.0f;
    lastLimit = voiceLimit();
    lastChordNotes = usesChordNotes (params);
    reset();
}

void Engine::setFactor (int f)
{
    factor = f;
    decimIdx = f == 2 ? 0 : (f == 4 ? 1 : 2);
    osRate = sr * factor;
    decim[0][decimIdx].reset();
    decim[1][decimIdx].reset();
    silentFor = 0;
    stereoFor = 0;
    qHold = decim[0][decimIdx].numTaps() / factor + 8;
}

void Engine::reset()
{
    for (int i = 0; i < kMaxVoices; ++i)
    {
        Voice& V = voices[i];
        for (int o = 0; o < kNumOsc; ++o)
        {
            double ph = kStartPhase[o] + 0.231 * i;
            V.ramp[o].setPhase (ph - std::floor (ph));
            V.released[o] = false;
            V.keep[o] = 1.0f;
            V.level[o] = 0.0f;
            V.shift[o] = 0.0f;
            V.pitch[o] = (double) V.note[o];
        }
        V.subSaw.setPhase (0.5);
        V.subPulse.setPhase (0.0);
        V.source.reset();
        V.subSawOn = V.subPulseOn = false;
        V.rampOn = true;
        V.q = QCache();
        V.chord = ChordCache();
        V.env = Envelope();
        V.envPrev = 0.0f;
        V.amp = 0.0f;
        V.gate = false; V.stealing = false; V.fade = 1.0f; V.pendingValid = false;
        V.fresh = true;
        V.played = false;
        V.lastMix = V.lastSource = 0.0f;
        V.trigPhase = 0.0;
    }
    for (auto& side : decim)
        for (auto& d : side) d.reset();
    dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0.0f;
    silentFor = 0;
    stereoFor = 0;
    qHold = 0;
    stackSize = 0;
    for (bool& k : heldKey) k = false;
    heldCount = 0;
    chordVoice = -1;
    shownVoice = 0;
    lfoPos = 0.0;
    pwmPos = 0.25;                                   // the automatic PWM starts in the middle of its travel
    lfoSmoothed = lfoLast = 0.0f;
    lfoRng = 0x2545F491u;
    lfoHeld = 2.0f * rand01 (lfoRng) - 1.0f;
    for (float& h : scHist) h = 0.0f;
}

float Engine::quantizedCoarse (QCache& q, float coarse, int baseNote) const
{
    if (params.snap == pitch::SnapOff && params.scale == 0)
        return std::clamp (coarse, -pitch::kCoarseRange, pitch::kCoarseRange);
    if (std::fabs (q.coarse - coarse) > 1.0e-4f || q.base != baseNote || q.snap != params.snap
        || q.scale != params.scale || q.key != params.key)
    {
        q.coarse = coarse; q.base = baseNote; q.snap = params.snap; q.scale = params.scale; q.key = params.key;
        q.result = pitch::quantize (coarse, params.snap, params.scale, params.key, baseNote);
    }
    return q.result;
}

const tables::Chord& Engine::chordFor (Voice& V, int degreeShift) const
{
    const int now[7] = { V.note[0], params.chordScale, params.chordDegree, degreeShift, params.voicing, params.scale, params.key };
    auto& cache = V.chord;
    if (! std::equal (now, now + 7, cache.key))
    {
        std::copy (now, now + 7, cache.key);
        cache.chord = tables::diatonicChord (now[0], now[1], now[2], now[3], now[4], now[5], now[6]);
    }
    return cache.chord;
}

// A change between "a key is a voice" and "a key is one note of the chord": let go of everything.
void Engine::checkNotesMode()
{
    const bool chordNotes = usesChordNotes (params);
    if (chordNotes != lastChordNotes) { releaseAll(); lastChordNotes = chordNotes; }
}

float Engine::lfoRaw() const
{
    const float p = (float) lfoPos;
    switch (params.lfoWave)
    {
        case LfoTri:      return p < 0.25f ? 4.0f * p : (p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f);
        case LfoRampUp:   return 2.0f * p - 1.0f;
        case LfoRampDown: return 1.0f - 2.0f * p;
        case LfoSquare:   return p < 0.5f ? 1.0f : -1.0f;
        case LfoRandom:   return lfoHeld;
        case LfoSine:
        default:          return std::sin (6.28318530717958647692f * p);
    }
}

// ------------------------------------------------------------------------------------------------ notes

// Gives a voice its keys. A voice's first note starts without glide.
void Engine::assign (Voice& V, const int notes[kNumOsc])
{
    for (int o = 0; o < kNumOsc; ++o)
    {
        V.note[o] = notes[o];
        V.released[o] = false;
        if (! V.played) V.pitch[o] = (double) notes[o];
    }
    V.played = true;
}

void Engine::startVoice (int v, const int notes[kNumOsc], float vel)
{
    Voice& V = voices[v];
    V.age = ++ageCounter;
    shownVoice = v;
    bool same = true;
    for (int o = 0; o < kNumOsc; ++o) same = same && V.note[o] == notes[o];
    // A voice still sounding with something else fades out first (no click), then starts. (With one voice only, the
    // oscillators simply move to the new notes: a change of pitch does not click.)
    if (V.env.level > 1.0e-3f && ! same && voiceLimit() > 1)
    {
        V.stealing = true;
        V.pendingValid = true;
        for (int o = 0; o < kNumOsc; ++o) V.pendingNote[o] = notes[o];
        V.pendingVel = vel;
        V.gate = true;
        return;
    }
    V.stealing = false;
    V.pendingValid = false;
    V.fade = 1.0f;
    assign (V, notes);
    V.vel = vel;
    if (V.env.stage == Envelope::Idle) { V.velNow = vel; V.fresh = true; }
    V.gate = true;
    V.env.gateOn();
}

// A silent voice (the one silent longest); then the oldest released voice; then the oldest held voice.
int Engine::pickVoice (int limit) const
{
    int best = -1;
    for (int pass = 0; pass < 3 && best < 0; ++pass)
    {
        unsigned bestAge = ~0u;
        for (int v = 0; v < limit; ++v)
        {
            const Voice& V = voices[v];
            const bool ok = pass == 0 ? (V.env.stage == Envelope::Idle && ! V.stealing)
                          : pass == 1 ? ! V.gate
                          : true;
            if (ok && V.age < bestAge) { bestAge = V.age; best = v; }
        }
    }
    return std::max (0, best);
}

void Engine::noteOn (int note, float vel)
{
    checkNotesMode();
    note = clampInt (note, 0, 127);
    vel = std::clamp (vel, 0.0f, 1.0f);
    const int limit = voiceLimit();
    const int same[kNumOsc] = { note, note, note, note };

    if (usesChordNotes (params))
    {
        if (! heldKey[note]) { heldKey[note] = true; ++heldCount; }
        int notes[kNumOsc];
        tables::shareNotes (heldKey, notes);
        if (chordVoice < 0)
        {
            // the first key of a new chord
            chordVoice = limit == 1 ? 0 : pickVoice (limit);
            startVoice (chordVoice, notes, vel);
            return;
        }
        // a key added while others are held joins their chord (no new attack)
        Voice& V = voices[chordVoice];
        if (V.stealing)
        {
            for (int o = 0; o < kNumOsc; ++o) V.pendingNote[o] = notes[o];
            V.pendingVel = std::max (V.pendingVel, vel);
        }
        else
        {
            assign (V, notes);
            if (V.fresh) { V.vel = std::max (V.vel, vel); V.velNow = V.vel; }
        }
        return;
    }

    if (limit == 1)
    {
        // Mono (and Drone): one voice, last note wins; a new note restarts the envelope from where it is (no click).
        int w = 0;
        for (int i = 0; i < stackSize; ++i)
            if (noteStack[i] != note) noteStack[w++] = noteStack[i];
        stackSize = w;
        if (stackSize < 128) noteStack[stackSize++] = note;
        shownVoice = 0;
        startVoice (0, same, vel);
        return;
    }

    // Poly. The same note still sounding (held or releasing): play it again on that voice.
    for (int v = 0; v < limit; ++v)
    {
        Voice& V = voices[v];
        const int n = V.stealing ? V.pendingNote[0] : V.note[0];
        if (n == note && (V.gate || V.env.stage != Envelope::Idle))
        {
            if (V.stealing) { V.pendingVel = vel; V.pendingValid = true; V.gate = true; V.age = ++ageCounter; shownVoice = v; }
            else startVoice (v, same, vel);
            return;
        }
    }
    startVoice (pickVoice (limit), same, vel);
}

void Engine::noteOff (int note)
{
    if (note < 0 || note > 127) return;
    checkNotesMode();

    if (usesChordNotes (params))
    {
        if (! heldKey[note]) return;
        heldKey[note] = false;
        --heldCount;
        if (chordVoice < 0) return;
        Voice& V = voices[chordVoice];
        if (heldCount <= 0)
        {
            // the last key: the chord rings out as it is
            heldCount = 0;
            if (V.stealing) { V.gate = false; V.pendingValid = false; }
            else { V.gate = false; V.env.gateOff(); }
            chordVoice = -1;
            return;
        }
        int notes[kNumOsc];
        tables::shareNotes (heldKey, notes);
        if (V.stealing)
        {
            for (int o = 0; o < kNumOsc; ++o) V.pendingNote[o] = notes[o];
            return;
        }
        // A held key that no oscillator is playing takes over; otherwise the released key's oscillators fade away.
        bool unplayed = false;
        for (int k = 0; k < kNumOsc && ! unplayed; ++k)
        {
            bool found = false;
            for (int o = 0; o < kNumOsc; ++o) found = found || (V.note[o] == notes[k] && ! V.released[o]);
            unplayed = ! found;
        }
        if (unplayed || V.fresh)
            assign (V, notes);
        else
            for (int o = 0; o < kNumOsc; ++o)
                if (V.note[o] == note) V.released[o] = true;
        return;
    }

    if (voiceLimit() == 1)
    {
        int w = 0;
        bool found = false;
        for (int i = 0; i < stackSize; ++i)
        {
            if (noteStack[i] == note) { found = true; continue; }
            noteStack[w++] = noteStack[i];
        }
        stackSize = w;
        if (! found) return;
        Voice& V = voices[0];
        if (stackSize > 0)
        {
            const int back = noteStack[stackSize - 1];              // back to the previous held note (no new attack)
            const int same[kNumOsc] = { back, back, back, back };
            assign (V, same);
        }
        else { V.gate = false; V.env.gateOff(); }
        return;
    }
    for (auto& V : voices)
    {
        if (V.stealing && V.pendingValid && V.pendingNote[0] == note && V.gate)
        {
            // released before it started: let the old note finish fading and do not start this one
            V.pendingValid = false;
            V.gate = false;
        }
        else if (! V.stealing && V.gate && V.note[0] == note)
        {
            V.gate = false;
            V.env.gateOff();
        }
    }
}

void Engine::releaseAll()
{
    stackSize = 0;
    for (bool& k : heldKey) k = false;
    heldCount = 0;
    chordVoice = -1;
    for (auto& V : voices)
    {
        V.gate = false;
        V.pendingValid = false;
        V.env.gateOff();
    }
}

void Engine::allNotesOff() { releaseAll(); }

// ------------------------------------------------------------------------------------------------ audio

void Engine::scopeCopy (int which, float* dst, int n, int end) const
{
    n = clampInt (n, 0, kScopeSize);
    const int w = end >= 0 ? end : scopeWrite.load (std::memory_order_acquire);
    const auto& buf = scopeBuf[clampInt (which, 0, kNumScopes - 1)];
    for (int i = 0; i < n; ++i)
        dst[i] = buf[(size_t) ((w - n + i) & (kScopeSize - 1))].load (std::memory_order_relaxed);
}

void Engine::process (float* const* out, int numChannels, int numSamples, const float* sidechain)
{
    const Params& P = params;
    const float attackStep = 1.0f / (envTime (P.envAttack) * (float) sr);
    const float decayCoef = std::exp (-4.0f / (envTime (P.envDecay) * (float) sr));
    const float releaseCoef = std::exp (-4.0f / (envTime (P.envRelease) * (float) sr));
    const float sustain = std::clamp (P.envSustain, 0.0f, 1.0f);
    const bool drone = P.ampMode == AmpDrone;
    const float velAmt = std::clamp (P.velocity, 0.0f, 1.0f);
    const int wantedFactor = factorFor (P.quality);
    const bool scope = scopeActive.load (std::memory_order_relaxed);

    checkNotesMode();
    const bool chordNotes = lastChordNotes;

    // A change of voice count (or Mono / Drone): voices beyond the new limit are released and fade out.
    const int limit = voiceLimit();
    if (limit != lastLimit)
    {
        for (int v = limit; v < kMaxVoices; ++v) { voices[v].gate = false; voices[v].pendingValid = false; voices[v].env.gateOff(); }
        if (chordVoice >= limit) releaseAll();
        if (limit == 1)
        {
            stackSize = 0;
            if (! chordNotes && voices[0].gate && ! voices[0].stealing) noteStack[stackSize++] = voices[0].note[0];
            if (voices[0].stealing) { voices[0].stealing = false; voices[0].fade = 1.0f; voices[0].pendingValid = false; }
        }
        if (shownVoice >= limit) shownVoice = 0;
        lastLimit = limit;
    }

    // The patch bay: a changed choice starts a short cross-fade.
    auto patch = [] (Route& r, int wanted)
    {
        wanted = clampInt (wanted, 0, kNumPatch - 1);
        if (wanted != r.now && r.fade >= 1.0f) { r.before = r.now; r.now = wanted; r.fade = 0.0f; }
    };
    const int srcWave = clampInt (P.srcWave, SourceSine, SourceSquare);
    const int srcBit = srcWave == SourceTri ? UseTri : (srcWave == SourceSaw ? UseSaw : (srcWave == SourceSquare ? UsePulse : UseSine));
    const float ratio = kRatios[clampInt (P.srcRatio, 0, kNumRatios - 1)];
    const bool glideOn = P.glide > 0.0f;
    const double glideCoef = glideOn ? 1.0 - std::exp (-3.0 / (glideSeconds (P.glide) * sr)) : 1.0;
    const double lfoInc = std::clamp ((double) P.lfoRate, 0.0, 100.0) / sr;
    const double pwmInc = std::clamp ((double) P.pwmRate, 0.0, 100.0) / sr;
    const int profile = clampInt (P.profile, 0, kNumProfiles - 1);
    const int offsetKnob = clampInt (P.offset, 0, kNumOffsets - 1);
    const int ctrlTo = clampInt (P.ctrlTo, CtrlScan, CtrlDegree);
    const int subMode = clampInt (P.subMode, SubRamp, SubPwm);

    float osr = (float) osRate;
    float osL[kMaxFactor], osR[kMaxFactor], scOs[kMaxFactor], lfoOs[kMaxFactor];
    float scopeNow[kNumScopes] = {};
    float peakOut = 0.0f, peakSc = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        // ---- a changed Quality: fade out, switch the oversampling while silent, fade in again
        if (wantedFactor != factor)
        {
            qGain -= qStep;
            if (qGain <= 0.0f) { qGain = 0.0f; setFactor (wantedFactor); osr = (float) osRate; }
        }
        else if (qHold > 0)
            --qHold;
        else if (qGain < 1.0f)
            qGain = std::min (1.0f, qGain + qStep);
        const float invFactor = 1.0f / (float) factor;

        // ---- controls, once per project-rate sample (every continuous control is smoothed; shared by all voices)
        patch (rFm, P.fmFrom);
        patch (rPwm, P.pwmFrom);
        patch (rCtrl, P.ctrlFrom);
        for (Route* r : { &rFm, &rPwm, &rCtrl })
            if (r->fade < 1.0f) r->fade = std::min (1.0f, r->fade + routeStep);
        fmExp = toward (fmExp, P.fmType == FmExponential ? 1.0f : 0.0f, routeStep);
        wRamp = toward (wRamp, subMode == SubRamp ? 1.0f : 0.0f, routeStep);
        wSaw = toward (wSaw, subMode == SubSaw ? 1.0f : 0.0f, routeStep);
        wPulse = toward (wPulse, subMode >= SubSquare ? 1.0f : 0.0f, routeStep);
        wAuto = toward (wAuto, subMode == SubPwm ? 1.0f : 0.0f, routeStep);

        const float bend = sBend.next (bendTarget);
        const float coarse = sCoarse.next (P.coarse);
        const float fine = sFine.next (P.fine);
        float detune[kNumOsc] = {};
        for (int k = 0; k < 3; ++k) detune[k + 1] = 0.01f * sDetune[k].next (P.detune[k]);
        const float scanKnob = sScan.next (P.scan);
        const float globalKnob = sGlobal.next (P.globalDetune);
        const float pwmDepth = sPwmDepth.next (P.pwmDepth);
        const float fmKnob = sFmDepth.next (P.fmDepth);
        const float fmDepth = fmKnob * fmKnob;                          // squared: fine control near zero
        const float pwmAmount = sPwmAmount.next (P.pwmAmount);
        const float ctrlAmount = sCtrlAmount.next (P.ctrlAmount);
        const float srcFine = sSrcFine.next (P.srcFine);
        const float scGain = std::pow (10.0f, 0.05f * sScGain.next (P.scGain));
        const float spread = std::clamp (sSpread.next (P.spread), 0.0f, 1.0f);
        const float wheelV = sWheel.next (wheel);
        const float touchV = sTouch.next (touch);

        // ---- the LFO and the automatic PWM's triangle
        lfoPos += lfoInc;
        if (lfoPos >= 1.0)
        {
            lfoPos -= std::floor (lfoPos);
            lfoHeld = 2.0f * rand01 (lfoRng) - 1.0f;
        }
        lfoLast = lfoSmoothed;
        lfoSmoothed += lfoCoef * (lfoRaw() - lfoSmoothed);
        for (int j = 0; j < factor; ++j) lfoOs[j] = lfoLast + (lfoSmoothed - lfoLast) * (float) (j + 1) * invFactor;
        pwmPos += pwmInc;
        if (pwmPos >= 1.0) pwmPos -= std::floor (pwmPos);
        const float autoTri = (float) (pwmPos < 0.5 ? 4.0 * pwmPos - 1.0 : 3.0 - 4.0 * pwmPos);
        const float autoDuty = 0.5f + 0.5f * pwmDepth * autoTri * wAuto;

        // ---- the side chain: keep the last four samples (cubic interpolation, one sample of delay)
        float scNow = sidechain != nullptr ? sidechain[i] * scGain : 0.0f;
        if (! (std::fabs (scNow) < 1.0e6f)) scNow = 0.0f;
        scNow = std::clamp (scNow, -kBoundSidechain, kBoundSidechain);
        peakSc = std::max (peakSc, std::fabs (scNow));
        scHist[0] = scHist[1]; scHist[1] = scHist[2]; scHist[2] = scHist[3]; scHist[3] = scNow;
        {
            const float s0 = scHist[0], s1 = scHist[1], s2 = scHist[2], s3 = scHist[3];
            const float a = -0.5f * s0 + 1.5f * s1 - 1.5f * s2 + 0.5f * s3;
            const float b = s0 - 2.5f * s1 + 2.0f * s2 - 0.5f * s3;
            const float c = -0.5f * s0 + 0.5f * s2;
            for (int j = 0; j < factor; ++j)
            {
                const float t = (float) j * invFactor;
                scOs[j] = ((a * t + b) * t + c) * t + s1;
            }
        }

        // ---- Spread: oscillator 2 to the left, 3 to the right, 1 and 4 in the middle (equal power)
        const bool wide = numChannels > 1 && spread > 0.0f;
        float panL[kNumOsc] = { 1, 1, 1, 1 }, panR[kNumOsc] = { 1, 1, 1, 1 };
        if (wide)
        {
            const float cs = std::cos (0.785398163f * (1.0f - spread)), sn = std::sin (0.785398163f * (1.0f - spread));
            panL[1] = 1.41421356f * cs; panR[1] = 1.41421356f * sn;
            panL[2] = panR[1];          panR[2] = panL[1];
            if (stereoFor == 0) decim[1][decimIdx] = decim[0][decimIdx];      // the right side starts as a copy of the left
            if (stereoFor == 0) { dcX[1] = dcX[0]; dcY[1] = dcY[0]; }
            stereoFor = decim[0][decimIdx].numTaps() / factor + 4 + (int) (0.5 * sr);
        }
        const bool stereo = stereoFor > 0;
        if (stereo) --stereoFor;

        const bool sourcePatched = [this]
        {
            for (const Route* r : { &rFm, &rPwm, &rCtrl })
                if (r->now == PatSource || (r->fade < 1.0f && r->before == PatSource)) return true;
            return false;
        }();

        for (int j = 0; j < factor; ++j) osL[j] = osR[j] = 0.0f;
        int nRunning = 0;

        for (int v = 0; v < kMaxVoices; ++v)
        {
            Voice& V = voices[v];
            const bool isShown = v == shownVoice;
            const bool watched = scope && isShown;
            const bool droneVoice = drone && v == 0;
            if (V.env.stage == Envelope::Idle && ! V.stealing && ! droneVoice && ! watched && V.amp < 1.0e-5f)
            {
                V.amp = 0.0f;
                continue;
            }
            ++nRunning;

            // ---- envelope, steal fade and velocity
            const float ePrev = V.envPrev;
            float e = V.env.next (attackStep, decayCoef, sustain, releaseCoef);
            if (V.stealing)
            {
                V.fade -= stealStep;
                if (V.fade <= 0.0f)
                {
                    V.fade = 1.0f;
                    V.stealing = false;
                    V.env = Envelope();
                    e = 0.0f;
                    V.amp = 0.0f;
                    if (V.pendingValid)
                    {
                        assign (V, V.pendingNote);
                        V.vel = V.pendingVel;
                        V.velNow = V.vel;
                        V.pendingValid = false;
                        V.fresh = true;
                        V.env.gateOn();
                    }
                }
            }
            V.envPrev = e;
            V.velNow += velCoef * (V.vel - V.velNow);
            const float velGain = 1.0f - velAmt * (1.0f - V.velNow);
            const float ampTarget = droneVoice ? 1.0f : e * velGain;
            V.amp += ampCoef * (ampTarget - V.amp);
            const float amp = V.amp * (V.stealing ? V.fade : 1.0f);

            // ---- the CTRL input
            auto control = [&] (int code) -> float
            {
                switch (code)
                {
                    case PatSource:     return V.lastSource;
                    case PatSidechain:  return scNow;
                    case PatLfo:        return lfoSmoothed;
                    case PatEnvelope:   return e;
                    case PatVelocity:   return V.velNow;
                    case PatModWheel:   return wheelV;
                    case PatAftertouch: return touchV;
                    case PatMix:        return V.lastMix;
                    case PatOff:
                    default:            return 0.0f;
                }
            };
            float ctrl = control (rCtrl.now) * ctrlScale (rCtrl.now);
            if (rCtrl.fade < 1.0f)
            {
                const float was = control (rCtrl.before) * ctrlScale (rCtrl.before);
                ctrl = was + rCtrl.fade * (ctrl - was);
            }
            ctrl *= ctrlAmount;

            const float scan = std::clamp (scanKnob + (ctrlTo == CtrlScan ? ctrl : 0.0f), 0.0f, 1.0f);
            const float global = std::clamp (globalKnob + (ctrlTo == CtrlGlobal ? ctrl : 0.0f), 0.0f, 1.0f);
            const int step = ctrlTo == CtrlOffset
                               ? clampInt ((int) std::lround ((float) offsetKnob + ctrl * (float) (kNumOffsets - 1)), 0, kNumOffsets - 1)
                               : offsetKnob;

            // ---- what each oscillator plays above its key: the diatonic chord, or the intervallic offset
            float shiftTo[kNumOsc] = {};
            int degree = 0;
            if (P.diatonic)
            {
                const int shift = ctrlTo == CtrlDegree ? (int) std::lround (ctrl * 6.0f) : 0;
                const auto& chord = chordFor (V, shift);
                for (int o = 0; o < kNumOsc; ++o) shiftTo[o] = (float) (chord.pitch[o] - V.note[0]);
                degree = chord.degree;
            }
            else
                for (int o = 1; o < kNumOsc; ++o) shiftTo[o] = (float) tables::kOffsets[step][o - 1] * global;

            // ---- the mix profile
            float mixTo[kNumOsc];
            tables::mixLevels (profile, scan, mixTo);

            // ---- the four frequencies
            const float q = quantizedCoarse (V.q, coarse, V.note[0]);
            double inc[kNumOsc];
            float gain[kNumOsc];
            for (int o = 0; o < kNumOsc; ++o)
            {
                if (V.released[o] && V.gate && ! droneVoice) V.keep[o] *= releaseCoef;
                else if (! V.released[o]) V.keep[o] += keepCoef * (1.0f - V.keep[o]);
                if (V.fresh)
                {
                    V.level[o] = mixTo[o];
                    V.shift[o] = shiftTo[o];
                    V.keep[o] = 1.0f;
                }
                else
                {
                    V.level[o] += levelCoef * (mixTo[o] - V.level[o]);
                    if (std::fabs (mixTo[o] - V.level[o]) < 1.0e-5f) V.level[o] = mixTo[o];
                    V.shift[o] += shiftCoef * (shiftTo[o] - V.shift[o]);
                    if (std::fabs (shiftTo[o] - V.shift[o]) < 1.0e-4f) V.shift[o] = shiftTo[o];
                }
                const double target = (double) V.note[P.diatonic ? 0 : o];
                if (glideOn)
                {
                    V.pitch[o] += glideCoef * (target - V.pitch[o]);
                    if (std::fabs (target - V.pitch[o]) < 1.0e-4) V.pitch[o] = target;
                }
                else
                    V.pitch[o] = target;

                const float at = (float) V.pitch[o] + V.shift[o] + q + fine + bend;
                inc[o] = std::clamp ((double) (noteToHz (at + detune[o]) / osr), 0.0, kMaxInc);
                gain[o] = V.level[o] * V.keep[o] * kMixScale;
                if (isShown)
                {
                    aLevel[o].store (V.level[o] * V.keep[o], std::memory_order_relaxed);
                    aPitch[o].store (o == 0 && P.subMode != SubRamp ? at - 12.0f : at, std::memory_order_relaxed);   // the note heard
                }
            }
            V.fresh = false;
            if (isShown)
            {
                aScan.store (scan, std::memory_order_relaxed);
                aGlobal.store (global, std::memory_order_relaxed);
                aOffset.store (step, std::memory_order_relaxed);
                aDegree.store (degree, std::memory_order_relaxed);
                aCoarse.store (q, std::memory_order_relaxed);
            }

            // ---- the Source oscillator's frequency (it follows oscillator 1's key, not Coarse or Fine)
            const double srcInc = sourcePatched
                ? std::clamp ((double) (ratio * noteToHz ((P.srcKeys ? (float) V.pitch[0] + bend : (float) kFreeNote) + srcFine) / osr), 0.0, 0.25)
                : 0.0;

            // an oscillator 1 shape that has been silent starts clean
            const bool runRamp = wRamp > 0.0f, runSaw = wSaw > 0.0f, runPulse = wPulse > 0.0f;
            if (runRamp && ! V.rampOn) V.ramp[0].stale();
            if (runSaw && ! V.subSawOn) V.subSaw.stale();
            if (runPulse && ! V.subPulseOn) V.subPulse.stale();
            V.rampOn = runRamp; V.subSawOn = runSaw; V.subPulseOn = runPulse;

            const float lg = gain[0], g2 = gain[1], g3 = gain[2], g4 = gain[3];
            float lastDuty = 0.5f;

            for (int j = 0; j < factor; ++j)
            {
                float src = 0.0f;
                if (sourcePatched)
                {
                    CoreOut c;
                    V.source.process (srcInc, 0.5f, -1.0f, c, srcBit);
                    src = srcWave == SourceTri ? c.tri : (srcWave == SourceSaw ? c.saw : (srcWave == SourceSquare ? c.pulse : c.sine));
                    V.lastSource = src;
                }

                // what a patch lead from 'code' carries right now
                auto signal = [&] (int code) -> float
                {
                    switch (code)
                    {
                        case PatSource:     return src;
                        case PatSidechain:  return scOs[j];
                        case PatLfo:        return lfoOs[j];
                        case PatEnvelope:   return ePrev + (e - ePrev) * (float) (j + 1) * invFactor;
                        case PatVelocity:   return V.velNow;
                        case PatModWheel:   return wheelV;
                        case PatAftertouch: return touchV;
                        case PatMix:        return V.lastMix;
                        case PatOff:
                        default:            return 0.0f;
                    }
                };
                auto input = [&] (const Route& r) -> float
                {
                    const float now = signal (r.now);
                    if (r.fade >= 1.0f) return now;
                    const float was = signal (r.before);
                    return was + r.fade * (now - was);
                };

                // FM moves all four oscillators by the same ratio
                double fm = 1.0;
                if (fmDepth > 0.0f)
                {
                    const float x = input (rFm);
                    const float lin = std::max (0.0f, 1.0f + fmDepth * kFmRange * x);
                    if (fmExp <= 0.0f) fm = (double) lin;
                    else
                    {
                        const float ex = std::exp2 (fmDepth * kExpRange * std::clamp (x, -2.0f, 2.0f));
                        fm = (double) (fmExp >= 1.0f ? ex : lin + fmExp * (ex - lin));
                    }
                }
                auto step4 = [fm] (double base) { const double x = base * fm; return x < kMaxInc ? x : kMaxInc; };

                // oscillator 1: whichever shapes its sub mode needs
                float one = 0.0f;
                const double inc0 = step4 (inc[0]);
                if (runRamp) one += wRamp * V.ramp[0].next (inc0);
                if (runSaw)  one -= wSaw * V.subSaw.next (0.5 * inc0);
                if (runPulse)
                {
                    float duty = autoDuty;
                    if (pwmAmount != 0.0f) duty += 0.5f * pwmAmount * input (rPwm);
                    duty = std::clamp (duty, 0.02f, 0.98f);
                    lastDuty = duty;
                    CoreOut c;
                    V.subPulse.process (0.5 * inc0, duty, -1.0f, c, UsePulse);
                    one += wPulse * c.pulse;
                }

                const float a = lg * one;
                const float b = g2 * V.ramp[1].next (step4 (inc[1]));
                const float c = g3 * V.ramp[2].next (step4 (inc[2]));
                const float d = g4 * V.ramp[3].next (step4 (inc[3]));
                const float mix = a + b + c + d;
                V.lastMix = std::clamp (mix * (0.5f / kMixScale), -1.0f, 1.0f);
                if (wide)
                {
                    osL[j] += amp * (a * panL[0] + b * panL[1] + c * panL[2] + d * panL[3]);
                    osR[j] += amp * (a * panR[0] + b * panR[1] + c * panR[2] + d * panR[3]);
                }
                else
                {
                    osL[j] += amp * mix;
                    osR[j] += amp * mix;
                }
                if (j == 0 && watched) scopeNow[kScopeMix] = mix;
            }

            if (isShown)
            {
                aDuty.store (lastDuty, std::memory_order_relaxed);
                if (watched)
                {
                    // the lowest thing oscillator 1 plays holds the scope's picture still
                    V.trigPhase += inc[0] * factor * (subMode == SubRamp ? 1.0 : 0.5);
                    V.trigPhase -= std::floor (V.trigPhase);
                    scopeNow[kScopeTrigger] = (float) (2.0 * V.trigPhase - 1.0);
                }
            }
        }
        running = nRunning;

        // Nothing running for longer than the filter is long: its memory is all zeros, so its output is 0 (CPU).
        silentFor = nRunning > 0 ? 0 : std::min (silentFor + 1, 1 << 30);
        const bool quiet = silentFor > decim[0][decimIdx].numTaps() / factor + 4;
        float yl = quiet ? 0.0f : decim[0][decimIdx].process (osL);
        float yr = stereo ? (quiet ? 0.0f : decim[1][decimIdx].process (osR)) : yl;
        if (! std::isfinite (yl) || ! std::isfinite (yr))       // should never happen; if it does, start clean rather than howl
        {
            reset();
            yl = yr = 0.0f;
        }
        const float vol = sVolume.next (P.volume);
        const float outGain = vol * vol * 2.0f * qGain;          // Volume: 0 = silent, 0.71 = 0 dB, 1 = +6 dB
        auto finish = [this, outGain] (float y, int side)
        {
            if (qHold > 0) { dcX[side] = y; dcY[side] = y; }      // (just after a change of quality: no thump)
            const float hp = y - dcX[side] + dcCoef * dcY[side];  // DC filter (a lop-sided pulse carries DC)
            dcX[side] = y; dcY[side] = hp;
            return hp * outGain;
        };
        const float left = finish (yl, 0);
        const float right = stereo ? finish (yr, 1) : left;
        out[0][i] = left;
        if (numChannels > 1) out[1][i] = right;
        peakOut = std::max (peakOut, std::max (std::fabs (left), std::fabs (right)));

        if (scope)
        {
            const int w = scopeWrite.load (std::memory_order_relaxed);
            for (int o = 0; o < kNumScopes; ++o) scopeBuf[o][(size_t) w].store (scopeNow[o], std::memory_order_relaxed);
            scopeWrite.store ((w + 1) & (kScopeSize - 1), std::memory_order_release);
        }
    }

    aLfoPhase.store ((float) lfoPos, std::memory_order_relaxed);
    aLfoValue.store (lfoSmoothed, std::memory_order_relaxed);
    if (peakOut > outPeak.load (std::memory_order_relaxed)) outPeak.store (peakOut, std::memory_order_relaxed);
    if (peakSc > scPeak.load (std::memory_order_relaxed)) scPeak.store (peakSc, std::memory_order_relaxed);
}

} // namespace swarmulator
