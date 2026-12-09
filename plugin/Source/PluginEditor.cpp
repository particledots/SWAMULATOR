#include "PluginEditor.h"
#include <swarmulator/Tables.h>

using namespace SwStyle;
using Kind = SwSegments::Kind;
using J = juce::Justification;

namespace
{
    // Section geometry (panel units), shared by the controls and the artwork. Same numbers as the approved draft.
    constexpr float kAY = 88.0f, kAH = 86.0f;                      // row A: side chain, Source osc, LFO, playing
    constexpr float kPY = 182.0f, kPH = 128.0f;                    // the patch bay
    constexpr float kTY = 320.0f, kTH = 74.0f;                     // tuning and diatonic chords
    constexpr float kNoteBus = 404.0f;                             // the notes' line into the four oscillators
    constexpr float kOY = 414.0f, kOH = 148.0f;                    // the four oscillators and the offset
    constexpr float kOffBus = 570.0f, kMixBus = 580.0f;            // the offset's line, the oscillators' mix line
    constexpr float kMY = 590.0f, kMH = 76.0f;                     // mix profile and output wave
    constexpr float kEY = 680.0f, kEH = 66.0f;                     // envelope and output

    struct Column { float x; int patch; const char* name; };       // name: drawn above its line (the three with a
    constexpr Column kColumns[] = {                                // section of their own have none)
        { 106.0f, swarmulator::PatSidechain, nullptr }, { 166.0f, swarmulator::PatSource, nullptr },
        { 232.0f, swarmulator::PatEnvelope, "ENV" }, { 278.0f, swarmulator::PatVelocity, "VEL" },
        { 328.0f, swarmulator::PatModWheel, "WHEEL" }, { 384.0f, swarmulator::PatAftertouch, "TOUCH" },
        { 446.0f, swarmulator::PatLfo, nullptr }, { 510.0f, swarmulator::PatMix, "MIX" } };
    constexpr float kRowY[3] = { 218.0f, 252.0f, 286.0f };         // TO FM, TO PWM, TO CTRL

    constexpr float kOsc1X = 14.0f, kOsc1W = 210.0f;
    constexpr float kOscX[3] = { 232.0f, 358.0f, 484.0f };         // oscillators 2, 3, 4
    constexpr float kOscW = 118.0f;
    constexpr float kNoteIn[4] = { 194.0f, 320.0f, 446.0f, 572.0f };    // where the note line enters each
    constexpr float kOut[4] = { 194.0f, 340.0f, 466.0f, 592.0f };       // where each one's sound leaves
    constexpr float kOffIn[3] = { 293.0f, 419.0f, 545.0f };             // where the offset enters 2, 3, 4
    constexpr float kMeterX[4] = { 190.0f, 326.0f, 452.0f, 578.0f }, kMeterY = 430.0f, kMeterH = 118.0f;
    constexpr float kNoteX[4] = { 158.0f, 278.0f, 404.0f, 530.0f }, kNoteY[4] = { 478.0f, 450.0f, 450.0f, 450.0f };
    constexpr float kIntervalX[3] = { 646.0f, 708.0f, 770.0f };

    const juce::Rectangle<float> kSourceBox (138.0f, 106.0f, 56.0f, 46.0f);
    const juce::Rectangle<float> kLfoBox (478.0f, 126.0f, 112.0f, 40.0f);
    const juce::Rectangle<float> kSubBox (138.0f, 430.0f, 40.0f, 30.0f);
    const juce::Rectangle<float> kGraph (252.0f, 600.0f, 372.0f, 40.0f);
    const juce::Rectangle<float> kScope (654.0f, 600.0f, 142.0f, 56.0f);

    constexpr float kOutLampX = 716.0f, kOutLampStep = 18.0f, kOutLampY = 708.0f;
    constexpr float kOutThresholds[5] = { -36.0f, -24.0f, -12.0f, -6.0f, 0.0f };     // dB

    // The frame of a section with its title set into the top line.
    void frame (juce::Graphics& g, float x, float y, float w, float h, const juce::String& title, float offset = 18.0f)
    {
        g.setColour (gold());
        g.drawRoundedRectangle (x, y, w, h, 10.0f, 0.9f);
        const float tw = widthOf (title, capsFont());
        const float tx = x + offset;
        g.setColour (panel());
        g.fillRect (tx - 6.0f, y - 5.0f, tw + 12.0f, 10.0f);
        textIn (g, title, capsFont(), tx, y + 4.0f, goldText(), J::centredLeft);
    }

    void dot (juce::Graphics& g, float x, float y)
    {
        g.setColour (gold());
        g.fillEllipse (x - 1.8f, y - 1.8f, 3.6f, 3.6f);
    }

    void stroke (juce::Graphics& g, float x1, float y1, float x2, float y2)
    {
        g.setColour (gold());
        if (x1 == x2) g.fillRect (x1 - 0.45f, juce::jmin (y1, y2), 0.9f, std::fabs (y2 - y1));
        else          g.fillRect (juce::jmin (x1, x2), y1 - 0.45f, std::fabs (x2 - x1), 0.9f);
    }

    // An upright line that hops over a line crossing it at y = hop.
    void strokeHop (juce::Graphics& g, float x, float y1, float y2, float hop)
    {
        stroke (g, x, y1, x, hop - 5.0f);
        juce::Path p;
        p.addCentredArc (x, hop, 5.0f, 5.0f, 0.0f, 0.0f, juce::MathConstants<float>::pi, true);
        g.strokePath (p, juce::PathStrokeType (0.9f));
        stroke (g, x, hop + 5.0f, x, y2);
    }

    // An arrow head with its tip at (x, y), pointing right, down or up.
    void arrow (juce::Graphics& g, float x, float y, int dir)
    {
        juce::Path p;
        if (dir == 0)      { p.startNewSubPath (x - 5.0f, y - 3.0f); p.lineTo (x, y); p.lineTo (x - 5.0f, y + 3.0f); }
        else if (dir == 1) { p.startNewSubPath (x - 3.0f, y - 5.0f); p.lineTo (x, y); p.lineTo (x + 3.0f, y - 5.0f); }
        else               { p.startNewSubPath (x - 3.0f, y + 5.0f); p.lineTo (x, y); p.lineTo (x + 3.0f, y + 5.0f); }
        g.setColour (gold());
        g.strokePath (p, juce::PathStrokeType (0.9f));
    }

    void label (juce::Graphics& g, const char* s, float x, float y, J j = J::centred, juce::Colour c = text())
    {
        textIn (g, juce::String::fromUTF8 (s), labelFont(), x, y, c, j);
    }

