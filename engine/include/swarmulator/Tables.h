// Swarmulator engine: the module's fixed tables, read from the saïch manual's pictures, and the chord rules.
// Header only. Original code; the "borrowed chord" rule for notes outside a key is Continuo's.

#pragma once
#include "Params.h"
#include "Scales.h"
#include <cmath>

namespace swarmulator
{
namespace tables
{
    // ---------------------------------------------------------------------------------------------- Intervallic Offset

    // Semitones added to oscillators 2, 3 and 4 at each step. Oscillator 1 never moves.
    // R = unison, O = an octave up, F = a perfect fifth up, Q = a perfect fourth down.
    constexpr int R = 0, O = 12, F = 7, Q = -5;
    constexpr int kOffsets[kNumOffsets][3] =
    {
        { R, R, R }, { R, R, O }, { R, R, F }, { R, R, Q }, { R, O, Q }, { R, F, Q }, { F, O, Q }, { R, O, R },
        { R, F, R }, { R, Q, R }, { O, Q, R }, { F, Q, R }, { O, Q, F }, { O, R, R }, { F, R, R }, { Q, R, R },
        { Q, R, O }, { Q, R, F }, { Q, F, O },
    };

    // ---------------------------------------------------------------------------------------------- mix profiles

    // A profile is a row of points along the scan; at each point some oscillators are fully on (bit 0 = oscillator 1).
    // Between two points an oscillator that stays on stays on, one that comes or goes follows an equal-power curve.
    struct MixPoints { int count; unsigned mask[7]; };
    constexpr unsigned o1 = 1, o2 = 2, o3 = 4, o4 = 8, all = 15, none = 0;
    constexpr MixPoints kCascade       { 6, { all, o1, o2, o3, o4, none } };
    constexpr MixPoints kSubtraction   { 5, { all, o1 | o2 | o3, o1 | o2, o1, none } };
    constexpr MixPoints kOddsEvens     { 3, { o1 | o3, all, o2 | o4 } };
    constexpr MixPoints kSmartPairs    { 7, { none, o1 | o4, o1 | o3, all, o2 | o4, o2 | o3, none } };
    constexpr MixPoints kConstantRoot  { 4, { o1 | o2, o1 | o3, o1 | o4, o1 | o2 } };

    // The level (0..1) of each of the four oscillators at 'scan' (0..1) of a profile.
    inline void mixLevels (int profile, float scan, float level[kNumOsc])
    {
        scan = scan < 0.0f ? 0.0f : (scan > 1.0f ? 1.0f : scan);
        if (profile == ProfBasicVca)
        {
            for (int o = 0; o < kNumOsc; ++o) level[o] = scan;
            return;
        }
        if (profile == ProfArpeggiator)
        {
            const int on = scan >= 0.75f ? 3 : (int) (scan * 4.0f);
            for (int o = 0; o < kNumOsc; ++o) level[o] = o == on ? 1.0f : 0.0f;
            return;
        }
        const MixPoints& m = profile == ProfSubtraction ? kSubtraction
                           : profile == ProfOddsEvens ? kOddsEvens
                           : profile == ProfSmartPairs ? kSmartPairs
                           : profile == ProfConstantRoot ? kConstantRoot : kCascade;
        const float x = scan * (float) (m.count - 1);
        int i = (int) x;
        if (i > m.count - 2) i = m.count - 2;
        const float t = x - (float) i;
        const unsigned a = m.mask[i], b = m.mask[i + 1];
        // sin and cos of the way along, worked out once
        const float angle = 1.57079632679f * t;
        const float up = t <= 0.0f ? 0.0f : (t >= 1.0f ? 1.0f : std::sin (angle));
        const float down = t <= 0.0f ? 1.0f : (t >= 1.0f ? 0.0f : std::cos (angle));
        for (int o = 0; o < kNumOsc; ++o)
        {
            const bool was = (a >> o) & 1u, is = (b >> o) & 1u;
            level[o] = was == is ? (was ? 1.0f : 0.0f) : (is ? up : down);
        }
    }

    // ---------------------------------------------------------------------------------------------- diatonic chords

    inline int wrap12 (int n) { n %= 12; return n < 0 ? n + 12 : n; }

    // The notes of a scale mask in order; returns how many.
    inline int scaleNotes (int mask, int out[12])
    {
        int n = 0;
        for (int s = 0; s < 12; ++s) if ((mask >> s) & 1) out[n++] = s;
        return n;
    }

    // The chord on scale degree 'degree' (0 = I): the degree's note, then every other note of the scale above it, as
    // semitones above that note. For a seven-note scale these are the diatonic seventh chords.
    inline void chordOnDegree (int mask, int degree, int out[4])
    {
        int notes[12];
        const int n = scaleNotes (mask, notes);
        degree %= n; if (degree < 0) degree += n;
        for (int k = 0; k < 4; ++k)
        {
            const int step = degree + 2 * k;
            out[k] = notes[step % n] + 12 * (step / n) - notes[degree];
        }
    }

    inline int degreeOf (int mask, int pitchClass)
    {
        int notes[12];
        const int n = scaleNotes (mask, notes);
        for (int i = 0; i < n; ++i) if (notes[i] == pitchClass) return i;
        return -1;
    }

    inline int maskOf (const int* notes7)
    {
        int m = 0;
        for (int i = 0; i < 7; ++i) m |= 1 << notes7[i];
        return m;
    }

