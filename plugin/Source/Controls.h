// The panel's own controls: knobs, the Mix Scan fader, switches (pill rows, lamp lists, option lamps), patch lamps, menus,
// and the look. Copied from TONALATOR (names changed). Changed to match the approved draft: the menus are small rounded
// boxes with their text at the left, the fader is a slim slot, and a patch lamp can carry a smaller label.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Style.h"

class SwLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SwLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return SwStyle::menuFont(); }
    juce::Font getPopupMenuFont() override { return SwStyle::font (13.0f); }
    juce::Font getSliderPopupFont (juce::Slider&) override { return SwStyle::font (13.0f); }
    juce::Font getLabelFont (juce::Label&) override { return SwStyle::menuFont(); }

    // The room a closed menu has for its text (panel units): the text starts at the left and must not reach the arrow.
    static float menuTextRoom (const juce::ComboBox& box) { return (float) box.getWidth() - 26.0f; }
};

// A knob bound to one parameter: a black skirt with a cream cap and a dark pointer line, inside its gold range arc.
// The bounds are the arc's square plus 2 units, so the whole ring can be grabbed.
class SwKnob : public juce::Slider
{
public:
    SwKnob (juce::AudioProcessorValueTreeState&, const char* paramId);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// The Mix Scan fader: a horizontal slider with a cream cap on a slim slot. The cap's centre travels from kInset to
// width - kInset.
class SwFader : public juce::Slider
{
public:
    SwFader (juce::AudioProcessorValueTreeState&, const char* paramId);
    static constexpr float kInset = 10.0f;
    static constexpr float kTrackH = 8.0f;
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// A switch bound to one parameter, drawn in one of three ways:
//   Pill:   a row of choices in a gold pill; the chosen one is lit by a blue lamp. Segments are as wide as their labels need.
//   List:   choices stacked with a lamp each.
//   Option: one on/off lamp with its label.
class SwSegments : public juce::Component
{
public:
    enum class Kind { Pill, List, Option };
    SwSegments (juce::RangedAudioParameter&, juce::StringArray labels, Kind kind, float rowHeight = 15.0f);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    const juce::StringArray& getLabels() const { return labels; }
    // True when every label fits its segment / row (for the check program).
    bool labelsFit() const;
    // The width a pill needs at least for its labels; the width an Option needs.
    static float pillMinWidth (const juce::StringArray&);
    static float optionWidth (const juce::String& label);

private:
    std::vector<float> pillEdges() const;      // x of every segment border, 0 .. width
    juce::RangedAudioParameter& param;
    juce::StringArray labels;
    Kind kind;
    float rowH;
    int selected = 0;
    juce::ParameterAttachment attachment;
};

// One lamp of the patch bay, bound to a choice parameter: lit when the parameter is at 'value'. Clicking it patches that
// source; clicking it while lit unplugs the row (value 0). It may carry a label to the right of the lamp.
// All the lamps of a row share one parameter, so a row takes one source.
// The Mix Profile lamps are the same control with 'unplugs' off: clicking the lit one changes nothing.
class SwRouteLamp : public juce::Component
{
public:
    SwRouteLamp (juce::RangedAudioParameter&, int value, juce::String label = {}, bool unplugs = true);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { click(); }
    void click();                                  // what a mouse click does (also used by the check program)
    bool isLit() const { return selected == value; }
    static constexpr float kLampX = 7.0f;          // the lamp's centre, from the component's left edge
    static float widthFor (const juce::String& label);
    static juce::Font labelFontUsed() { return SwStyle::font (9.0f, false, 0.6f); }
    const juce::String& getLabel() const { return label; }
private:
    juce::RangedAudioParameter& param;
    int value;
    juce::String label;
    bool unplugs = true;
    int selected = 0;
    juce::ParameterAttachment attachment;
};

// A drop-down menu bound to a choice parameter.
class SwMenu : public juce::ComboBox
{
public:
    SwMenu (juce::AudioProcessorValueTreeState&, const char* paramId, const juce::String& name);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};
