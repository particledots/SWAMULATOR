// Swarmulator engine: up to eight voices of four sawtooth oscillators and a "smart" mixer. Plain C++17, no plugin code.
//
// The plugin wrapper hands it the settings (Params), the notes, pitch bend, mod wheel, aftertouch and the side chain,
// and asks for audio. Everything runs at 2x, 4x (default) or 8x the project's sample rate (Params::quality). All
// voices are added together at that rate and brought back down once (twice when Spread makes the sound stereo).
//
// Shared by all voices: the LFO, the automatic PWM, the side chain, and every knob (each one smoothed).
//
// One voice:
//   once per sample at the project's rate
//     - the envelope, and the CTRL input (which moves the mix scan, the offset, the global detune or the chord degree);
//     - the pitch of each oscillator: its note, the offset or the diatonic chord, Coarse, Fine, bend and detune;
//     - the level of each oscillator from the mix profile (always gently, so nothing clicks);
//   once per oversampled sample
//     - the FM input, the PWM input, the four oscillators and the mix.
// A voice whose envelope has finished costs nothing (it is not run).
//
// Notes are shared out in one of two ways. "Super-saw" and diatonic mode: every key is a voice. "Chord notes": the held
// keys are one chord on one voice, one key per oscillator (see tables::shareNotes).

