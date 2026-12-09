// Swarmulator engine: the sawtooth oscillators. Taken from COMPLICATOR's Osc A (by way of Triune, TESALATOR and
// TONALATOR). Original code.
//
// Two forms of the same oscillator:
//   Core  a phase that rises from 0 to 1 and jumps back, with sine, triangle, ramp (rising sawtooth) and pulse read
//         from it. Used for oscillator 1's square / PWM sub modes and for the Source oscillator.
//   Ramp  only the ramp of Core, for a phase that only runs forwards. Four of these run in every voice, so it leaves
//         out everything a plain ramp never needs. The engine test checks that it gives exactly what Core gives.
// Every jump is smoothed (see Blep.h). Both run at the oversampled rate.

#pragma once
#include "Blep.h"

namespace swarmulator
{
    struct CoreOut { float sine = 0, tri = 0, saw = 0, pulse = 0; };

    // Bits of the 'use' mask.
    enum { UseSine = 1, UseTri = 2, UseSaw = 4, UsePulse = 8, UseAll = 15 };

    // Core's ramp alone (inc >= 0 and below 1).
    class Ramp
    {
    public:
        void setPhase (double phase) { p = phase; b.reset ((float) (2.0 * p - 1.0)); }
        void stale() { b.reset ((float) (2.0 * p - 1.0)); }
        double phase() const { return p; }

        float next (double inc)
        {
            const double pb = p + inc;
            if (pb >= 1.0 && inc > 0.0)
            {
                float d = 1.0f - (float) ((1.0 - p) / inc);
                d = d < 0.0f ? 0.0f : (d >= 1.0f ? 0.99999f : d);
                b.step (-2.0f, d);
                p = pb - 1.0;
            }
            else
                p = pb;
            return b.push ((float) (2.0 * p - 1.0));
        }

    private:
        double p = 0.0;
        BlepOut b { -1.0f };
    };

    class Core
    {
    public:
        void reset();

        // inc: phase change per (oversampled) sample; negative runs backwards (through-zero FM).
        // duty: 0..1. resetAt: < 0 for no hard sync in this sample, otherwise how long ago the reset happened (0..1).
        // Returns < 0, or how long ago the phase wrapped round (a new cycle: what hard sync listens to).
        // use: which outputs to compute (UseSine | ...); an output not computed comes out as 0.
        float process (double inc, float duty, float resetAt, CoreOut& out, int use = UseAll);

        double phase() const { return p; }
        void setPhase (double phase) { reset(); p = phase; lastUse = 0; }
        // Call when the oscillator has not been run for a while: its smoothing then starts clean.
        void stale() { lastUse = 0; pulseIssued = 0.0f; }

    private:
        void segment (double pa, double inc, float t0, float t1, float duty, bool pulseOn, float& wrapAt, int use);

        double p = 0.0;
        BlepOut bSine, bTri, bSaw, bPulse;
        // Audio-rate PWM can move the pulse edge past the phase without the phase crossing it. These two catch such
        // jumps: the pulse as the last sample saw it, and the sum of the jumps already smoothed this sample.
        float lastPulse = 1.0f, pulseIssued = 0.0f;
        int lastUse = UseAll;     // the outputs computed in the previous sample
    };
} // namespace swarmulator
