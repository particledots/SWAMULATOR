// Swarmulator engine: every setting the engine reads. Plain values, no plugin code.
//
// The list matches the plugin's full control list, which is fixed from the first build (0.1.0) so that saved projects
// never change. The order of every menu below is part of that list.

#pragma once

namespace swarmulator
{
    constexpr int kMaxVoices = 8;
    constexpr int kNumOsc = 4;

    // What oscillator 1 plays. Oscillators 2 to 4 are always ramps.
    enum SubMode { SubRamp = 0, SubSaw = 1, SubSquare = 2, SubPwm = 3 };

    // The seven mix profiles of the "smart" mixer (see Tables.h).
    enum Profile { ProfCascade = 0, ProfBasicVca, ProfArpeggiator, ProfSubtraction, ProfOddsEvens, ProfSmartPairs,
                   ProfConstantRoot, kNumProfiles };

    constexpr int kNumOffsets = 19;       // the Intervallic Offset steps, 0 (all unison) .. 18

    // Diatonic mode.
    enum ChordScale { ChordMajor = 0, ChordMinor = 1, ChordKeyScale = 2 };
    constexpr int kDegreeFromKey = 0;     // Chord Degree: 0 = from the key, 1..7 = I..VII
    enum Voicing { VoiceClose = 0, VoiceDrop2 = 1, VoiceDrop3 = 2, VoiceOpen = 3 };

    // How notes are shared out: one note drives all four oscillators, or the held notes get one oscillator each.
    enum NotesMode { NotesSuperSaw = 0, NotesChord = 1 };

    enum FmType { FmLinear = 0, FmExponential = 1 };

    // Waves of the Source oscillator (the built-in oscillator that is only ever used as a source).
    enum SourceWave { SourceSine = 0, SourceTri = 1, SourceSaw = 2, SourceSquare = 3 };

    // The patch list: what can feed the FM, PWM and CTRL inputs (one source each).
    enum Patch
    {
        PatOff = 0, PatSource, PatSidechain, PatLfo, PatEnvelope, PatVelocity, PatModWheel, PatAftertouch, PatMix,
        kNumPatch
    };

    // What the CTRL input moves.
    enum CtrlTo { CtrlScan = 0, CtrlOffset = 1, CtrlGlobal = 2, CtrlDegree = 3 };

    enum LfoWave { LfoSine = 0, LfoTri = 1, LfoRampUp = 2, LfoRampDown = 3, LfoSquare = 4, LfoRandom = 5 };
    enum AmpMode { AmpEnv = 0, AmpDrone = 1 };

    // The Source oscillator's frequency as a multiple of the note.
    constexpr int kNumRatios = 16;
    constexpr float kRatios[kNumRatios] = { 0.25f, 0.5f, 1.0f, 1.41f, 1.5f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 11.0f, 16.0f };
    constexpr int kRatioOne = 2;      // the entry "1"

    // In the order of the control list.
    struct Params
    {
        float coarse = 0.0f;                          // semitones, -48..+48 (Pitch Snap / Scale applied by the engine)
        float fine = 0.0f;                            // semitones, -1..+1
        int subMode = SubRamp;
        float detune[3] = { 8.0f, -11.0f, 14.0f };    // cents, -100..+100, of oscillators 2, 3, 4
        int profile = ProfCascade;
        float scan = 0.0f;                            // 0..1 along the mix profile
        int offset = 0;                               // 0..18
        float globalDetune = 1.0f;                    // 0..1: how much of the offset's intervals is used
        bool diatonic = false;
        int chordScale = ChordMajor;
        int chordDegree = kDegreeFromKey;
        int voicing = VoiceClose;
        int notes = NotesSuperSaw;
        float pwmRate = 0.7f;                         // Hz, the automatic PWM of sub mode 4
        float pwmDepth = 0.7f;                        // 0..1: 1 = the width swings from 0% to 100%
        int fmFrom = PatLfo;
        float fmDepth = 0.0f;                         // 0..1
        int fmType = FmLinear;
        int pwmFrom = PatLfo;
        float pwmAmount = 0.0f;                       // -1..+1
        int ctrlFrom = PatEnvelope;
        float ctrlAmount = 0.0f;                      // -1..+1 (the attenuverter)
        int ctrlTo = CtrlScan;
        int srcRatio = kRatioOne;                     // index into kRatios
        float srcFine = 0.0f;                         // semitones, -1..+1
        int srcWave = SourceSine;
        bool srcKeys = true;                          // follows the notes (off: ratio x MIDI note 48)
        float lfoRate = 5.0f;                         // Hz
        int lfoWave = LfoTri;
        float scGain = 0.0f;                          // dB, 0..+24
        float spread = 0.0f;                          // 0..1: 0 = mono
        float volume = 0.6f;                          // 0..1
        float envAttack = 0.15f, envDecay = 0.55f, envSustain = 0.7f, envRelease = 0.5f;   // 0..1 each
        float velocity = 0.5f;                        // 0..1: how much the velocity changes the loudness
        int ampMode = AmpEnv;
        int voices = 3;                               // menu index: 0 = Mono, 1..7 = 2..8 voices
        float glide = 0.0f;                           // 0 = off, up to about 2 s
        int snap = 0;                                 // 0 Off, 1 Semitones, 2 Steps
        int scale = 0;                                // 0 Off, 1..28
        int key = 0;                                  // 0 = C .. 11 = B
        int quality = 1;                              // 0 = 2x, 1 = 4x, 2 = 8x oversampling
    };

    // True if anything is patched from this source (the panel dims a section nothing is patched from).
    inline bool isPatched (const Params& p, int source)
    {
        return p.fmFrom == source || p.pwmFrom == source || p.ctrlFrom == source;
    }

    // Is each held key one note of the chord (rather than a whole voice)? Diatonic mode overrides the Notes switch.
    inline bool usesChordNotes (const Params& p) { return ! p.diatonic && p.notes == NotesChord; }
} // namespace swarmulator