    void rowTitle (juce::Graphics& g, const char* s, float x, float y, J j = J::centredLeft)
    {
        textIn (g, s, rowFont(), x, y, goldText(), j);
    }

    void smallText (juce::Graphics& g, const juce::String& s, float x, float y, float size, float spacing,
                    J j = J::centred, juce::Colour c = muted())
    {
        textIn (g, s, font (size, false, spacing), x, y, c, j);
    }

    // The dark inset behind a picture or a read-out.
    void inset (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (juce::Colour (0xFF0F0F11));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (gold());
        g.drawRoundedRectangle (r, 4.0f, 0.8f);
    }

    // One cycle of an LFO or Source wave (phase 0..1, value -1..+1).
    float lfoShape (int wave, float p)
    {
        switch (wave)
        {
            case swarmulator::LfoSine:     return std::sin (juce::MathConstants<float>::twoPi * p);
            case swarmulator::LfoTri:      return p < 0.25f ? 4.0f * p : (p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f);
            case swarmulator::LfoRampUp:   return 2.0f * p - 1.0f;
            case swarmulator::LfoRampDown: return 1.0f - 2.0f * p;
            case swarmulator::LfoSquare:   return p < 0.5f ? 1.0f : -1.0f;
            default:
            {
                const float steps[6] = { 0.35f, -0.7f, 0.9f, -0.15f, -0.9f, 0.55f };     // a picture of "random steps"
                return steps[juce::jlimit (0, 5, (int) (p * 6.0f))];
            }
        }
    }
    int sourceAsLfo (int sourceWave)
    {
        const int shape[4] = { swarmulator::LfoSine, swarmulator::LfoTri, swarmulator::LfoRampUp, swarmulator::LfoSquare };
        return shape[juce::jlimit (0, 3, sourceWave)];
    }

    // One cycle of a wave inside a box.
    void drawShape (juce::Graphics& g, juce::Rectangle<float> r, int wave, juce::Colour c)
    {
        const auto in = r.reduced (4.0f, 6.0f);
        juce::Path p;
        constexpr int N = 96;
        for (int i = 0; i <= N; ++i)
        {
            const float ph = (float) i / (float) N;
            const juce::Point<float> pt (in.getX() + ph * in.getWidth(),
                                         in.getCentreY() - lfoShape (wave, juce::jmin (0.9999f, ph)) * in.getHeight() * 0.5f);
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (1.2f));
    }

    // Middle C (note 60) is C3, as Logic names it.
    juce::String noteName (int n)
    {
        static const char* const names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int pc = ((n % 12) + 12) % 12;
        return juce::String (names[pc]) + juce::String ((n - pc) / 12 - 2);
    }

    // A pitch as a note name, with the cents when it is between notes.
    juce::String pitchText (float note)
    {
        const int n = juce::roundToInt (note);
        const int cents = juce::roundToInt ((note - (float) n) * 100.0f);
        if (std::abs (cents) < 3) return noteName (n);
        return noteName (n) + (cents > 0 ? " +" : " ") + juce::String (cents);
    }

    // The interval an oscillator is moved by, in words (or in semitones when Global Detune makes it something between).
    juce::String intervalText (float semitones)
    {
        if (std::fabs (semitones) < 0.05f) return "unison";
        if (std::fabs (semitones - 12.0f) < 0.05f) return "oct up";
        if (std::fabs (semitones - 7.0f) < 0.05f) return "5th up";
        if (std::fabs (semitones + 5.0f) < 0.05f) return "4th dn";
        return (semitones > 0.0f ? "+" : "") + juce::String (semitones, 1) + " st";
    }

    // The Coarse value on the panel (one decimal at most, so it fits between the two knobs).
    juce::String coarseText (float v)
    {
        const float r = std::round (v * 10.0f) / 10.0f;
        const bool whole = std::fabs (r - std::round (r)) < 0.005f;
        return (r > 0.049f ? "+" : "") + (whole ? juce::String (juce::roundToInt (r)) : juce::String (r, 1)) + " st";
    }
}

// ================================================================================================ panel