    // The 14 modes of the major and the harmonic minor scale (Continuo's list and order).
    inline int modeMask (int mode)
    {
        static constexpr int major[7] = { 0, 2, 4, 5, 7, 9, 11 }, harmonic[7] = { 0, 2, 3, 5, 7, 8, 11 };
        const int* parent = mode < 7 ? major : harmonic;
        const int start = mode % 7;
        int s[7];
        for (int i = 0; i < 7; ++i) s[i] = wrap12 (parent[(start + i) % 7] - parent[start]);
        return maskOf (s);
    }
    constexpr int kModeMajor = 0, kModeMinor = 5;      // Ionian, Aeolian

    // Continuo's rule for a note outside the mode: it borrows from the nearest mode on the same key that contains it
    // (fewest notes different; on a tie the earlier one).
    inline int borrowedMode (int mode, int pitchClass)
    {
        const int home = modeMask (mode);
        if ((home >> pitchClass) & 1) return mode;
        int best = mode, bestDist = 99;
        for (int other = 0; other < 14; ++other)
        {
            const int m = modeMask (other);
            if (((m >> pitchClass) & 1) == 0) continue;
            int diff = m ^ home, dist = 0;
            while (diff != 0) { dist += diff & 1; diff >>= 1; }
            if (dist < bestDist) { bestDist = dist; best = other; }
        }
        return best;
    }

    // The nearest note of the mask (relative to 'key'); ties go down.
    inline int snapToMask (int note, int key, int mask)
    {
        if ((mask & 0xFFF) == 0) return note;
        for (int d = 0; d < 12; ++d)
        {
            if ((mask >> wrap12 (note - d - key)) & 1) return note - d;
            if ((mask >> wrap12 (note + d - key)) & 1) return note + d;
        }
        return note;
    }

    // Close, Drop 2, Drop 3 and Open as the manual prints them, from a chord's root, third, fifth and seventh.
    inline void voiceChord (int voicing, const int close[4], int out[4])
    {
        const int r = close[0], t = close[1], f = close[2], s = close[3];
        switch (voicing)
        {
            case VoiceDrop2: out[0] = r; out[1] = f; out[2] = s;      out[3] = t + 12; return;
            case VoiceDrop3: out[0] = r; out[1] = s; out[2] = t + 12; out[3] = f + 12; return;
            case VoiceOpen:  out[0] = r; out[1] = f; out[2] = t + 12; out[3] = s + 12; return;
            case VoiceClose:
            default:         out[0] = r; out[1] = t; out[2] = f;      out[3] = s;      return;
        }
    }

    struct Chord
    {
        int root = 48;                 // the note oscillator 1 plays
        int degree = 0;                // the degree whose chord shape is used (0 = I), or -1 for a borrowed chord
        int close[4] = { 0, 4, 7, 11 };
        int pitch[4] = { 48, 52, 55, 59 };   // what the four oscillators play, after the voicing
    };

    // The chord a key plays. degreeShift: what the CTRL input adds to the degree.
    inline Chord diatonicChord (int note, int chordScale, int chordDegree, int degreeShift, int voicing, int scaleMenu, int key)
    {
        Chord c;
        int mask = modeMask (chordScale == ChordMinor ? kModeMinor : kModeMajor);
        const bool keyScale = chordScale == ChordKeyScale;
        if (keyScale)
        {
            const int m = scales::maskFor (scaleMenu);
            if (m != 0 && m != 0xFFF) mask = m;          // Off and Chromatic: major
        }
        // With Key + Scale, a key outside the scale moves to the nearest note of it.
        c.root = keyScale ? snapToMask (note, key, mask) : note;
        const int pc = wrap12 (c.root - key);
        int notes[12];
        const int count = scaleNotes (mask, notes);
        const int own = degreeOf (mask, pc);

        if (chordDegree == kDegreeFromKey && degreeShift == 0 && own < 0)
        {
            // outside the key (Major / Minor): the borrowed chord
            const int from = borrowedMode (chordScale == ChordMinor ? kModeMinor : kModeMajor, pc);
            chordOnDegree (modeMask (from), degreeOf (modeMask (from), pc), c.close);
            c.degree = -1;
        }
        else
        {
            int d = chordDegree == kDegreeFromKey ? own : chordDegree - 1;
            if (d < 0)                                    // outside the key, moved by CTRL: count from the degree below
                for (int back = 1; back < 12 && d < 0; ++back) d = degreeOf (mask, wrap12 (pc - back));
            d += degreeShift;
            const int top = (count < 7 ? count : 7) - 1;
            if (degreeShift != 0) d = d < 0 ? 0 : (d > top ? top : d);
            else d %= count;
            c.degree = d;
            chordOnDegree (mask, d, c.close);
        }
        int voiced[4];
        voiceChord (voicing, c.close, voiced);
        for (int k = 0; k < 4; ++k) c.pitch[k] = c.root + voiced[k];
        return c;
    }

    // ---------------------------------------------------------------------------------------------- shared chords

    // Chord notes: the held keys, lowest first, onto oscillators 1 to 4. Fewer than four: the spare oscillators double
    // the lowest. More than four: the lowest and the three highest.
    inline void shareNotes (const bool held[128], int out[4])
    {
        int list[128], n = 0;
        for (int k = 0; k < 128; ++k) if (held[k]) list[n++] = k;
        if (n == 0) return;
        for (int o = 0; o < 4; ++o) out[o] = list[0];
        if (n <= 4)
            for (int o = 0; o < n; ++o) out[o] = list[o];
        else
            for (int o = 1; o < 4; ++o) out[o] = list[n - 4 + o];
    }
} // namespace tables
} // namespace swarmulator
