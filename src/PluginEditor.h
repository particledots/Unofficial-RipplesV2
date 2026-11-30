// The Kawanami V2 panel. Laid out at 760 x 668 units (the "gold sections" look of the Anamnesis plugin), no zoom menu.
//
// Drawing is split in two so the panel stays light to draw:
//   - the fixed artwork (frames, titles, labels, knob arcs, flow lines, the curve's grid) is a child component drawn
//     once into a stored picture (redrawn only when the window opens or the display scale changes);
//   - 30 times a second only the live areas are redrawn, and only when something changed: the filter curve, the two
//     lamp rows and the FM bar, the hint text and the ten value texts under the knobs.
// Nothing here touches the sound or the control list: the controls are the same parameters as before.

#pragma once

#include "PluginProcessor.h"
#include "Controls.h"
#include <map>

// A text on the panel and the room it has (panel units, x only), for the check program.
struct Ripples2FitItem
{
    juce::String what, text;
    juce::Font font;
    float x0, x1;
};

class Ripples2Panel : public juce::Component, private juce::Timer
{
public:
    explicit Ripples2Panel (UnofficialRipples2Processor&);
    ~Ripples2Panel() override;

    void paintOverChildren (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    // For the check program
    juce::Component& getBackdrop() { return backdrop; }
    static juce::Array<juce::Rectangle<int>> liveAreas();       // the areas redrawn 30 times a second (panel units)
    static std::vector<Ripples2FitItem> fitItems();             // every text and the room it has
    static std::vector<juce::String> allHints();                // the 15 hover texts
    static juce::String defaultHint();
    static constexpr int kHintLines = 3, kHintWidth = 706;      // the hint box takes at most 3 lines of this width
    const juce::String& getHintText() const { return hintBox.text; }
    void showHintFor (juce::Component*);                        // as if the pointer were over it (nullptr: nothing)
    void refreshLive() { tick(); }                              // one 30 Hz update, now

private:
    struct Backdrop : public juce::Component
    {
        explicit Backdrop (Ripples2Panel& p) : owner (p) {}
        void paint (juce::Graphics& g) override { owner.paintBackdrop (g); }
        Ripples2Panel& owner;
    };
    struct HintBox : public juce::Component
    {
        HintBox() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics&) override;
        juce::String text;
    };

    void timerCallback() override { tick(); }
    void tick();
    void paintBackdrop (juce::Graphics&);
    void paintCurve (juce::Graphics&) const;
    void paintMeters (juce::Graphics&) const;
    double p (const char* id) const { return (double) *proc.apvts.getRawParameterValue (id); }

    UnofficialRipples2Processor& proc;
    AnmLookAndFeel lnf;
    Backdrop backdrop { *this };
    HintBox hintBox;
    std::vector<std::unique_ptr<AnmKnob>> knobs;
    std::vector<std::unique_ptr<AnmSegments>> segments;
    AnmKnob* vcaKnob = nullptr;
    std::map<juce::Component*, juce::String> hints;

    // what the live areas show now (so they are redrawn only when it changes)
    float clipShown = 0.0f, scShown = 0.0f, fmShown = 0.0f;
    bool scConn = false, vcaOn = true;
    double lastSig = -1.0;
    int lastClipKey = -1, lastScKey = -1, lastFmKey = -1;
};

class Ripples2Editor : public juce::AudioProcessorEditor
{
public:
    explicit Ripples2Editor (UnofficialRipples2Processor&);
    void paint (juce::Graphics&) override;
    Ripples2Panel& getPanel() { return panel; }

private:
    Ripples2Panel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Ripples2Editor)
};
