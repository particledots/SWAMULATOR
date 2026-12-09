// Swarmulator engine: the factory presets (the Preset menu). Plain C++, no plugin code. Header only.
//
// Entry 0 is Init (every control at its default). Entries 1..6 remake the six patch examples of the module's manual
// (pages 24 to 31) with what SWARMULATOR has: there is no filter, the amp envelope plays the part of the envelope
// generator and VCA, the keys are the sequencer, and a held chord (from Continuo, say) is the quad quantiser. The rest
// are my own designs. Entries are only ever added at the END of the list: the Preset menu's choice is saved with a
// project, so the order of existing entries must never change.
//
// A preset sets every control that makes the sound (each one it does not mention goes back to its default). It never
// changes Pitch Snap, Scale, Key or Quality: those are the player's own set-up and stay as they are. No preset needs
// the side chain or any other setting in Logic.
//
// Level matched: each preset's Volume is chosen so one note (C4, velocity 100) plays about as loud as Init (the engine
// test checks it at several notes, sample rates and qualities). Struck sounds are matched on the start of the note.

#pragma once
#include "Params.h"

namespace swarmulator
{
namespace presets
{
    constexpr int kNumPresets = 15;      // Init + 6 from the manual + 8 of my own
    constexpr int kNumManual = 6;        // entries 1..6

    inline const char* name (int i)
    {
        static const char* const names[kNumPresets] = {
            "Init",
            "East Coast Synth Voice", "East Coast Bass Voice", "Chord Vibrato", "Basic VCA", "Arpeggiator", "Tensions",
            "Wide Swarm Lead", "Slow Tide Pad", "Falling Sub Bass", "PWM Strings", "Diatonic Keys", "Wheel Offsets",
            "FM Metal Pluck", "Wandering Drone" };
        return (i >= 0 && i < kNumPresets) ? names[i] : "";
    }

    // Init: exactly the defaults (Params() is the first-load sound, the same values as the plugin's control defaults).
    inline Params init() { return Params(); }