SwarmulatorPanel::SwarmulatorPanel (SwarmulatorAudioProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);
    using namespace SwParams;
    auto P = [this] { return proc.readParams(); };
    auto& engine = proc.getEngine();

    // The fixed artwork, drawn once into a stored picture
    backdrop.setBounds (0, 0, panelW, panelH);
    backdrop.setInterceptsMouseClicks (false, false);
    backdrop.setBufferedToImage (true);
    addAndMakeVisible (backdrop);

    // Header: Zoom
    for (int i = 0; i < SwarmulatorAudioProcessor::kNumZooms; ++i)
        zoomMenu.addItem ("ZOOM " + juce::String (juce::roundToInt (SwarmulatorAudioProcessor::kZooms[i] * 100.0f)) + "%", i + 1);
    zoomMenu.setSelectedId (proc.getZoom() + 1, juce::dontSendNotification);
    zoomMenu.setBounds (704, 14, 102, 20);
    zoomMenu.setName ("Zoom");
    zoomMenu.onChange = [this]
    {
        const int z = zoomMenu.getSelectedId() - 1;
        if (z >= 0 && onZoomChosen) onZoomChosen (z);
    };
    addAndMakeVisible (zoomMenu);

    // Preset row: the Preset menu (Init + the factory presets) and the Quality menu
    presetMenu.setName ("Preset");
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetMenu.addItem (proc.getProgramName (i), i + 1);
    presetMenu.setBounds (80, 52, 470, 20);
    addAndMakeVisible (presetMenu);
    presetMenu.onChange = [this]
    {
        const int id = presetMenu.getSelectedId();
        if (id > 0) { proc.setCurrentProgram (id - 1); shownPresetId = id - 1; }
    };
    updatePresetMenu();
    menu (quality, "Quality", { 708, 52, 98, 20 });

    // Row A: side chain, Source oscillator, LFO, playing
    knob (scGain, 46, 124, 15);
    knob (srcRatio, 220, 124, 15);
    knob (srcFine, 268, 124, 15);
    segs (srcWave, { "SINE", "TRI", "SAW", "SQUARE" }, { 303, 97, 66, 52 }, Kind::List, 13.0f);
    segs (srcKeys, { "KEYS" }, { 302, 154, SwSegments::optionWidth ("KEYS"), 13 }, Kind::Option);
    knob (lfoRate, 446, 124, 15);
    menu (lfoWave, "LFO wave", { 478, 100, 112, 20 });
    segs (notes, { "SUPER-SAW", "CHORD" }, { 622, 98, 172, 20 }, Kind::Pill);
    menu (voices, "Voices", { 622, 141, 82, 20 });
    knob (glide, 738, 140, 14);

    // The patch bay: a lamp where each destination's row crosses a source's line
    const char* rows[3] = { fmFrom, pwmFrom, ctrlFrom };
    for (int r = 0; r < 3; ++r)
        for (const auto& c : kColumns)
            lamp (rows[r], c.patch, c.x, kRowY[r]);
    knob (fmDepth, 560, 218, 11);
    segs (fmType, { "LIN", "EXP" }, { 668, 208, 126, 20 }, Kind::Pill);
    knob (pwmAmount, 560, 252, 11);
    knob (ctrlAmount, 560, 286, 11);
    menu (ctrlTo, "CTRL moves", { 699, 276, 101, 20 });

    // Tuning
    knob (coarse, 50, 352, 15);
    knob (fine, 134, 352, 15);
    segs (pitchSnap, { "OFF", "SEMI", "STEPS" }, { 198, 330, 200, 20 }, Kind::Pill);
    auto& scaleMenu = menu (pitchScale, "Scale", { 170, 366, 180, 20 });      // wide enough for the longest scale name
    menu (pitchKey, "Key", { 354, 366, 46, 20 });

    // Diatonic chords
    segs (diatonic, { "OFF", "ON" }, { 430, 330, 94, 20 }, Kind::Pill);
    menu (chordScale, "Chord scale", { 582, 330, 104, 20 });
    auto& degreeMenu = menu (chordDegree, "Chord degree", { 724, 330, 70, 20 });
    segs (voicing, { "CLOSE", "DROP 2", "DROP 3", "OPEN" }, { 430, 364, 364, 20 }, Kind::Pill);

    // Two menus say their first entry in other words than Logic's list does (so it can be read on its own).
    auto rename = [] (juce::ComboBox& m, const char* words)
    {
        const int id = m.getSelectedId();
        m.changeItemText (1, words);
        m.setSelectedId (0, juce::dontSendNotification);
        m.setSelectedId (id, juce::dontSendNotification);
    };
    rename (scaleMenu, "Scale: Off");
    rename (degreeMenu, "Key");

    // The oscillators
    segs (subMode, { "RAMP", "SAW -1 OCT", "SQUARE -1 OCT", "PWM -1 OCT" }, { 21, 426, 112, 64 }, Kind::List, 16.0f);
    knob (pwmRate, 44, 524, 10);
    knob (pwmDepth, 112, 524, 10);
    for (int i = 0; i < 3; ++i)
        knob (detune[i], kOscX[i] + 46.0f, 514, 17);

    // The offset
    knob (offset, 654, 448, 18);
    knob (globalDetune, 756, 448, 18);

    // The mix profile lamps (two columns) and the scan fader under the picture
    {
        const char* names[swarmulator::kNumProfiles] = { "CASCADE", "BASIC VCA", "ARPEGGIATOR", "SUBTRACTION",
                                                         "ODDS \xc2\xb7 EVENS", "SMART PAIRS", "CONSTANT ROOT" };
        for (int i = 0; i < swarmulator::kNumProfiles; ++i)
            lamp (profile, i, 28.0f + 108.0f * (float) (i / 4), 608.0f + 15.5f * (float) (i % 4), juce::String::fromUTF8 (names[i]), false);
        auto f = std::make_unique<SwFader> (proc.getValueTreeState(), scan);
        // (the cap's centre runs exactly along the picture above, 6 units inside its ends)
        f->setBounds (juce::Rectangle<float> (kGraph.getX() + 6.0f - SwFader::kInset, 643.0f,
                                              kGraph.getWidth() - 12.0f + 2.0f * SwFader::kInset, 18.0f).toNearestInt());
        f->setName (scan);
        addAndMakeVisible (*f);
        byId.push_back ({ scan, f.get() });
        owned.push_back (std::move (f));
    }

    // Envelope and output
    const char* env[4] = { envAttack, envDecay, envSustain, envRelease };
    for (int k = 0; k < 4; ++k)
        knob (env[k], 48.0f + 62.0f * (float) k, 708, 13);
    knob (velocity, 296, 708, 13);
    segs (ampMode, { "ENV", "DRONE" }, { 352, 698, 120, 20 }, Kind::Pill);
    knob (spread, 528, 708, 13);
    knob (volume, 626, 708, 13);

    // ---------------------------------------------------------------- the names that dim with their control
    caption (scGain, "GAIN", 46, 153);
    caption (srcRatio, "RATIO", 220, 153);
    caption (srcFine, "FINE", 268, 153);
    caption (lfoRate, "RATE", 446, 153);
    caption (voices, "VOICES", 622, 135, J::centredLeft);
    caption (fmDepth, "FM DEPTH", 582, 216, J::centredLeft);
    caption (pwmAmount, "PWM AMOUNT", 582, 250, J::centredLeft);
    caption (ctrlAmount, "CTRL AMOUNT", 582, 284, J::centredLeft);
    caption (ctrlTo, "MOVES", 700, 270, J::centredLeft);      // above its menu
    caption (chordScale, "SCALE", 536, 344, J::centredLeft);
    caption (chordDegree, "DEG", 696, 344, J::centredLeft);
    caption (pwmRate, "RATE", 62, 528, J::centredLeft);
    caption (pwmDepth, "DEPTH", 130, 528, J::centredLeft);
    caption (offset, "STEP", 654, 480);
    caption (globalDetune, "GLOBAL DETUNE", 750, 480);
    caption (envAttack, "ATK", 48, 735);
    caption (envDecay, "DEC", 110, 735);
    caption (envSustain, "SUS", 172, 735);
    caption (envRelease, "REL", 234, 735);
    caption (velocity, "VELOCITY", 296, 735);
    caption (spread, "SPREAD", 528, 735);
    caption (volume, "VOLUME", 626, 735);

    // ---------------------------------------------------------------- the values
    value (scGain, scGain, 46, 165, 40, J::centred, [P] { return gainText (P().scGain); });
    value (srcRatio, srcRatio, 220, 165, 40, J::centred, [P] { return ratioText (P().srcRatio); });
    value (srcFine, srcFine, 268, 165, 40, J::centred, [P] { return centText (P().srcFine); });
    value (lfoRate, lfoRate, 446, 165, 44, J::centred, [P] { return rateText (P().lfoRate); });
    value (glide, glide, 760, 144, 42, J::centredLeft, [P] { return glideText (P().glide); });
    value (fmDepth, fmDepth, 582, 228, 40, J::centredLeft, [P] { return percentText (P().fmDepth); });
    value (pwmAmount, pwmAmount, 582, 262, 40, J::centredLeft, [P] { return bipolarText (P().pwmAmount); });
    value (ctrlAmount, ctrlAmount, 582, 296, 40, J::centredLeft, [P] { return bipolarText (P().ctrlAmount); });
    // the Coarse offset really played (after Pitch Snap / Scale)
    value (coarse, coarse, 92, 356, 42, J::centred, [&engine] { return coarseText (engine.playedCoarse()); });
    value (fine, fine, 156, 356, 40, J::centredLeft, [P] { return centText (P().fine); });
    value (pwmRate, pwmRate, 44, 550, 48, J::centred, [P] { return rateText (P().pwmRate); });
    value (pwmDepth, pwmDepth, 112, 550, 34, J::centred, [P] { return percentText (P().pwmDepth); });
    for (int i = 0; i < 3; ++i)
        value (detune[i], detune[i], kOscX[i] + 46.0f, 557, 48, J::centred, [P, i] { return detuneText (P().detune[i]); });
    // the offset step and global detune really used (the CTRL input can move them)
    value (offset, offset, 654, 492, 50, J::centred, [&engine] { return juce::String (engine.shownOffset()) + " of 18"; });
    value (globalDetune, globalDetune, 756, 492, 40, J::centred, [&engine] { return percentText (engine.shownGlobal()); });
    value (spread, spread, 546, 712, 34, J::centredLeft, [P] { return spreadText (P().spread); });
    value (volume, volume, 644, 712, 50, J::centredLeft, [P] { return volumeText (P().volume); });

    // ---------------------------------------------------------------- the four oscillators, live
    for (int o = 0; o < 4; ++o)
    {
        const float nx = kNoteX[o], ny = kNoteY[o];
        lives.push_back ({ "note" + juce::String (o + 1), { nx - 31.0f, ny - 14.0f, 62.0f, 18.0f },
                           [&engine, o] { return pitchText (engine.shownPitch (o)); },
                           [nx, ny] (juce::Graphics& g, const juce::String& s)
                           {
                               textIn (g, s, font (s.length() > 4 ? 11.5f : 15.0f, false, 0.4f), nx, ny, text(), J::centred);
                           }, {} });
        const float mx = kMeterX[o];
        lives.push_back ({ "level" + juce::String (o + 1), { mx + 1.0f, kMeterY + 1.0f, 10.0f, kMeterH - 2.0f },
                           [&engine, o]
                           {
                               const float h = (kMeterH - 4.0f) * juce::jlimit (0.0f, 1.0f, engine.shownLevel (o));
                               return juce::String (std::round (h * 2.0f) * 0.5f, 1);
                           },
                           [mx] (juce::Graphics& g, const juce::String& s)
                           {
                               const float h = s.getFloatValue();
                               if (h <= 0.0f) return;
                               g.setColour (cap().withAlpha (0.9f));
                               g.fillRoundedRectangle (mx + 2.0f, kMeterY + kMeterH - 2.0f - h, 8.0f, h, juce::jmin (2.0f, h * 0.5f));
                           }, {} });
    }

    // Oscillator 1's shape: two cycles of the ramp, or one of the shapes an octave down (the pulse at its width now)
    lives.push_back ({ "subShape", kSubBox.reduced (2.0f),
                       [P, &engine]
                       {
                           const int mode = P().subMode;
                           const int duty = mode >= swarmulator::SubSquare ? juce::roundToInt (engine.shownDuty() * 56.0f) : 28;
                           return juce::String (mode) + ":" + juce::String (duty);
                       },
                       [] (juce::Graphics& g, const juce::String& s)
                       {
                           const int mode = s.upToFirstOccurrenceOf (":", false, false).getIntValue();
                           const float duty = (float) s.fromFirstOccurrenceOf (":", false, false).getIntValue() / 56.0f;
                           const float x = kSubBox.getX() + 4.0f, w = kSubBox.getWidth() - 8.0f;
                           const float top = kSubBox.getY() + 7.0f, bottom = kSubBox.getBottom() - 7.0f;
                           juce::Path p;
                           if (mode == swarmulator::SubRamp)
                           {
                               p.startNewSubPath (x, bottom);
                               p.lineTo (x + 0.5f * w, top); p.lineTo (x + 0.5f * w, bottom);
                               p.lineTo (x + w, top);        p.lineTo (x + w, bottom);
                           }
                           else if (mode == swarmulator::SubSaw)
                           {
                               p.startNewSubPath (x, bottom);
                               p.lineTo (x, top); p.lineTo (x + w, bottom);
                           }
                           else
                           {
                               p.startNewSubPath (x, bottom);
                               p.lineTo (x, top); p.lineTo (x + duty * w, top);
                               p.lineTo (x + duty * w, bottom); p.lineTo (x + w, bottom);
                           }
                           g.setColour (text());
                           g.strokePath (p, juce::PathStrokeType (1.2f));
                       }, {} });

    // The PWM input's lamp on oscillator 1
    lives.push_back ({ "jackPwm", { 132.0f, 543.0f, 44.0f, 18.0f },
                       [this, P] { return juce::String (P().pwmFrom != 0 ? "on" : "off") + (isDimmed (SwParams::pwmAmount) && P().subMode < swarmulator::SubSquare ? "d" : ""); },
                       [] (juce::Graphics& g, const juce::String& s)
                       {
                           const float a = s.endsWithChar ('d') ? dimAlpha : 1.0f;
                           const bool on = s.startsWith ("on");
                           drawLamp (g, 167.0f, 552.0f, on, 3.0f, a);
                           smallText (g, "PWM", 156.0f, 555.5f, 9.0f, 0.8f, J::centredRight, muted().withMultipliedAlpha (a));
                       }, {} });

    // The three intervals of the offset
    for (int i = 0; i < 3; ++i)
    {
        const float x = kIntervalX[i];
        lives.push_back ({ "interval" + juce::String (i + 2), { x - 27.0f, 523.0f, 54.0f, 20.0f },
                           [this, &engine, i]
                           {
                               const int step = juce::jlimit (0, swarmulator::kNumOffsets - 1, engine.shownOffset());
                               const float semis = (float) swarmulator::tables::kOffsets[step][i] * engine.shownGlobal();
                               return intervalText (semis) + (isDimmed (SwParams::offset) ? "\n" : "");
                           },
                           [x] (juce::Graphics& g, const juce::String& s)
                           {
                               const bool dim = s.endsWithChar ('\n');
                               smallText (g, dim ? s.dropLastCharacters (1) : s, x, 537.0f, 11.0f, 0.3f, J::centred,
                                          text().withMultipliedAlpha (dim ? dimAlpha : 1.0f));
                           }, {} });
    }

    // The mix profile's picture: how loud each oscillator is along the scan, and where the scan is now
    lives.push_back ({ "mixGraph", kGraph.reduced (1.0f),
                       [P, &engine]
                       {
                           const float x = kGraph.getX() + 6.0f + engine.shownScan() * (kGraph.getWidth() - 12.0f);
                           return juce::String (P().profile) + ":" + juce::String (std::round (x * 2.0f) * 0.5f, 1);
                       },
                       [this] (juce::Graphics& g, const juce::String& s)
                       {
                           makeCurves (s.upToFirstOccurrenceOf (":", false, false).getIntValue());
                           for (int k = 0; k < 4; ++k)
                           {
                               g.setColour (text().withAlpha (k == 0 ? 1.0f : 0.8f));
                               g.fillPath (curves[k]);
                           }
                           const float x = s.fromFirstOccurrenceOf (":", false, false).getFloatValue();
                           g.setColour (SwStyle::lamp());
                           g.fillRect (x - 0.7f, kGraph.getY() + 2.0f, 1.4f, kGraph.getHeight() - 4.0f);
                       }, {} });

    // The output wave: the mix of the newest voice
    trace.assign (2 * (size_t) (juce::roundToInt (kScope.getWidth()) - 8) + 1, 0.0f);       // two points per unit
    lives.push_back ({ "scope", kScope.reduced (1.0f), [] { return juce::String(); },
                       [this] (juce::Graphics& g, const juce::String&)
                       {
                           juce::Path path;
                           for (size_t i = 0; i < trace.size(); ++i)
                           {
                               const juce::Point<float> pt (kScope.getX() + 4.0f + 0.5f * (float) i,
                                                            kScope.getCentreY() - juce::jlimit (-1.1f, 1.1f, trace[i]) * kScope.getHeight() * 0.41f);
                               if (i == 0) path.startNewSubPath (pt); else path.lineTo (pt);
                           }
                           g.setColour (text().withAlpha (0.85f));
                           g.strokePath (path, juce::PathStrokeType (1.1f));
                       }, {}, true });

    // The Source oscillator's wave and the LFO's, with a dot where the LFO is now
    lives.push_back ({ "sourceShape", kSourceBox.reduced (1.0f),
                       [this, P] { return juce::String (P().srcWave) + (isDimmed (SwParams::srcWave) ? "d" : ""); },
                       [] (juce::Graphics& g, const juce::String& s)
                       {
                           drawShape (g, kSourceBox, sourceAsLfo (s.getIntValue()),
                                      text().withAlpha (s.endsWithChar ('d') ? dimAlpha : 1.0f));
                       }, {} });
    lives.push_back ({ "lfoShape", kLfoBox.reduced (1.0f),
                       [this, P, &engine]
                       {
                           const float x = kLfoBox.getX() + 4.0f + engine.lfoPhase() * (kLfoBox.getWidth() - 8.0f);
                           return juce::String (P().lfoWave) + ":" + juce::String (juce::roundToInt (x)) + (isDimmed (SwParams::lfoRate) ? "d" : "");
                       },
                       [] (juce::Graphics& g, const juce::String& s)
                       {
                           const int wave = s.upToFirstOccurrenceOf (":", false, false).getIntValue();
                           const float x = (float) s.fromFirstOccurrenceOf (":", false, false).getIntValue();
                           const float a = s.endsWithChar ('d') ? dimAlpha : 1.0f;
                           drawShape (g, kLfoBox, wave, text().withAlpha (a));
                           const auto in = kLfoBox.reduced (4.0f, 6.0f);
                           const float ph = juce::jlimit (0.0f, 0.9999f, (x - in.getX()) / in.getWidth());
                           const float y = in.getCentreY() - lfoShape (wave, ph) * in.getHeight() * 0.5f;
                           g.setColour (SwStyle::lamp().withMultipliedAlpha (a));
                           g.fillEllipse (x - 2.4f, y - 2.4f, 4.8f, 4.8f);
                       }, {} });

    // The side chain's lamp: lit while sound arrives
    lives.push_back ({ "sideLamp", { 86.0f, 116.0f, 16.0f, 16.0f },
                       [this] { return juce::String (sideLevel > 0.003f ? "on" : "off") + (isDimmed (SwParams::scGain) ? "d" : ""); },
                       [] (juce::Graphics& g, const juce::String& s)
                       {
                           const bool on = s.startsWith ("on");
                           drawLamp (g, 94.0f, 124.0f, on, on ? 3.2f : 3.0f, s.endsWithChar ('d') ? dimAlpha : 1.0f);
                       }, {} });

    // The output level lamps
    lives.push_back ({ "output", { kOutLampX - 7.0f, kOutLampY - 7.0f, 4.0f * kOutLampStep + 14.0f, 14.0f },
                       [this]
                       {
                           const float db = juce::Decibels::gainToDecibels (outLevel, -100.0f);
                           int n = 0;
                           while (n < 5 && db > kOutThresholds[n]) ++n;
                           return juce::String (n);
                       },
                       [] (juce::Graphics& g, const juce::String& s)
                       {
                           for (int i = 0; i < 5; ++i)
                               drawLamp (g, kOutLampX + kOutLampStep * (float) i, kOutLampY, i < s.getIntValue(), 3.0f);
                       }, {} });

    updateDimming();
    proc.setScopeActive (true);          // the engine records the scope while the panel is open
    timerCallback();
    startTimerHz (30);
}

