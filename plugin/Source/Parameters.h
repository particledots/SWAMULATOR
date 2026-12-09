// Every control of SWARMULATOR, as Logic sees it.
//
// IMPORTANT: these ids, their order, ranges and menu lists are fixed from the first build (0.1.0) and must never
// change. Saved projects and automation refer to them.
// If something must be added one day, add it at the END with ParameterID version 2.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace SwParams
{
    // Tuning and the four oscillators
    inline constexpr const char* coarse       = "coarse";
    inline constexpr const char* fine         = "fine";
    inline constexpr const char* subMode      = "subMode";
    inline constexpr const char* detune2      = "detune2";
    inline constexpr const char* detune3      = "detune3";
    inline constexpr const char* detune4      = "detune4";
    // The mixer and the offset
    inline constexpr const char* profile      = "mixProfile";
    inline constexpr const char* scan         = "mixScan";
    inline constexpr const char* offset       = "offset";
    inline constexpr const char* globalDetune = "globalDetune";
    // Diatonic chords, and how notes are shared out
    inline constexpr const char* diatonic     = "diatonic";
    inline constexpr const char* chordScale   = "chordScale";
    inline constexpr const char* chordDegree  = "chordDegree";
    inline constexpr const char* voicing      = "voicing";
    inline constexpr const char* notes        = "notes";
    // Automatic PWM of sub mode 4
    inline constexpr const char* pwmRate      = "autoPwmRate";
    inline constexpr const char* pwmDepth     = "autoPwmDepth";
    // The three inputs
    inline constexpr const char* fmFrom       = "fmFrom";
    inline constexpr const char* fmDepth      = "fmDepth";
    inline constexpr const char* fmType       = "fmType";
    inline constexpr const char* pwmFrom      = "pwmFrom";
    inline constexpr const char* pwmAmount    = "pwmAmount";
    inline constexpr const char* ctrlFrom     = "ctrlFrom";
    inline constexpr const char* ctrlAmount   = "ctrlAmount";
    inline constexpr const char* ctrlTo       = "ctrlTo";
    // Source oscillator
    inline constexpr const char* srcRatio     = "srcRatio";
    inline constexpr const char* srcFine      = "srcFine";
    inline constexpr const char* srcWave      = "srcWave";
    inline constexpr const char* srcKeys      = "srcKeys";
    // LFO and side chain
    inline constexpr const char* lfoRate      = "lfoRate";
    inline constexpr const char* lfoWave      = "lfoWave";
    inline constexpr const char* scGain       = "scGain";
    // Output
    inline constexpr const char* spread       = "spread";
    inline constexpr const char* volume       = "volume";
    // Amp
    inline constexpr const char* envAttack    = "envAttack";
    inline constexpr const char* envDecay     = "envDecay";
    inline constexpr const char* envSustain   = "envSustain";
    inline constexpr const char* envRelease   = "envRelease";
    inline constexpr const char* velocity     = "velocity";
    inline constexpr const char* ampMode      = "ampMode";
    // Playing
    inline constexpr const char* voices       = "voices";
    inline constexpr const char* glide        = "glide";
    inline constexpr const char* pitchSnap    = "pitchSnap";
    inline constexpr const char* pitchScale   = "pitchScale";
    inline constexpr const char* pitchKey     = "pitchKey";
    inline constexpr const char* quality      = "quality";

    // The Detune knobs of oscillators 2, 3, 4.
    inline constexpr const char* detune[3] = { detune2, detune3, detune4 };

    juce::StringArray patchChoices();       // what can feed FM, PWM and CTRL (enum swarmulator::Patch)
    juce::StringArray ratioChoices();       // the Source oscillator's ratios
    juce::StringArray profileChoices();     // the seven mix profiles
    juce::StringArray subModeChoices();     // oscillator 1's four sub modes

    // The knob ranges that are not straight lines.
    juce::NormalisableRange<float> lfoRateRange();      // 0.02 .. 30 Hz
    juce::NormalisableRange<float> pwmRateRange();      // 0.05 .. 20 Hz
    juce::NormalisableRange<float> detuneRange();       // -100 .. +100 cents, finer near the middle

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // How values are written, in Logic and on the panel.
    juce::String percentText (float v);
    juce::String bipolarText (float v);
    juce::String semitoneText (float v);
    juce::String centText (float semitones);      // Fine knobs, held in semitones
    juce::String detuneText (float cents);        // Detune knobs, held in cents
    juce::String ratioText (int index);
    juce::String rateText (float hz);
    juce::String timeText (float knob);        // envelope times
    juce::String glideText (float knob);
    juce::String volumeText (float v);
    juce::String gainText (float db);
    juce::String spreadText (float v);
}
