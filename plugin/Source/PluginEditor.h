// The SWARMULATOR panel in the "gold sections" look. Laid out at 820 x 756 units like the approved draft (2026-12-08) and
// scaled to the window by the Zoom menu (75% to 200%, saved with the project).
//
// Drawing is split in two so the panel stays light to draw (as in TONALATOR):
//   - the fixed artwork (frames, titles, labels, the patch bay's lines, the flow lines) is a child component drawn once
//     into a stored picture (again only when the window opens or the zoom changes);
//   - 30 times a second only the live parts are redrawn: the four oscillators' notes and level meters, the mix profile's
//     cursor, the output wave, the lamps and any value text that has changed. Nothing is drawn while the window is closed.

#pragma once

#include "PluginProcessor.h"
#include "Controls.h"

class SwarmulatorPanel : public juce::Component, private juce::Timer
{
public:
    explicit SwarmulatorPanel (SwarmulatorAudioProcessor&);
    ~SwarmulatorPanel() override;

    void paintOverChildren (juce::Graphics&) override;
    void attachPopups (juce::Component* parent);
    void tickNow() { timerCallback(); }     // for the check program: what the timer does 30 times a second

    std::function<void (int)> onZoomChosen;
    juce::ComboBox& getZoomMenu() { return zoomMenu; }

    // For the check program: the fixed artwork layer, and the areas that can be redrawn 30 times a second (panel units).
    juce::Component& getBackdrop() { return backdrop; }
    juce::Array<juce::Rectangle<int>> liveAreas() const;
    // For the check program: what the last tick asked to have redrawn (panel units).
    const juce::Array<juce::Rectangle<int>>& lastTickAreas() const { return tickAreas; }
    // For the check program: the box of every text the artwork and the live parts draw now (panel units).
    std::vector<juce::Rectangle<float>> textBoxes();
    // For the check program: a control by its parameter id ("id:value" for a lamp), and the Preset menu.
    juce::Component* findControl (const juce::String& id) const;
    juce::ComboBox& getPresetMenu() { return presetMenu; }
    // For the check program: what a live part shows now ("" if there is none for that id).
    juce::String shownText (const juce::String& id) const;

private:
    struct Backdrop : public juce::Component
    {
        void paint (juce::Graphics& g) override { SwarmulatorPanel::paintArt (g); }
    };
    // One live part: where it is, how to draw it, and what it depends on (redrawn when that changes).
    struct Live
    {
        juce::String id;                                    // what it shows (a control's id, or a name of its own)
        juce::Rectangle<float> area;
        std::function<juce::String()> state;                // what is shown now
        std::function<void (juce::Graphics&, const juce::String&)> draw;
        juce::String shown;
        bool always = false;                                // redrawn every tick (the output wave)
    };

    static void paintArt (juce::Graphics&);
    void timerCallback() override;
    SwKnob& knob (const char* id, float cx, float cy, float radius);
    SwSegments& segs (const char* id, juce::StringArray labels, juce::Rectangle<float> r, SwSegments::Kind kind, float rowH = 15.0f);
    SwMenu& menu (const char* id, const juce::String& name, juce::Rectangle<float> r);
    SwRouteLamp& lamp (const char* id, int value, float cx, float cy, const juce::String& label = {}, bool unplugs = true);
    void caption (const char* id, const juce::String& words, float x, float y, juce::Justification just = juce::Justification::centred);
    void value (const juce::String& id, const juce::String& owner, float x, float y, float width, juce::Justification just,
                std::function<juce::String()> textNow);
    void makeCurves (int profile);
    void updateScope();
    void updateDimming();
    void updatePresetMenu();
    bool isDimmed (const juce::String& id) const;

    SwarmulatorAudioProcessor& proc;
    SwLookAndFeel lnf;
    Backdrop backdrop;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<std::pair<juce::String, juce::Component*>> byId;
    std::vector<Live> lives;
    juce::Array<juce::Rectangle<int>> tickAreas;
    juce::ComboBox presetMenu, zoomMenu;
    int shownPresetId = -2;                                    // what the Preset menu shows (see updatePresetMenu)
    std::vector<float> trace;                                  // the output wave's line, -1..+1
    juce::Path curves[4];                                      // the chosen mix profile's four lines, ready to fill
    int curvesFor = -1;
    float mixGain = 4.0f;
    float outLevel = 0.0f, sideLevel = 0.0f;                   // the lamps' levels (rise at once, fall gently)
};

class SwarmulatorAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit SwarmulatorAudioProcessorEditor (SwarmulatorAudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    SwarmulatorPanel& getPanel() { return panel; }

private:
    void applyZoom (int zoomIndex);
    SwarmulatorAudioProcessor& proc;
    SwarmulatorPanel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SwarmulatorAudioProcessorEditor)
};