SwarmulatorPanel::~SwarmulatorPanel()
{
    proc.setScopeActive (false);
    stopTimer();
    setLookAndFeel (nullptr);
}

// The four lines of a mix profile's picture, each with its own dash pattern (oscillator 1 solid).
void SwarmulatorPanel::makeCurves (int profile)
{
    if (profile == curvesFor) return;
    curvesFor = profile;
    constexpr int N = 360;
    const float dashes[3][4] = { { 5.0f, 2.0f, 5.0f, 2.0f }, { 2.0f, 2.0f, 2.0f, 2.0f }, { 7.0f, 2.0f, 2.0f, 2.0f } };
    juce::Path lines[4];
    for (int i = 0; i <= N; ++i)
    {
        const float s = (float) i / (float) N;
        float level[4];
        swarmulator::tables::mixLevels (profile, s, level);
        for (int k = 0; k < 4; ++k)
        {
            // (each line a little lower than the one before, so lines that run together can all be seen)
            const juce::Point<float> pt (kGraph.getX() + 6.0f + s * (kGraph.getWidth() - 12.0f),
                                         kGraph.getBottom() - 6.0f - level[k] * (kGraph.getHeight() - 12.0f) + 1.1f * (float) k);
            if (i == 0) lines[k].startNewSubPath (pt); else lines[k].lineTo (pt);
        }
    }
    const juce::PathStrokeType pen (1.0f);
    curves[0].clear();
    pen.createStrokedPath (curves[0], lines[0]);
    for (int k = 1; k < 4; ++k)
    {
        curves[k].clear();
        pen.createDashedStroke (curves[k], lines[k], dashes[k - 1], 4);
    }
}