    inline Params get (int i)
    {
        Params p = init();
        if (i <= 0 || i >= kNumPresets) return p;
        auto detune = [&p] (float two, float three, float four) { p.detune[0] = two; p.detune[1] = three; p.detune[2] = four; };
        auto env = [&p] (float a, float d, float s, float r) { p.envAttack = a; p.envDecay = d; p.envSustain = s; p.envRelease = r; };
        auto ctrl = [&p] (int from, int to, float amount) { p.ctrlFrom = from; p.ctrlTo = to; p.ctrlAmount = amount; };

        switch (i)
        {
            case 1:   // East Coast Synth Voice (manual, page 24): all four voices (Cascade, fully left), 2 to 4 chorusing
                      // gently against voice 1. (The module's patch also runs through a filter, which SWARMULATOR has not.)
                detune (6.0f, -7.0f, 11.0f);
                env (0.18f, 0.62f, 0.55f, 0.50f);
                p.volume = 0.6751f;
                break;

            case 2:   // East Coast Bass Voice (page 26): offsets with a fifth up and a fourth down, Global Detune fully
                      // right, a sub mode for the low end.
                p.subMode = SubSquare;
                p.offset = 5; p.globalDetune = 1.0f;
                detune (4.0f, -6.0f, 7.0f);
                p.voices = 0; p.glide = 0.30f;
                env (0.05f, 0.58f, 0.55f, 0.40f);
                p.volume = 0.6157f;
                break;

            case 3:   // Chord Vibrato (page 28): an intervallic chord, a triangle LFO of 5 Hz into linear FM, just a little.
                p.offset = 6;
                detune (3.0f, -4.0f, 5.0f);
                p.fmFrom = PatLfo; p.fmDepth = 0.065f; p.fmType = FmLinear;
                p.lfoWave = LfoTri; p.lfoRate = 5.0f;
                env (0.40f, 0.60f, 0.75f, 0.58f);
                p.volume = 0.5871f;
                break;

            case 4:   // Basic VCA (page 29): the Basic VCA profile fully left (silent), the envelope opening it through CTRL.
                p.profile = ProfBasicVca; p.scan = 0.0f;
                ctrl (PatEnvelope, CtrlScan, 1.0f);
                env (0.12f, 0.64f, 0.60f, 0.58f);
                p.volume = 0.8365f;
                break;

            case 5:   // Arpeggiator (page 30): the Arpeggiator profile, a triangle LFO into CTRL, so the voices take
                      // turns up and down. (The LFO swings both ways, so the scan sits in the middle.) Ramp up on the LFO
                      // goes only up, ramp down only down.
                p.profile = ProfArpeggiator; p.scan = 0.5f;
                p.lfoWave = LfoTri; p.lfoRate = 1.4f;
                ctrl (PatLfo, CtrlScan, 1.0f);
                p.offset = 6;
                detune (0.0f, 0.0f, 0.0f);
                env (0.05f, 0.60f, 0.80f, 0.45f);
                p.volume = 0.8011f;
                break;

            case 6:   // Tensions (page 31): hold a chord (from Continuo, say): each note gets its own oscillator, and the
                      // intervallic offset turns the chord into one with tensions.
                p.notes = NotesChord;
                p.offset = 5;
                detune (5.0f, -6.0f, 8.0f);
                env (0.30f, 0.62f, 0.70f, 0.58f);
                p.volume = 0.6113f;
                break;

            case 7:   // Wide Swarm Lead: the four far apart and spread across the speakers.
                detune (19.0f, -23.0f, 31.0f);
                p.spread = 0.85f;
                env (0.10f, 0.60f, 0.70f, 0.50f);
                p.volume = 0.6019f;
                break;

            case 8:   // Slow Tide Pad: odd and even voices trading places, very slowly.
                p.profile = ProfOddsEvens; p.scan = 0.5f;
                p.lfoWave = LfoSine; p.lfoRate = 0.12f;
                ctrl (PatLfo, CtrlScan, 0.9f);
                p.offset = 7;
                detune (7.0f, -9.0f, 12.0f);
                p.spread = 0.7f;
                env (0.68f, 0.70f, 0.80f, 0.72f);
                p.volume = 0.6154f;
                break;

            case 9:   // Falling Sub Bass: voice 1 as a falling saw an octave down; the envelope lets the others in at the
                      // start of each note.
                p.subMode = SubSaw;
                p.profile = ProfSubtraction; p.scan = 0.55f;
                ctrl (PatEnvelope, CtrlScan, -0.45f);
                detune (6.0f, -8.0f, 9.0f);
                p.coarse = -12.0f;
                p.voices = 0; p.glide = 0.35f;
                env (0.02f, 0.60f, 0.65f, 0.40f);
                p.volume = 0.6746f;
                break;

            case 10:  // PWM Strings: voice 1 pulsing an octave down with the automatic PWM.
                p.subMode = SubPwm; p.pwmRate = 0.45f; p.pwmDepth = 0.75f;
                detune (9.0f, -12.0f, 15.0f);
                p.offset = 7;
                p.spread = 0.6f;
                env (0.55f, 0.65f, 0.80f, 0.64f);
                p.volume = 0.5316f;
                break;

            case 11:  // Diatonic Keys: one key, one seventh chord (Drop 2) in the key set by the Key menu.
                p.diatonic = true; p.chordScale = ChordMajor; p.voicing = VoiceDrop2;
                detune (4.0f, -5.0f, 6.0f);
                p.spread = 0.35f;
                env (0.12f, 0.66f, 0.45f, 0.56f);
                p.volume = 0.7535f;
                break;

            case 12:  // Wheel Offsets: the mod wheel steps through all the intervallic offsets.
                ctrl (PatModWheel, CtrlOffset, 1.0f);
                detune (5.0f, -7.0f, 9.0f);
                env (0.15f, 0.60f, 0.70f, 0.52f);
                p.volume = 0.6034f;
                break;

            case 13:  // FM Metal Pluck: the Source oscillator at 3.5 times the note into linear FM, struck.
                p.fmFrom = PatSource; p.fmDepth = 0.36f;
                p.srcRatio = 8;
                detune (3.0f, -3.0f, 4.0f);
                env (0.0f, 0.70f, 0.0f, 0.62f);
                p.volume = 0.7875f;
                break;

            case 14:  // Wandering Drone: sounds without a note; a slow random LFO walks the offsets about.
                p.ampMode = AmpDrone;
                p.coarse = -12.0f;
                p.lfoWave = LfoRandom; p.lfoRate = 0.35f;
                ctrl (PatLfo, CtrlOffset, 0.7f);
                p.offset = 7;
                detune (8.0f, -10.0f, 13.0f);
                p.spread = 0.8f;
                p.glide = 0.6f;
                p.volume = 0.4766f;
                break;

            default:
                break;
        }
        return p;
    }
} // namespace presets
} // namespace swarmulator
