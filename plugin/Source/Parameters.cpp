#include "Parameters.h"
#include <swarmulator/Params.h>
#include <swarmulator/Scales.h>

namespace SwParams
{

juce::StringArray patchChoices()
{
    return { "Off", "Source", "Side chain", "LFO", "Envelope", "Velocity", "Mod wheel", "Aftertouch", "Mix" };
}

juce::StringArray ratioChoices()
{
    return { "0.25", "0.5", "1", "1.41", "1.5", "2", "2.5", "3", "3.5", "4", "5", "6", "7", "8", "11", "16" };
}

juce::StringArray profileChoices()
{
    return { "Cascade", "Basic VCA", "Arpeggiator", "Subtraction", "Odds & Evens", "Smart Pairs", "Constant Root" };
}

juce::StringArray subModeChoices()
{
    return { "Ramp", "Saw -1 oct", "Square -1 oct", "PWM -1 oct" };
}

juce::NormalisableRange<float> lfoRateRange()
{
    juce::NormalisableRange<float> r (0.02f, 30.0f, 0.0f);
    r.setSkewForCentre (1.5f);
    return r;
}

juce::NormalisableRange<float> pwmRateRange()
{
    juce::NormalisableRange<float> r (0.05f, 20.0f, 0.0f);
    r.setSkewForCentre (1.0f);
    return r;
}

juce::NormalisableRange<float> detuneRange()
{
    return juce::NormalisableRange<float> (-100.0f, 100.0f, 0.0f, 0.5f, true);
}

juce::String percentText (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
juce::String bipolarText (float v) { const int p = juce::roundToInt (v * 100.0f); return (p > 0 ? "+" : "") + juce::String (p) + "%"; }

juce::String semitoneText (float v)
{
    const bool whole = std::fabs (v - std::round (v)) < 0.005f;
    const juce::String num = whole ? juce::String (juce::roundToInt (v)) : juce::String (v, 2);
    return (v > 0.0049f ? "+" : "") + num + " st";
}

juce::String centText (float semitones) { return detuneText (semitones * 100.0f); }

juce::String detuneText (float cents)
{
    const int c = juce::roundToInt (cents);
    return (c > 0 ? "+" : "") + juce::String (c) + " ct";
}

juce::String ratioText (int index)
{
    const auto r = ratioChoices();
    return juce::String::fromUTF8 ("\xc3\x97 ") + r[juce::jlimit (0, r.size() - 1, index)];
}

juce::String rateText (float hz) { return juce::String (hz, hz < 10.0f ? 2 : 1) + " Hz"; }

juce::String timeText (float knob)
{
    const float s = 0.001f * std::pow (10000.0f, knob);           // same mapping as the engine: 1 ms .. 10 s
    return s < 1.0f ? juce::String (juce::roundToInt (s * 1000.0f)) + " ms" : juce::String (s, 2) + " s";
}

juce::String glideText (float knob)
{
    if (knob <= 0.0f) return "off";
    const float s = 0.002f * std::pow (1000.0f, knob);            // same mapping as the engine: 2 ms .. 2 s
    return s < 1.0f ? juce::String (juce::roundToInt (s * 1000.0f)) + " ms" : juce::String (s, 2) + " s";
}

juce::String volumeText (float v)
{
    const float g = v * v * 2.0f;                                 // same mapping as the engine
    return g <= 0.00001f ? juce::String ("-inf dB") : juce::String (juce::Decibels::gainToDecibels (g), 1) + " dB";
}

juce::String gainText (float db) { return juce::String (db, db < 0.05f ? 0 : 1) + " dB"; }

juce::String spreadText (float v) { return v <= 0.0005f ? juce::String ("mono") : percentText (v); }

namespace
{
    using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;

    void addRange (Layout& l, const char* id, const juce::String& name, juce::NormalisableRange<float> range, float def,
                   juce::String (*text) (float))
    {
        l.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, std::move (range), def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction ([text] (float v, int) { return text (v); })));
    }
    void addFloat (Layout& l, const char* id, const juce::String& name, float lo, float hi, float def, juce::String (*text) (float))
    {
        addRange (l, id, name, juce::NormalisableRange<float> (lo, hi, 0.0f), def, text);
    }
    void addChoice (Layout& l, const char* id, const juce::String& name, const juce::StringArray& items, int def)
    {
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    }
    void addBool (Layout& l, const char* id, const juce::String& name, bool def)
    {
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
    }
    void addInt (Layout& l, const char* id, const juce::String& name, int lo, int hi, int def)
    {
        l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { id, 1 }, name, lo, hi, def));
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    Layout l;
    const swarmulator::Params d;               // the engine's defaults are the first-load sound

    addFloat  (l, coarse, "Coarse", -48.0f, 48.0f, d.coarse, semitoneText);
    addFloat  (l, fine, "Fine", -1.0f, 1.0f, d.fine, centText);
    addChoice (l, subMode, "Sub Mode", subModeChoices(), d.subMode);
    for (int i = 0; i < 3; ++i)
        addRange (l, detune[i], "Detune " + juce::String (i + 2), detuneRange(), d.detune[i], detuneText);

    addChoice (l, profile, "Mix Profile", profileChoices(), d.profile);
    addFloat  (l, scan, "Mix Scan", 0.0f, 1.0f, d.scan, percentText);
    addInt    (l, offset, "Offset", 0, swarmulator::kNumOffsets - 1, d.offset);
    addFloat  (l, globalDetune, "Global Detune", 0.0f, 1.0f, d.globalDetune, percentText);

    addBool   (l, diatonic, "Diatonic", d.diatonic);
    addChoice (l, chordScale, "Chord Scale", { "Major", "Minor", "Key + Scale" }, d.chordScale);
    addChoice (l, chordDegree, "Chord Degree", { "From Key", "I", "II", "III", "IV", "V", "VI", "VII" }, d.chordDegree);
    addChoice (l, voicing, "Voicing", { "Close", "Drop 2", "Drop 3", "Open" }, d.voicing);
    addChoice (l, notes, "Notes", { "Super-saw", "Chord" }, d.notes);

    addRange  (l, pwmRate, "Auto PWM Rate", pwmRateRange(), d.pwmRate, rateText);
    addFloat  (l, pwmDepth, "Auto PWM Depth", 0.0f, 1.0f, d.pwmDepth, percentText);

    addChoice (l, fmFrom, "FM from", patchChoices(), d.fmFrom);
    addFloat  (l, fmDepth, "FM depth", 0.0f, 1.0f, d.fmDepth, percentText);
    addChoice (l, fmType, "FM type", { "Linear", "Exponential" }, d.fmType);
    addChoice (l, pwmFrom, "PWM from", patchChoices(), d.pwmFrom);
    addFloat  (l, pwmAmount, "PWM amount", -1.0f, 1.0f, d.pwmAmount, bipolarText);
    addChoice (l, ctrlFrom, "CTRL from", patchChoices(), d.ctrlFrom);
    addFloat  (l, ctrlAmount, "CTRL amount", -1.0f, 1.0f, d.ctrlAmount, bipolarText);
    addChoice (l, ctrlTo, "CTRL moves", { "Mix Scan", "Offset", "Global Detune", "Chord Degree" }, d.ctrlTo);

    addChoice (l, srcRatio, "Source ratio", ratioChoices(), d.srcRatio);
    addFloat  (l, srcFine, "Source fine", -1.0f, 1.0f, d.srcFine, centText);
    addChoice (l, srcWave, "Source wave", { "Sine", "Triangle", "Saw", "Square" }, d.srcWave);
    addBool   (l, srcKeys, "Source keys", d.srcKeys);

    addRange  (l, lfoRate, "LFO rate", lfoRateRange(), d.lfoRate, rateText);
    addChoice (l, lfoWave, "LFO wave", { "Sine", "Triangle", "Ramp up", "Ramp down", "Square", "Random" }, d.lfoWave);
    addFloat  (l, scGain, "Side chain gain", 0.0f, 24.0f, d.scGain, gainText);

    addFloat  (l, spread, "Spread", 0.0f, 1.0f, d.spread, spreadText);
    addFloat  (l, volume, "Volume", 0.0f, 1.0f, d.volume, volumeText);

    addFloat  (l, envAttack,  "Attack",  0.0f, 1.0f, d.envAttack, timeText);
    addFloat  (l, envDecay,   "Decay",   0.0f, 1.0f, d.envDecay, timeText);
    addFloat  (l, envSustain, "Sustain", 0.0f, 1.0f, d.envSustain, percentText);
    addFloat  (l, envRelease, "Release", 0.0f, 1.0f, d.envRelease, timeText);
    addFloat  (l, velocity, "Velocity", 0.0f, 1.0f, d.velocity, percentText);
    addChoice (l, ampMode, "Amp", { "Env", "Drone" }, d.ampMode);

    addChoice (l, voices, "Voices", { "Mono", "2", "3", "4", "5", "6", "7", "8" }, d.voices);
    addFloat  (l, glide, "Glide", 0.0f, 1.0f, d.glide, glideText);
    addChoice (l, pitchSnap, "Pitch Snap", { "Off", "Semitones", "Steps" }, d.snap);
    juce::StringArray scaleNames { "Off" };
    for (int i = 0; i < swarmulator::scales::kNumScales; ++i)
        scaleNames.add (swarmulator::scales::kScales[i].name);
    addChoice (l, pitchScale, "Pitch Scale", scaleNames, d.scale);
    addChoice (l, pitchKey, "Key", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, d.key);
    addChoice (l, quality, "Quality", { "2x", "4x", "8x heavy" }, d.quality);

    return l;
}

} // namespace SwParams