juce::Component* SwarmulatorPanel::findControl (const juce::String& id) const
{
    for (const auto& [name, c] : byId)
        if (name == id) return c;
    return nullptr;
}

juce::String SwarmulatorPanel::shownText (const juce::String& id) const
{
    for (const auto& l : lives)
        if (l.id == id) return l.shown;
    return {};
}

SwKnob& SwarmulatorPanel::knob (const char* id, float cx, float cy, float radius)
{
    auto k = std::make_unique<SwKnob> (proc.getValueTreeState(), id);
    // the bounds hold the gold range arc too, 4 units outside the skirt (it is drawn by the knob, so it dims with it)
    const float ring = radius + 4.0f;
    k->setBounds (juce::Rectangle<float> (cx - ring - 2.0f, cy - ring - 2.0f, 2.0f * ring + 4.0f, 2.0f * ring + 4.0f).toNearestInt());
    k->setName (id);
    addAndMakeVisible (*k);
    auto& r = *k;
    byId.push_back ({ id, k.get() });
    owned.push_back (std::move (k));
    return r;
}

SwSegments& SwarmulatorPanel::segs (const char* id, juce::StringArray labels, juce::Rectangle<float> r, Kind kind, float rowH)
{
    auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.getValueTreeState().getParameter (id));
    jassert (p != nullptr);
    auto s = std::make_unique<SwSegments> (*p, std::move (labels), kind, rowH);
    s->setBounds (r.toNearestInt());
    s->setName (id);
    addAndMakeVisible (*s);
    auto& ref = *s;
    byId.push_back ({ id, s.get() });
    owned.push_back (std::move (s));
    return ref;
}