#pragma once
#include "Core.h"
#include "Decimator.h"
#include "Params.h"
#include "Tables.h"

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace swarmulator
{
    class Engine
    {
    public:
        static constexpr int kMaxFactor = 8;
        static constexpr int kScopeSize = 4096;     // samples kept for the scope (at the project's sample rate)
        static constexpr int kScopeMix = 0;         // the mix of the newest voice, before its envelope
        static constexpr int kScopeTrigger = 1;     // a ramp at oscillator 1's pitch, to hold the picture still
        static constexpr int kNumScopes = 2;

        Engine();

        void prepare (double sampleRate, int maxBlockSize);
        void reset();

        // Audio thread only (the wrapper calls these from its processBlock, in time order; at the same moment, note-offs
        // before note-ons).
        void setParams (const Params& p) { params = p; }
        void noteOn (int note, float velocity);
        void noteOff (int note);
        void allNotesOff();
        void pitchBend (float semitones) { bendTarget = semitones; }   // already scaled: -2..+2
        void modWheel (float v) { wheel = v; }                         // 0..1
        void aftertouch (float v) { touch = v; }                       // 0..1

        // One or two output channels. sidechain: mono, numSamples long, or nullptr for none.
        void process (float* const* out, int numChannels, int numSamples, const float* sidechain = nullptr);

        // ---- for the panel: the voice shown (the newest one), updated once per block
        float shownLevel (int osc) const  { return aLevel[osc].load (std::memory_order_relaxed); }   // 0..1 in the mixer
        float shownPitch (int osc) const  { return aPitch[osc].load (std::memory_order_relaxed); }   // note heard, without detune
        float shownScan() const           { return aScan.load (std::memory_order_relaxed); }
        int   shownOffset() const         { return aOffset.load (std::memory_order_relaxed); }
        float shownGlobal() const         { return aGlobal.load (std::memory_order_relaxed); }
        float shownDuty() const           { return aDuty.load (std::memory_order_relaxed); }          // pulse width 0..1
        int   shownDegree() const         { return aDegree.load (std::memory_order_relaxed); }        // diatonic: 0..6, -1 borrowed
        float playedCoarse() const        { return aCoarse.load (std::memory_order_relaxed); }
        float lfoPhase() const            { return aLfoPhase.load (std::memory_order_relaxed); }
        float lfoValue() const            { return aLfoValue.load (std::memory_order_relaxed); }
        // The largest sample of the output / of the side chain (after Gain) since the last call, for the lamps.
        float takeOutputPeak()    { return outPeak.exchange (0.0f, std::memory_order_relaxed); }
        float takeSidechainPeak() { return scPeak.exchange (0.0f, std::memory_order_relaxed); }

        int oversamplingFactor() const { return factor; }
        double latencySamples() const { return decim[0][decimIdx].latency(); }
        static int factorFor (int quality) { return quality == 0 ? 2 : (quality == 2 ? 8 : 4); }
        // How many voices the current settings allow (Mono and Drone: 1).
        int voiceLimit() const;
        // How many voices are running now (sounding, releasing, or kept running for the panel).
        int runningVoices() const { return running; }

        // The scope. While the panel is open (setScopeActive (true)) the newest voice keeps running, silently, when no
        // note is held, so the panel always shows the wave and the notes. scopeCopy runs on the panel's thread: it
        // copies 'n' samples (n <= kScopeSize), oldest first, ending at position 'end' (scopePosition(); -1 = newest).
        void setScopeActive (bool on) { scopeActive.store (on, std::memory_order_relaxed); }
        int scopePosition() const { return scopeWrite.load (std::memory_order_acquire); }
        void scopeCopy (int which, float* dst, int n, int end = -1) const;

    private:
        struct Smooth
        {
            float v = 0.0f, coef = 0.0f;
            // (lands exactly on the target once it is close, so a knob at an end really is at that end)
            float next (float target) { v += coef * (target - v); if (std::fabs (target - v) < 1.0e-6f) v = target; return v; }
        };

        // ADSR, copied from COMPLICATOR (one per voice).
        struct Envelope
        {
            enum Stage { Idle, Attack, Decay, Sustain, Release };
            Stage stage = Idle;
            float level = 0.0f;
            void gateOn()  { stage = Attack; }
            void gateOff() { if (stage != Idle) stage = Release; }
            float next (float attackStep, float decayCoef, float sustain, float releaseCoef);
        };

        // The diatonic chord of a voice, worked out again only when something it depends on changes.
        struct ChordCache { int key[7] = { -1, -1, -1, -1, -1, -1, -1 }; tables::Chord chord; };

        // Cache for the Snap / Scale search (it only reruns when its inputs change).
        struct QCache { float coarse = 1.0e9f; int base = -1, snap = -1, scale = -1, key = -1; float result = 0.0f; };

        // One patched input: when its choice changes, it cross-fades from the old source to the new one.
        struct Route { int now = 0, before = 0; float fade = 1.0f; };

        struct Voice
        {
            Ramp ramp[kNumOsc];              // oscillator 1 as a ramp, and oscillators 2 to 4
            Ramp subSaw;                     // oscillator 1 as a falling saw an octave down
            Core subPulse;                   // oscillator 1 as a square or pulse an octave down
            Core source;
            bool subSawOn = false, subPulseOn = false, rampOn = true;
            QCache q;
            ChordCache chord;
            Envelope env;
            float envPrev = 0.0f;            // the envelope one project-rate sample ago (as a patch source it is smooth)
            float vel = 1.0f, velNow = 1.0f; // velocity, and the same gently reaching it (as a patch source)
            float amp = 0.0f;                // the voice's loudness, gently following the envelope (no clicks)
            bool gate = false;
            unsigned age = 0;                // when it was last started (higher = newer)

            int note[kNumOsc] = { 48, 48, 48, 48 };      // the key each oscillator plays (all the same, or a chord)
            bool released[kNumOsc] = {};                 // chord notes: this oscillator's key was let go
            float keep[kNumOsc] = { 1, 1, 1, 1 };        // ... and how much of it is still there
            float level[kNumOsc] = {};                   // mix profile level, gently followed
            double pitch[kNumOsc] = { 48, 48, 48, 48 };  // glide: the note the oscillator is at
            float shift[kNumOsc] = {};                   // offset or chord interval, gently followed (semitones)
            bool fresh = true;                           // not yet run since it started: nothing to follow from
            bool played = false;                         // has had a note (so there is something to glide from)
            float lastMix = 0.0f, lastSource = 0.0f;
            double trigPhase = 0.0;

            // Stealing: the voice fades out over a few milliseconds, then starts the waiting note or chord.
            bool stealing = false;
            float fade = 1.0f;
            bool pendingValid = false;
            int pendingNote[kNumOsc] = {};
            float pendingVel = 1.0f;
        };

        float quantizedCoarse (QCache& q, float coarse, int baseNote) const;
        void startVoice (int v, const int notes[kNumOsc], float vel);
        int pickVoice (int limit) const;
        void assign (Voice& V, const int notes[kNumOsc]);
        void setFactor (int f);
        float lfoRaw() const;
        void releaseAll();
        void checkNotesMode();
        const tables::Chord& chordFor (Voice& V, int degreeShift) const;

        Params params;
        double sr = 48000.0, osRate = 192000.0;
        int factor = 4, decimIdx = 1;
        float qGain = 1.0f, qStep = 0.01f;           // fade out / in around a change of quality
        int qHold = 0;                               // stay silent while the new filter fills (no click)
        float stealStep = 0.01f;                     // fade out of a stolen voice (about 3 ms)
        float routeStep = 0.01f;                     // cross-fade of a changed patch, FM type or sub mode (about 6 ms)

        Voice voices[kMaxVoices];
        unsigned ageCounter = 0;
        int shownVoice = 0;
        int running = 0;
        int lastLimit = 4;
        bool lastChordNotes = false;
        int noteStack[128] = {};                     // Mono / Drone: held notes, newest last
        int stackSize = 0;
        bool heldKey[128] = {};                      // chord notes: the keys down now
        int heldCount = 0;
        int chordVoice = -1;                         // chord notes: the voice playing the held chord
        float wheel = 0.0f, touch = 0.0f, bendTarget = 0.0f;

        Route rFm, rPwm, rCtrl;
        float fmExp = 0.0f;                          // 0 = linear FM .. 1 = exponential (cross-faded)
        float wRamp = 1.0f, wSaw = 0.0f, wPulse = 0.0f, wAuto = 0.0f;   // oscillator 1's sub mode (cross-faded)

        // The LFO and the automatic PWM's triangle (shared by all voices, free running)
        double lfoPos = 0.0, pwmPos = 0.0;
        float lfoSmoothed = 0.0f, lfoLast = 0.0f, lfoCoef = 1.0f, lfoHeld = 0.0f;
        uint32_t lfoRng = 0x2545F491u;
        float scHist[4] = {};

        Decimator decim[2][3];                       // left and right, for 2x, 4x and 8x (a change allocates nothing)
        float dcX[2] = {}, dcY[2] = {}, dcCoef = 0.9995f;
        int silentFor = 0;                           // samples with no voice running (the filter is then skipped)
        int stereoFor = 0;                           // samples left for which the two sides still differ

        Smooth sCoarse, sFine, sDetune[3], sScan, sGlobal, sPwmDepth, sFmDepth, sPwmAmount, sCtrlAmount;
        Smooth sSrcFine, sScGain, sSpread, sVolume, sBend, sWheel, sTouch;
        float velCoef = 0.01f, ampCoef = 0.02f, levelCoef = 0.02f, shiftCoef = 0.02f, keepCoef = 0.01f;

        std::atomic<float> aLevel[kNumOsc], aPitch[kNumOsc];
        std::atomic<float> aScan { 0.0f }, aGlobal { 1.0f }, aDuty { 0.5f }, aCoarse { 0.0f };
        std::atomic<int> aOffset { 0 }, aDegree { 0 };
        std::atomic<float> aLfoPhase { 0.0f }, aLfoValue { 0.0f };
        std::atomic<float> outPeak { 0.0f }, scPeak { 0.0f };
        std::atomic<bool> scopeActive { false };
        std::array<std::atomic<float>, kScopeSize> scopeBuf[kNumScopes];
        std::atomic<int> scopeWrite { 0 };
    };
} // namespace swarmulator
