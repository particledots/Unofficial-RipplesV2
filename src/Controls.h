// The panel's own controls: knobs and switches (pill rows, lamp lists, option lamps, round buttons), and the look of the
// value bubble. Reused from the Anamnesis plugin's panel (0.3.1).

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Style.h"

class AnmLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AnmLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    juce::Font getSliderPopupFont (juce::Slider&) override { return AnmStyle::font (13.0f); }

    // A knob with a value text box: the rotary part is the 62-unit square at the top, the value sits under the knob
    // (where the panel's label ends), so the value can still be clicked and typed.
    static constexpr int knobBoxW = 80, knobBoxH = 103, knobValueY = 86, knobValueH = 17;   // the slider's size and the value's place
    juce::Slider::SliderLayout getSliderLayout (juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    juce::Font getLabelFont (juce::Label&) override { return AnmStyle::font (11.0f); }
};

// A knob bound to one parameter: a black skirt with a cream cap and a dark pointer line. Its gold range arc is part of
// the panel's fixed artwork. Without a value box the bounds are the arc's square (62 x 62 units), so the whole ring can
// be grabbed. With a value box (withValue) the bounds are AnmLookAndFeel::knobBoxW x knobBoxH, centred on the knob.
class AnmKnob : public juce::Slider
{
public:
    AnmKnob (juce::AudioProcessorValueTreeState&, const char* paramId, bool withValue = false);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// A switch bound to one parameter, drawn in one of four ways:
//   Pill:   a row of choices in a gold pill (Mode, Polyphony); the chosen one is lit by a blue lamp.
//   List:   choices stacked with a lamp each (Exciter, Strum from, Pitch Snap, Model, Synth FX).
//   Option: one on/off lamp with its label (Mono Out).
//   Round:  one on/off round button with its label (Strum).
//   Momentary: a round button that is on only while it is pressed (Fire ping): press = 1, release = 0 a moment later.
class AnmSegments : public juce::Component
{
public:
    enum class Kind { Pill, List, Option, Round, Momentary };
    AnmSegments (juce::RangedAudioParameter&, juce::StringArray labels, Kind kind);
    ~AnmSegments() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    int selectedIndex() const { return selected; }
    const juce::StringArray& getLabels() const { return labels; }
    Kind getKind() const { return kind; }
    bool isToggle() const { return kind == Kind::Option || kind == Kind::Round; }

    // The width this switch needs for its labels (Option and Round), in panel units.
    static float naturalWidth (const juce::String& label, Kind kind);

private:
    juce::RangedAudioParameter& param;
    juce::StringArray labels;
    Kind kind;
    int selected = 0;
    juce::ParameterAttachment attachment;
    bool gestureOpen = false;
};

namespace AnmDraw
{
    // A round button (Strum) with its label, inside the area r.
    void roundButton (juce::Graphics&, juce::Rectangle<float> r, const juce::String& text, bool lit);
    inline constexpr float roundR = 13.0f;      // the button's radius
    inline constexpr float roundTextGap = 9.0f; // from the button's edge to its label
    inline constexpr float labelSize = 11.0f, labelSpacing = 1.6f;
}