SwMenu& SwarmulatorPanel::menu (const char* id, const juce::String& name, juce::Rectangle<float> r)
{
    auto m = std::make_unique<SwMenu> (proc.getValueTreeState(), id, name);
    m->setBounds (r.toNearestInt());
    addAndMakeVisible (*m);
    auto& ref = *m;
    byId.push_back ({ id, m.get() });
    owned.push_back (std::move (m));
    return ref;
}

SwRouteLamp& SwarmulatorPanel::lamp (const char* id, int value, float cx, float cy, const juce::String& words, bool unplugs)
{
    auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.getValueTreeState().getParameter (id));
    jassert (p != nullptr);
    auto l = std::make_unique<SwRouteLamp> (*p, value, words, unplugs);
    l->setBounds (juce::Rectangle<float> (cx - SwRouteLamp::kLampX, cy - 7.0f, SwRouteLamp::widthFor (words), 14.0f).toNearestInt());
    const auto name = juce::String (id) + ":" + juce::String (value);
    l->setName (name);
    addAndMakeVisible (*l);
    auto& ref = *l;
    byId.push_back ({ name, l.get() });
    owned.push_back (std::move (l));
    return ref;
}

// A control's name with its baseline at y, dimmed with its control.
void SwarmulatorPanel::caption (const char* id, const juce::String& words, float x, float y, J just)
{
    const juce::String owner (id);
    const float w = widthOf (words, labelFont()) + 2.0f;
    const float left = just == J::centredLeft ? x : x - w * 0.5f;
    lives.push_back ({ owner + "/name", { left - 1.0f, y - 10.0f, w + 2.0f, 12.0f },
                       [this, owner] { return juce::String (isDimmed (owner) ? "d" : "l"); },
                       [x, y, words, just] (juce::Graphics& g, const juce::String& s)
                       {
                           textIn (g, words, labelFont(), x, y, text().withMultipliedAlpha (s == "d" ? dimAlpha : 1.0f), just);
                       }, {} });
}

// A value text with its baseline at y, dimmed with its control.
void SwarmulatorPanel::value (const juce::String& id, const juce::String& owner, float x, float y, float width, J just,
                              std::function<juce::String()> textNow)
{
    const float left = just == J::centredLeft ? x : x - width * 0.5f;
    lives.push_back ({ id, { left, y - 9.0f, width, 12.0f },
                       [this, owner, textNow] { return textNow() + (isDimmed (owner) ? "\n" : ""); },
                       [x, y, just] (juce::Graphics& g, const juce::String& s)
                       {
                           const bool dim = s.endsWithChar ('\n');
                           smallText (g, dim ? s.dropLastCharacters (1) : s, x, y, 9.5f, 0.2f, just,
                                      muted().withMultipliedAlpha (dim ? dimAlpha : 1.0f));
                       }, {} });
}

void SwarmulatorPanel::attachPopups (juce::Component* parent)
{
    for (auto& c : owned)
        if (auto* k = dynamic_cast<juce::Slider*> (c.get()))      // the knobs and the Mix Scan fader
            k->setPopupDisplayEnabled (true, true, parent);
}

bool SwarmulatorPanel::isDimmed (const juce::String& id) const
{
    auto* c = findControl (id);
    return c != nullptr && dimOf (*c) < 1.0f;
}

// A control that does nothing at the moment is dimmed (it still works, so it can be set up in advance).
void SwarmulatorPanel::updateDimming()
{
    const auto P = proc.readParams();
    auto dim = [this] (const juce::String& id, bool off)
    {
        if (auto* c = findControl (id)) setDim (*c, off);
    };
    using namespace SwParams;
    namespace sw = swarmulator;

    dim (scGain, ! sw::isPatched (P, sw::PatSidechain));
    const bool noSource = ! sw::isPatched (P, sw::PatSource);
    for (const char* id : { srcRatio, srcFine, srcKeys, srcWave }) dim (id, noSource);
    const bool noLfo = ! sw::isPatched (P, sw::PatLfo);
    for (const char* id : { lfoRate, lfoWave }) dim (id, noLfo);

    dim (fmDepth, P.fmFrom == sw::PatOff);
    dim (fmType, P.fmFrom == sw::PatOff);

    // PWM only changes a square or pulse
    const bool pulse = P.subMode >= sw::SubSquare;
    dim (pwmAmount, ! pulse || P.pwmFrom == sw::PatOff);
    for (const auto& c : kColumns)
        dim (juce::String (pwmFrom) + ":" + juce::String (c.patch), ! pulse);
    for (const char* id : { pwmRate, pwmDepth }) dim (id, P.subMode != sw::SubPwm);

    // CTRL does nothing without a source, or when what it moves is out of use
    const bool useless = (P.ctrlTo == sw::CtrlDegree && ! P.diatonic)
                      || ((P.ctrlTo == sw::CtrlOffset || P.ctrlTo == sw::CtrlGlobal) && P.diatonic);
    dim (ctrlAmount, P.ctrlFrom == sw::PatOff || useless);
    dim (ctrlTo, P.ctrlFrom == sw::PatOff);

    // Diatonic chords take the place of the offset and of the Super-saw / Chord switch
    for (const char* id : { chordScale, chordDegree, voicing }) dim (id, ! P.diatonic);
    for (const char* id : { offset, globalDetune, notes }) dim (id, P.diatonic);

    // Drone: no velocity and one voice; the envelope matters only if it is patched somewhere and turned up
    const bool drone = P.ampMode == sw::AmpDrone;
    const bool envUsed = (P.fmFrom == sw::PatEnvelope && P.fmDepth > 0.0f)
                      || (pulse && P.pwmFrom == sw::PatEnvelope && P.pwmAmount != 0.0f)
                      || (P.ctrlFrom == sw::PatEnvelope && P.ctrlAmount != 0.0f && ! useless);
    for (const char* id : { envAttack, envDecay, envSustain, envRelease })
        dim (id, drone && ! envUsed);
    for (const char* id : { SwParams::velocity, SwParams::voices })
        dim (id, drone);

    // Spread needs a stereo track
    dim (spread, proc.getMainBusNumOutputChannels() == 1);
}

// Reads the newest part of the recording and turns it into points: a steady picture of three cycles of oscillator 1's
// pitch, or, for notes too low for that, the newest 1024 samples.
void SwarmulatorPanel::updateScope()
{
    constexpr int N = 2048;
    float raw[N], ref[N];
    auto& engine = proc.getEngine();
    const int end = engine.scopePosition();
    engine.scopeCopy (swarmulator::Engine::kScopeMix, raw, N, end);
    engine.scopeCopy (swarmulator::Engine::kScopeTrigger, ref, N, end);

    double peakV = 0.0;
    for (float v : raw) peakV = std::max (peakV, (double) std::fabs (v));

    double first = -1.0, last = -1.0;
    int count = 0;
    bool below = ref[0] < -0.02f;
    for (int i = 1; i < N; ++i)
    {
        if (ref[i] < -0.02f) below = true;
        else if (below && ref[i] >= 0.0f)
        {
            const double pos = (double) (i - 1) + (0.0 - ref[i - 1]) / std::max (1.0e-9, (double) ref[i] - ref[i - 1]);
            if (first < 0.0) first = pos;
            last = pos;
            ++count;
            below = false;
        }
    }
    double start = (double) (N - 1024), window = 1024.0;
    if (count >= 2)
    {
        const double period = (last - first) / (double) (count - 1);
        const int cycles = std::min (3, (int) std::floor (((double) N - 2.0 - first) / period));
        if (period >= 4.0 && cycles >= 1) { start = first; window = period * (double) cycles; }
    }

    // scaled to fit (the mix can be quiet or loud); the scale follows slowly
    const float want = peakV > 1.0e-4 ? (float) (0.95 / peakV) : mixGain;
    mixGain += 0.3f * (juce::jlimit (0.5f, 200.0f, want) - mixGain);
    const int w = (int) trace.size() - 1;
    for (int i = 0; i <= w; ++i)
    {
        const double pos = start + window * (double) i / (double) w;
        const int k = juce::jlimit (0, N - 2, (int) pos);
        const float fr = (float) (pos - (double) k);
        trace[(size_t) i] = (raw[k] + (raw[k + 1] - raw[k]) * fr) * mixGain;
    }
}

juce::Array<juce::Rectangle<int>> SwarmulatorPanel::liveAreas() const
{
    juce::Array<juce::Rectangle<int>> a;
    for (const auto& l : lives) a.add (l.area.getSmallestIntegerContainer());
    return a;
}

// The Preset menu shows the entry chosen last ("Custom" for a saved state that does not say).
void SwarmulatorPanel::updatePresetMenu()
{
    const int shown = proc.shownPreset();
    if (shown >= 0)
        presetMenu.setSelectedId (shown + 1, juce::dontSendNotification);
    else
    {
        presetMenu.setSelectedId (0, juce::dontSendNotification);
        presetMenu.setText ("Custom", juce::dontSendNotification);
    }
    shownPresetId = shown;
}

void SwarmulatorPanel::timerCallback()
{
    if (proc.shownPreset() != shownPresetId) updatePresetMenu();
    updateDimming();
    outLevel = std::max (proc.getEngine().takeOutputPeak(), outLevel * 0.82f);
    sideLevel = std::max (proc.getEngine().takeSidechainPeak(), sideLevel * 0.82f);
    updateScope();
    tickAreas.clearQuick();
    for (auto& l : lives)
    {
        const auto now = l.state();
        if (l.always || now != l.shown)
        {
            l.shown = now;
            tickAreas.add (l.area.getSmallestIntegerContainer());
            repaint (tickAreas.getLast());
        }
    }
}

void SwarmulatorPanel::paintOverChildren (juce::Graphics& g)
{
    for (const auto& l : lives)
        if (g.clipRegionIntersects (l.area.getSmallestIntegerContainer()))
            l.draw (g, l.shown);
}

// ------------------------------------------------------------------------------------------------ fixed artwork

std::vector<juce::Rectangle<float>> SwarmulatorPanel::textBoxes()
{
    std::vector<juce::Rectangle<float>> boxes;
    textLog() = &boxes;
    juce::Image img (juce::Image::ARGB, panelW, panelH, true);
    juce::Graphics g (img);
    paintArt (g);
    for (const auto& l : lives)
        l.draw (g, l.shown);
    textLog() = nullptr;
    return boxes;
}

void SwarmulatorPanel::paintArt (juce::Graphics& g)
{
    g.setColour (panel());
    g.fillRoundedRectangle (0.0f, 0.0f, (float) panelW, (float) panelH, 12.0f);

    // Header: the title between two gold ornament lines
    textIn (g, "SWARMULATOR", titleFont(), 410.0f, titleBaseline, goldText(), J::centred);
    g.setColour (gold());
    g.fillRect (90.0f, 24.55f, 172.0f, 0.9f);
    g.fillRect (558.0f, 24.55f, 134.0f, 0.9f);
    g.drawEllipse (266.0f - 2.2f, 25.0f - 2.2f, 4.4f, 4.4f, 0.9f);
    g.drawEllipse (554.0f - 2.2f, 25.0f - 2.2f, 4.4f, 4.4f, 0.9f);

    // Preset row
    rowTitle (g, "PRESET", 18.0f, 66.0f);
    rowTitle (g, "QUALITY", 700.0f, 66.0f, J::centredRight);

    // Row A: sources and playing
    frame (g, 14, kAY, 104, kAH, "SIDE CH", 14);
    frame (g, 126, kAY, 280, kAH, "SOURCE OSC");
    inset (g, kSourceBox);
    frame (g, 414, kAY, 188, kAH, "LFO");
    inset (g, kLfoBox);
    frame (g, 610, kAY, 196, kAH, "PLAY");
    label (g, "GLIDE", 738, 168);

    // The patch bay. A source's line runs down; a destination's row runs across.
    frame (g, 14, kPY, 792, kPH, "PATCH");
    for (const auto& c : kColumns)
    {
        const bool outer = c.name == nullptr;
        stroke (g, c.x, outer ? kAY + kAH : 204.0f, c.x, kRowY[2]);
        if (! outer) smallText (g, c.name, c.x, 199.0f, 9.0f, 0.6f);
        else dot (g, c.x, kAY + kAH);
    }
    const char* rowNames[3] = { "TO FM", "TO PWM", "TO CTRL" };
    for (int r = 0; r < 3; ++r)
    {
        rowTitle (g, rowNames[r], 26.0f, kRowY[r] + 4.0f);
        stroke (g, 96.0f, kRowY[r], 540.0f, kRowY[r]);
        arrow (g, 540.0f, kRowY[r], 0);
    }

    // Tuning and diatonic chords
    frame (g, 14, kTY, 396, kTH, "TUNE");
    label (g, "COARSE", 50, 381);
    label (g, "FINE", 134, 381);
    frame (g, 418, kTY, 388, kTH, "DIATONIC CHORDS");

    // The notes (tuned, or built into a chord) go into all four oscillators
    stroke (g, 212, kTY + kTH, 212, kNoteBus);
    stroke (g, 612, kTY + kTH, 612, kNoteBus);
    stroke (g, kNoteIn[0], kNoteBus, 612, kNoteBus);

    // The four oscillators
    frame (g, kOsc1X, kOY, kOsc1W, kOH, "OSC 1");
    inset (g, kSubBox);
    smallText (g, "AUTO PWM", 26.0f, 505.0f, 9.0f, 1.0f, J::centredLeft);
    for (int i = 0; i < 3; ++i)
    {
        const float x = kOscX[i];
        frame (g, x, kOY, kOscW, kOH, "OSC " + juce::String (i + 2), 14);
        juce::Path ramp;
        ramp.startNewSubPath (x + 24, 478);
        ramp.lineTo (x + 46, 462); ramp.lineTo (x + 46, 478);
        ramp.lineTo (x + 68, 462); ramp.lineTo (x + 68, 478);
        g.setColour (text());
        g.strokePath (ramp, juce::PathStrokeType (1.2f));
        label (g, "DETUNE", x + 46, 545);
    }
    for (const float x : kMeterX)
        inset (g, { x, kMeterY, 12.0f, kMeterH });
    for (const float x : kNoteIn)
    {
        stroke (g, x, kNoteBus, x, kOY);
        arrow (g, x, kOY - 0.5f, 1);
        dot (g, x, kNoteBus);
    }

    // The offset
    frame (g, 610, kOY, 196, kOH, "OFFSET");
    for (int i = 0; i < 3; ++i)
    {
        smallText (g, "OSC " + juce::String (i + 2), kIntervalX[i], 513.0f, 9.0f, 1.2f);
        inset (g, { kIntervalX[i] - 28.0f, 521.0f, 56.0f, 24.0f });
    }
    // ... reaches oscillators 2, 3 and 4
    stroke (g, kOffIn[0], kOffBus, 708, kOffBus);
    stroke (g, 708, kOY + kOH, 708, kOffBus);
    for (const float x : kOffIn)
    {
        stroke (g, x, kOffBus, x, kOY + kOH);
        arrow (g, x, kOY + kOH + 0.5f, 2);
        dot (g, x, kOffBus);
    }

    // The oscillators' sounds run down into the mixer (hopping over the offset's line)
    stroke (g, kOut[0], kOY + kOH, kOut[0], kMixBus);
    for (int i = 1; i < 4; ++i)
        strokeHop (g, kOut[i], kOY + kOH, kMixBus, kOffBus);
    stroke (g, kOut[0], kMixBus, kOut[3], kMixBus);
    stroke (g, 410, kMixBus, 410, kMY);
    arrow (g, 410, kMY - 0.5f, 1);
    for (const float x : kOut)
        dot (g, x, kMixBus);

    // Mix profile and output wave
    frame (g, 14, kMY, 622, kMH, "MIX PROFILE");
    inset (g, kGraph);
    frame (g, 644, kMY, 162, kMH, "OUTPUT WAVE", 14);
    inset (g, kScope);
    stroke (g, 636, 628, 644, 628);
    arrow (g, 644, 628, 0);

    // Envelope and output: the mix runs on through the amp, which the envelope works
    frame (g, 14, kEY, 470, kEH, "ENVELOPE");
    frame (g, 492, kEY, 314, kEH, juce::String::fromUTF8 ("AMP \xc2\xb7 OUT"));
    stroke (g, 410, kMY + kMH, 410, 673);
    stroke (g, 410, 673, 668, 673);
    stroke (g, 668, 673, 668, kEY);
    arrow (g, 668, kEY - 0.5f, 1);
    stroke (g, 484, 708, 492, 708);
    arrow (g, 492, 708, 0);
    const char* db[5] = { "-36", "-24", "-12", "-6", "0" };
    for (int i = 0; i < 5; ++i)
        smallText (g, db[i], kOutLampX + kOutLampStep * (float) i, 728.0f, 8.5f, 0.0f);
}

// ================================================================================================ editor

SwarmulatorAudioProcessorEditor::SwarmulatorAudioProcessorEditor (SwarmulatorAudioProcessor& p)
    : juce::AudioProcessorEditor (p), proc (p), panel (p)
{
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, panelW, panelH);
    panel.attachPopups (this);
    panel.onZoomChosen = [this] (int z) { applyZoom (z); };
    setResizable (false, false);
    applyZoom (proc.getZoom());
}

void SwarmulatorAudioProcessorEditor::applyZoom (int z)
{
    proc.setZoom (z);
    const float s = SwarmulatorAudioProcessor::kZooms[proc.getZoom()];
    setSize (juce::roundToInt ((float) panelW * s), juce::roundToInt ((float) panelH * s));
}

void SwarmulatorAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (window());
}

void SwarmulatorAudioProcessorEditor::resized()
{
    const float s = (float) getWidth() / (float) panelW;
    panel.setTransform (juce::AffineTransform::scale (s));
}
