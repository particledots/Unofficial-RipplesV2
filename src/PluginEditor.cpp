#include "PluginEditor.h"

using namespace AnmStyle;
using namespace ripples2;
using Kind = AnmSegments::Kind;

namespace
{
    constexpr float kRing = 31.0f;                   // the gold range arc's radius

    // Knobs: centre (panel units), label and the room the label has (x0..x1). The order is the order on the panel.
    struct KnobSpec { const char* id; const char* label; float x, y, x0, x1; };
    constexpr KnobSpec kKnobs[] = {
        { "trim",    "TRIM",         66.0f, 102.0f,  23.0f, 109.0f }, { "ingain", "INPUT STAGE",  168.0f, 102.0f, 118.0f, 218.0f },
        { "in2",     "SIDECHAIN IN", 270.0f, 102.0f, 222.0f, 318.0f },
        { "fm",      "FM AMOUNT",    514.0f, 102.0f, 469.0f, 559.0f }, { "fmatk",  "ATTACK",       604.0f, 102.0f, 559.0f, 649.0f },
        { "fmdec",   "DECAY",        694.0f, 102.0f, 653.0f, 737.0f },
        { "freq",    "FREQUENCY",    604.0f, 292.0f, 559.0f, 649.0f }, { "reso",   "RESONANCE",    694.0f, 292.0f, 653.0f, 737.0f },
        { "vca",     "LP VCA LEVEL", 604.0f, 494.0f, 556.0f, 652.0f }, { "outgain", "OUTPUT",       694.0f, 494.0f, 656.0f, 737.0f } };

    // Switches: parameter id, kind, bounds
    struct SegSpec { const char* id; Kind kind; juce::Rectangle<int> r; };

    // Section frames, each with its title set into the top line
    struct Frame { float x, y, w, h; const char* title; };
    constexpr Frame kFrames[] = { { 14.5f, 48.5f, 312.0f, 168.0f, "INPUTS" },
                                  { 338.5f, 48.5f, 407.0f, 168.0f, "FM" },
                                  { 14.5f, 238.5f, 731.0f, 180.0f, "FILTER" },
                                  { 14.5f, 440.5f, 731.0f, 128.0f, "OUTPUT" },
                                  { 14.5f, 580.5f, 731.0f, 62.0f, "HINT" } };

    // Row titles (baseline y) and the room each has to the right
    struct RowSpec { const char* text; float x, y, room; };
    constexpr RowSpec kRows[] = { { "FM SOURCE", 350.0f, 78.5f, 150.0f }, { "FILTER SHAPE", 28.0f, 395.5f, 140.0f },
                                  { "RESONANCE TAPER", 556.0f, 376.5f, 177.0f }, { "SLOPE", 26.5f, 522.5f, 200.0f } };

    // The filter curve's box (panel units) and the two lamp rows
    constexpr float cvx = 26.5f, cvy = 258.5f, cvw = 518.0f, cvh = 120.0f;
    constexpr float iy1 = 187.0f, iy2 = 203.0f;       // baselines of the INPUT CLIP and SIDECHAIN rows (and of FM NOW)
    constexpr float scBarX = 256.0f, scBarW = 56.0f;  // the sidechain level bar
    constexpr float fmBarX = 546.0f, fmBarW = 100.0f; // the FM now bar
    constexpr float fmTextX = 482.0f, fmEndX = 656.0f;
    constexpr float kFmFullOct = 5.0f;                // a full FM bar = 5 octaves

    const juce::Font& capsFont()  { static const juce::Font f = font (11.0f, false, 2.0f); return f; }
    const juce::Font& rowFont()   { static const juce::Font f = font (11.0f, false, 1.5f); return f; }
    const juce::Font& listFont()  { static const juce::Font f = font (11.0f, false, 1.2f); return f; }
    const juce::Font& meterFont() { static const juce::Font f = font (11.0f, false, 1.3f); return f; }
    const juce::Font& axisFont()  { static const juce::Font f = font (10.0f, false, 0.5f); return f; }
    const juce::Font& capFont()   { static const juce::Font f = font (11.0f, false, 1.0f); return f; }
    juce::String footerText()     { return juce::String::fromUTF8 ("FOUR-POLE FILTER  \xc2\xb7  MODELLED FROM A PUBLISHED CIRCUIT"); }
    juce::String shapeNote()      { return juce::String::fromUTF8 ("SMALL SIGNALS  \xc2\xb7  NOT A MEASUREMENT"); }

    // The labels shown for a switch (the same words as before; the short lists in capitals like the rest of the panel).
    juce::StringArray labelsFor (const juce::String& id)
    {
        if (id == "output") return { "LOW-PASS", "BAND-PASS", "HIGH-PASS" };
        if (id == "slope")  return { "12 dB", "24 dB" };
        if (id == "taper")  return { "SMOOTH", "AS DRAWN" };
        if (id == "fmsrc")  return { "SIDECHAIN", "OWN INPUT", "ENVELOPE", "PING ENV." };
        if (id == "ping")   return { "FIRE PING" };
        jassertfalse;
        return {};
    }

    std::vector<SegSpec> segSpecs()
    {
        const int pingW = juce::roundToInt (AnmSegments::naturalWidth ("FIRE PING", Kind::Momentary));
        return { { "fmsrc",  Kind::List,      { 350, 93, 100, 72 } },
                 { "ping",   Kind::Momentary, { 350, 170, pingW, 34 } },
                 { "taper",  Kind::Pill,      { 556, 382, 177, 22 } },
                 { "output", Kind::Pill,      { 27, 474, 518, 22 } },
                 { "slope",  Kind::Pill,      { 27, 530, 259, 22 } } };
    }

    // The hover texts (the same words as before the restyle)
    struct HintSpec { const char* id; const char* text; };
    const HintSpec kHints[] = {
        { "freq",    "FREQUENCY: where the filter acts (the pole frequency of each of the four stages, 5 Hz to 21.7 kHz). The dashed line on the curve marks it." },
        { "reso",    "RESONANCE: the peak at the cutoff. It self-oscillates (rings by itself, at the FREQUENCY pitch) near 88% on SMOOTH, or at 77% on AS DRAWN." },
        { "vca",     "LP VCA LEVEL: how loud the low-pass output is. In the real module this is the low-pass VCA's level. It only works for the LOW-PASS output and does nothing for the band-pass and high-pass." },
        { "ingain",  "INPUT STAGE: the module's input level knob (-14 to +3.6 dB). Hot signals are rounded off by a soft clipper in the input stage; the INPUT CLIP light shows when that is happening." },
        { "trim",    "TRIM: extra gain before the input stage, for quiet or loud tracks (not on the real module). Raise it to push into the input stage's soft clip." },
        { "outgain", "OUTPUT: gain after the filter (not on the real module). 0 dB = the module's own level, where 0 dBFS = 10 V." },
        { "fm",      "FM AMOUNT: how far the FM source moves the frequency (100% = 5 octaves for a full-scale signal). Negative pushes the frequency down instead of up." },
        { "fmatk",   "ATTACK: rise time of the ENVELOPE and PING ENV. sources." },
        { "fmdec",   "DECAY: fall time of the ENVELOPE and PING ENV. sources." },
        { "in2",     "SIDECHAIN IN: mixes the sidechain track into the filter's audio (the module's second input, about -10 dB, no clipping). Separate from FM: the sidechain can do both." },
        { "output",  "OUTPUT: which of the module's outputs you hear. Low-pass has its own VCA (LP VCA LEVEL). Band-pass is made from two or four stages; the high-pass is always 12 dB." },
        { "slope",   "SLOPE: 12 dB (two stages) or 24 dB (four stages) per octave. The high-pass is only 12 dB, so this has no effect on HIGH-PASS." },
        { "taper",   "RESONANCE TAPER: SMOOTH raises the resonance evenly and self-oscillates near 88%. AS DRAWN follows the schematic, so most of the resonance is packed near the top and it self-oscillates at 77%." },
        { "fmsrc",   "FM SOURCE: SIDECHAIN = the sidechain signal moves the frequency. OWN INPUT = the input does (audio-rate). ENVELOPE = the level of the sidechain (or the input) moves it. PING ENV. = the envelope fired by the FIRE PING button (or by automating it)." },
        { "ping",    "FIRE PING: click to fire the FM envelope once (rises over ATTACK, falls over DECAY). Set FM SOURCE to PING ENV. and raise FM AMOUNT. Like pinging the module with a trigger." } };

    // A path with softly rounded corners through the given points.
    juce::Path run (std::initializer_list<juce::Point<float>> pts)
    {
        juce::Path p;
        std::vector<juce::Point<float>> v (pts);
        p.startNewSubPath (v[0]);
        for (size_t i = 1; i < v.size(); ++i) p.lineTo (v[i]);
        return p.createPathWithRoundedCorners (4.0f);
    }

    void stroke (juce::Graphics& g, const juce::Path& p, float w = 0.9f, bool dotted = false)
    {
        g.setColour (gold());
        if (! dotted)
        {
            g.strokePath (p, juce::PathStrokeType (w));
            return;
        }
        juce::Path d;
        const float dash[2] = { 2.0f, 2.5f };
        juce::PathStrokeType (w).createDashedStroke (d, p, dash, 2);
        g.fillPath (d);
    }

    void node (juce::Graphics& g, float x, float y)
    {
        g.setColour (panel());
        g.fillEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f);
        g.setColour (gold());
        g.drawEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f, 0.9f);
    }

    // The curve's axes: frequency 20 Hz to 20 kHz (log), level -48 dB to +24 dB
    float xOf (double f) { return cvx + (float) (std::log (f / 20.0) / std::log (20000.0 / 20.0)) * cvw; }
    float yOf (double d) { return cvy + cvh - (float) ((juce::jlimit (-48.0, 24.0, d) + 48.0) / 72.0) * cvh; }

    juce::Rectangle<int> valueRect (const KnobSpec& k) { return { juce::roundToInt (k.x) - 40, juce::roundToInt (k.y) + 55, 80, 17 }; }
}

// ================================================================================================ panel

Ripples2Panel::Ripples2Panel (UnofficialRipples2Processor& pr) : proc (pr)
{
    setLookAndFeel (&lnf);

    // The fixed artwork, drawn once into a stored picture
    backdrop.setBounds (0, 0, panelW, panelH);
    backdrop.setInterceptsMouseClicks (false, false);
    backdrop.setBufferedToImage (true);
    addAndMakeVisible (backdrop);

    // Knobs, with their value under them (click it to type a value)
    auto hintFor = [] (const char* id) -> juce::String
    {
        for (const auto& h : kHints) if (juce::String (h.id) == id) return h.text;
        return {};
    };
    for (const auto& ks : kKnobs)
    {
        knobs.push_back (std::make_unique<AnmKnob> (proc.apvts, ks.id, true));
        auto& k = *knobs.back();
        k.setBounds (juce::roundToInt (ks.x) - AnmLookAndFeel::knobBoxW / 2, juce::roundToInt (ks.y) - 31, AnmLookAndFeel::knobBoxW, AnmLookAndFeel::knobBoxH);
        k.setComponentID (ks.id);
        addAndMakeVisible (k);
        k.sendLookAndFeelChange();      // the knob was built before it knew this panel's look: lay out its value box again
        hints[&k] = hintFor (ks.id);
        if (juce::String (ks.id) == "vca") vcaKnob = &k;
    }

    // The value texts (the same words as before the restyle)
    auto byId = [this] (const char* id) -> AnmKnob& { for (auto& k : knobs) if (k->getComponentID() == id) return *k; jassertfalse; return *knobs[0]; };
    auto ms = [] (double v) { return v < 10.0 ? juce::String (v, 1) + " ms" : v < 1000.0 ? juce::String ((int) std::lround (v)) + " ms" : juce::String (v / 1000.0, 2) + " s"; };
    byId ("fmatk").textFromValueFunction = ms;
    byId ("fmdec").textFromValueFunction = ms;
    byId ("freq").textFromValueFunction = [] (double v) { return v < 999.5 ? juce::String (v, v < 100.0 ? 1 : 0) + " Hz" : juce::String (v / 1000.0, 2) + " kHz"; };
    byId ("freq").valueFromTextFunction = [] (const juce::String& s) { const double v = s.getDoubleValue(); return s.containsIgnoreCase ("k") ? v * 1000.0 : v; };
    auto pct = [] (double v) { return juce::String ((int) std::lround (v * 100.0)) + " %"; };
    auto pctIn = [] (const juce::String& s) { return s.getDoubleValue() / 100.0; };
    for (const char* id : { "reso", "vca", "fm", "in2" })
    {
        byId (id).textFromValueFunction = pct;
        byId (id).valueFromTextFunction = pctIn;
    }
    auto dbf = [] (double v) { return juce::String (v, 1) + " dB"; };
    for (const char* id : { "ingain", "trim", "outgain" }) byId (id).textFromValueFunction = dbf;
    for (auto& k : knobs) k->updateText();

    // Switches
    for (const auto& s : segSpecs())
    {
        auto* prm = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (s.id));
        jassert (prm != nullptr);
        segments.push_back (std::make_unique<AnmSegments> (*prm, labelsFor (s.id), s.kind));
        auto& sg = *segments.back();
        sg.setBounds (s.r);
        sg.setComponentID (s.id);
        addAndMakeVisible (sg);
        hints[&sg] = hintFor (s.id);
    }

    hintBox.setBounds (26, 595, kHintWidth + 2, 44);
    hintBox.text = defaultHint();
    addAndMakeVisible (hintBox);

    vcaOn = p ("output") < 0.5;
    vcaKnob->setEnabled (vcaOn);
    addMouseListener (this, true);
    tick();
    startTimerHz (30);
}

Ripples2Panel::~Ripples2Panel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

juce::String Ripples2Panel::defaultHint()
{
    return "Hover over a control to see what it does.  Double-click a knob to reset it.  Everything can be automated.";
}

std::vector<juce::String> Ripples2Panel::allHints()
{
    std::vector<juce::String> v;
    for (const auto& h : kHints) v.push_back (h.text);
    return v;
}

void Ripples2Panel::showHintFor (juce::Component* c)
{
    juce::String t = defaultHint();
    for (auto* x = c; x != nullptr && x != this; x = x->getParentComponent())
    {
        auto it = hints.find (x);
        if (it != hints.end()) { t = it->second; break; }
    }
    if (t != hintBox.text)
    {
        hintBox.text = t;
        hintBox.repaint();
    }
}

void Ripples2Panel::mouseEnter (const juce::MouseEvent& e) { showHintFor (e.eventComponent); }
void Ripples2Panel::mouseExit (const juce::MouseEvent&)    { showHintFor (nullptr); }

void Ripples2Panel::HintBox::paint (juce::Graphics& g)
{
    g.setColour (muted());
    g.setFont (font (11.0f));
    g.drawFittedText (text, getLocalBounds().withWidth (kHintWidth), juce::Justification::topLeft, kHintLines, 1.0f);
}

juce::Array<juce::Rectangle<int>> Ripples2Panel::liveAreas()
{
    juce::Array<juce::Rectangle<int>> a;
    for (const auto& k : kKnobs) a.add (valueRect (k));                                 // the value under each knob
    a.add ({ (int) cvx - 1, (int) cvy - 1, (int) cvw + 3, (int) cvh + 3 });             // the filter curve
    a.add ({ 26, 175, 296, 34 });                                                       // INPUT CLIP and SIDECHAIN rows
    a.add ({ 476, 176, 230, 32 });                                                      // FM NOW row
    a.add ({ 26, 595, kHintWidth + 2, 44 });                                            // the hint text
    return a;
}

void Ripples2Panel::tick()
{
    auto fall = [] (float& shown, float now, float rate) { shown = now > shown ? now : shown + (now - shown) * rate; };
    fall (clipShown, proc.clipDb.load(), 0.15f);
    fall (scShown, proc.scLevel.load(), 0.2f);
    fall (fmShown, std::fabs (proc.fmNow.load()), 0.2f);
    scConn = proc.scConnected.load();

    // The LP VCA knob only matters for the low-pass output: dimmed otherwise
    const bool wantVca = p ("output") < 0.5;
    if (wantVca != vcaOn)
    {
        vcaOn = wantVca;
        vcaKnob->setEnabled (vcaOn);
        repaint (vcaKnob->getBounds().expanded (3));
    }

    // The curve moves only when a control that shapes it moved
    const double sig = p ("freq") + 3.1 * p ("reso") + 7.7 * p ("taper") + 13.0 * p ("output") + 17.0 * p ("slope") + 23.0 * p ("vca") + 29.0 * p ("ingain");
    if (std::fabs (sig - lastSig) > 1e-9)
    {
        lastSig = sig;
        repaint (liveAreas()[(int) std::size (kKnobs)]);
    }

    // The lamp rows and the FM bar: redrawn only when what they show changes (a tenth of a dB, a pixel of bar)
    const int clipKey = clipShown > 0.3f ? 1 + juce::roundToInt (clipShown * 10.0f) : 0;
    const int scKey = (scConn ? 1000 : 0) + juce::roundToInt (juce::jlimit (0.0f, 1.0f, scShown) * (scBarW - 2.0f));
    const int fmKey = juce::roundToInt (juce::jlimit (0.0f, 1.0f, fmShown / kFmFullOct) * (fmBarW - 2.0f));
    if (clipKey != lastClipKey || scKey != lastScKey)
    {
        lastClipKey = clipKey;
        lastScKey = scKey;
        repaint (liveAreas()[(int) std::size (kKnobs) + 1]);
    }
    if (fmKey != lastFmKey)
    {
        lastFmKey = fmKey;
        repaint (liveAreas()[(int) std::size (kKnobs) + 2]);
    }
}

std::vector<Ripples2FitItem> Ripples2Panel::fitItems()
{
    std::vector<Ripples2FitItem> v;
    for (const auto& f : kFrames)
        v.push_back ({ juce::String ("frame title ") + f.title, f.title, capsFont(), f.x + 18.0f, f.x + f.w - 18.0f });
    for (const auto& k : kKnobs)
        v.push_back ({ juce::String ("knob label ") + k.label, k.label, capsFont(), k.x0, k.x1 });
    for (const auto& r : kRows)
        v.push_back ({ juce::String ("row title ") + r.text, r.text, rowFont(), r.x, r.x + r.room });
    for (const auto& s : segSpecs())
    {
        const auto labels = labelsFor (s.id);
        const float x = (float) s.r.getX(), w = (float) s.r.getWidth();
        if (s.kind == Kind::List)
        {
            float frameRight = 745.5f;
            for (const auto& f : kFrames)
                if (x + 1.0f >= f.x && x + 1.0f <= f.x + f.w && (float) s.r.getY() + 1.0f >= f.y && (float) s.r.getY() + 1.0f <= f.y + f.h)
                    frameRight = f.x + f.w;
            for (const auto& l : labels)
                v.push_back ({ juce::String ("list ") + s.id + ": " + l, l, listFont(), x + 18.0f, juce::jmin (x + w, frameRight - 8.0f) });
        }
        else if (s.kind == Kind::Pill)
        {
            const float cell = (w - 1.0f) / (float) labels.size();
            for (int i = 0; i < labels.size(); ++i)
            {
                const float cx = x + 0.5f + cell * ((float) i + 0.5f);
                v.push_back ({ juce::String ("pill ") + s.id + ": " + labels[i], labels[i], listFont(), cx - cell * 0.5f + 14.0f, cx + cell * 0.5f - 4.0f });
            }
        }
        else
            v.push_back ({ juce::String ("button ") + s.id, labels[0], font (AnmDraw::labelSize, false, AnmDraw::labelSpacing),
                           x + 20.0f + AnmDraw::roundR + AnmDraw::roundTextGap, x + w });
    }
    // the lamp rows and the bars
    v.push_back ({ "meter INPUT CLIP", "INPUT CLIP  24.0 dB", meterFont(), 44.0f, 312.0f });
    v.push_back ({ "meter SIDECHAIN LEVEL", "SIDECHAIN LEVEL", meterFont(), 44.0f, scBarX - 6.0f });
    v.push_back ({ "meter SIDECHAIN none", "SIDECHAIN: NONE CONNECTED", meterFont(), 44.0f, scBarX - 6.0f });
    v.push_back ({ "meter FM NOW", "FM NOW", meterFont(), fmTextX, fmBarX - 6.0f });
    v.push_back ({ "meter 5 OCT", "5 OCT", meterFont(), fmEndX, 737.0f });
    // the curve's captions share one line under the curve, and its axis texts sit inside its box
    v.push_back ({ "curve captions", juce::String ("FILTER SHAPE") + "          " + shapeNote(), capFont(), cvx, cvx + cvw });
    v.push_back ({ "curve note", shapeNote(), capFont(), cvx + 100.0f, cvx + cvw - 2.0f });
    v.push_back ({ "axis -36 dB", "-36 dB", axisFont(), cvx + 4.0f, xOf (100.0) });
    v.push_back ({ "axis 100 Hz", "100 Hz", axisFont(), xOf (100.0) + 3.0f, xOf (1000.0) });
    v.push_back ({ "axis 1 kHz", "1 kHz", axisFont(), xOf (1000.0) + 3.0f, xOf (10000.0) });
    v.push_back ({ "axis 10 kHz", "10 kHz", axisFont(), xOf (10000.0) + 3.0f, cvx + cvw });
    v.push_back ({ "footer", footerText(), font (11.0f, false, 1.5f), 20.0f, 740.0f });
    return v;
}

// ------------------------------------------------------------------------------------------------ fixed artwork

void Ripples2Panel::paintBackdrop (juce::Graphics& g)
{
    g.setColour (panel());
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 12.0f);

    // Header: the title between two ornament lines
    textIn (g, titleString(), titleFont(), 380.0f, titleBaseline, goldText(), juce::Justification::centred);
    g.setColour (gold());
    g.fillRect (137.0f, 24.6f, ornamentLeftEnd - 137.0f, 0.8f);
    g.fillRect (ornamentRightStart, 24.6f, 623.0f - ornamentRightStart, 0.8f);
    g.fillEllipse (133.2f, 23.2f, 3.6f, 3.6f);
    g.fillEllipse (623.2f, 23.2f, 3.6f, 3.6f);
    textAt (g, "PARTICLEDOTS", 22.0f, 29.0f, muted(), 11.0f, juce::Justification::centredLeft, false, 2.5f);

    // Section frames, each with its title set into the top line
    for (const auto& f : kFrames)
    {
        g.setColour (gold());
        g.drawRoundedRectangle (f.x, f.y, f.w, f.h, 10.0f, 0.9f);
        const juce::String t (f.title);
        const float tw = widthOf (t, capsFont());
        const float tx = f.x + 18.0f;
        g.setColour (panel());
        g.fillRect (tx - 6.0f, f.y - 5.0f, tw + 12.0f, 10.0f);
        textIn (g, t, capsFont(), tx, f.y + 4.0f, goldText(), juce::Justification::centredLeft);
    }

    // The filter curve's box with its grid and axis texts (the curve itself is live)
    {
        g.setColour (gold().withAlpha (0.7f));
        g.drawRoundedRectangle (cvx, cvy, cvw, cvh, 6.0f, 0.6f);
        for (double f : { 100.0, 1000.0, 10000.0 })
        {
            g.setColour (gold().withAlpha (0.22f));
            g.drawLine (xOf (f), cvy, xOf (f), cvy + cvh, 0.6f);
            const juce::String lab = f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + " kHz" : juce::String ((int) f) + " Hz";
            textIn (g, lab, axisFont(), xOf (f) + 3.0f, cvy + cvh - 5.0f, muted(), juce::Justification::centredLeft);
        }
        for (int d : { -36, -24, -12, 0, 12 })
        {
            g.setColour (gold().withAlpha (d == 0 ? 0.45f : 0.22f));
            g.drawLine (cvx, yOf (d), cvx + cvw, yOf (d), 0.6f);
            textIn (g, juce::String (d) + " dB", axisFont(), cvx + 4.0f, yOf (d) - 3.0f, muted(), juce::Justification::centredLeft);
        }
        textIn (g, "FILTER SHAPE", rowFont(), 28.0f, cvy + cvh + 17.0f, goldText(), juce::Justification::centredLeft);
        textIn (g, shapeNote(), capFont(), cvx + cvw - 2.0f, cvy + cvh + 17.0f, muted(), juce::Justification::centredRight);
    }

    // Flow lines (each one true: see the README). Where a line ends on a control it ends in a node.
    //  - Trim feeds the input stage
    stroke (g, run ({ { 66.0f + kRing, 102.0f }, { 168.0f - kRing, 102.0f } }));
    //  - the sidechain also feeds the FM source (dotted: it only counts while FM SOURCE is Sidechain or Envelope)
    stroke (g, run ({ { 270.0f + kRing, 102.0f }, { 326.5f, 102.0f }, { 350.0f, 102.0f } }), 0.9f, true);
    node (g, 326.5f, 102.0f);
    node (g, 338.5f, 102.0f);
    //  - the input stage and the sidechain level run into the filter's audio
    stroke (g, run ({ { 168.0f, 216.5f }, { 168.0f, 238.5f }, { 168.0f, cvy } }));
    stroke (g, run ({ { 270.0f, 216.5f }, { 270.0f, 227.5f }, { 168.0f, 227.5f } }));
    g.setColour (gold());
    g.fillEllipse (166.0f, 225.5f, 4.0f, 4.0f);
    for (auto pt : { juce::Point<float> { 168.0f, 216.5f }, { 270.0f, 216.5f }, { 168.0f, 238.5f }, { 168.0f, cvy } })
        node (g, pt.x, pt.y);
    //  - FM runs into Frequency
    stroke (g, run ({ { 604.0f, 216.5f }, { 604.0f, 238.5f }, { 604.0f, 292.0f - kRing } }));
    node (g, 604.0f, 216.5f);
    node (g, 604.0f, 238.5f);
    //  - the filter feeds the output selector
    stroke (g, run ({ { 285.5f, 418.5f }, { 285.5f, 440.5f }, { 285.5f, 474.5f } }));
    for (float y : { 418.5f, 440.5f, 474.5f }) node (g, 285.5f, y);

    // The knobs' range arcs (7:30 round to 4:30) with a dot at each end, and their labels
    for (const auto& k : kKnobs)
    {
        juce::Path arc;
        arc.addCentredArc (k.x, k.y, kRing, kRing, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
        g.setColour (gold());
        g.strokePath (arc, juce::PathStrokeType (0.9f));
        const float d = kRing * 0.70710678f;
        g.fillEllipse (k.x - d - 1.8f, k.y + d - 1.8f, 3.6f, 3.6f);
        g.fillEllipse (k.x + d - 1.8f, k.y + d - 1.8f, 3.6f, 3.6f);
        textIn (g, k.label, capsFont(), k.x, k.y + 52.0f, text(), juce::Justification::centred);
    }

    // Row titles
    for (const auto& r : kRows)
        if (juce::String (r.text) != "FILTER SHAPE")
            textIn (g, r.text, rowFont(), r.x, r.y, goldText(), juce::Justification::centredLeft);

    // The two bars' frames and the fixed words next to them
    g.setColour (gold());
    g.drawRoundedRectangle (scBarX, iy2 - 8.0f, scBarW, 5.0f, 2.5f, 0.7f);
    g.drawRoundedRectangle (fmBarX, iy2 - 8.0f, fmBarW, 5.0f, 2.5f, 0.7f);
    textIn (g, "FM NOW", meterFont(), fmTextX, iy2, text(), juce::Justification::centredLeft);
    textIn (g, "5 OCT", meterFont(), fmEndX, iy2, muted(), juce::Justification::centredLeft);

    textIn (g, footerText(), font (11.0f, false, 1.5f), 380.0f, 662.5f, footer(), juce::Justification::centred);
}

// ------------------------------------------------------------------------------------------------ live drawing

void Ripples2Panel::paintCurve (juce::Graphics& g) const
{
    const juce::Rectangle<float> r (cvx, cvy, cvw, cvh);
    const double hz = p ("freq"), q = p ("reso");
    const bool smooth = p ("taper") < 0.5;
    const int src = sourceIndex ((int) std::lround (p ("output")), (int) std::lround (p ("slope")));
    const double iReso = resoCurrent (q, smooth), iVca = p ("vca") * kIVcaMax;
    const double ing = inputStageGain (UnofficialRipples2Processor::potForGain (std::pow (10.0, p ("ingain") / 20.0)));

    g.saveState();
    g.reduceClipRegion (r.getSmallestIntegerContainer());
    // the marker at the frequency
    {
        const float x = xOf (hz);
        const float dash[] = { 3.0f, 2.5f };
        g.setColour (text().withAlpha (0.75f));
        g.drawDashedLine (juce::Line<float> (x, cvy, x, cvy + cvh), dash, 2, 1.0f);
    }
    // the response (small signals), 2 pixels per step
    juce::Path path;
    bool started = false;
    const int W = (int) cvw;
    for (int i = 0; i <= W; i += 2)
    {
        const double f = 20.0 * std::pow (20000.0 / 20.0, (double) i / W);
        const double mag = std::abs (response (src, f, hz, iReso, iVca, ing));
        const float y = yOf (20.0 * std::log10 (std::max (mag, 1e-6)));
        const float x = cvx + (float) i;
        if (! started) { path.startNewSubPath (x, y); started = true; } else path.lineTo (x, y);
    }
    g.setColour (text());
    g.strokePath (path, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));
    g.restoreState();
}

void Ripples2Panel::paintMeters (juce::Graphics& g) const
{
    // INPUT CLIP: lit while the input stage's soft clipper is working, with how much
    const bool lit = clipShown > 0.3f;
    drawLamp (g, 35.0f, iy1 - 4.0f, lit, lit ? 3.2f : 3.0f);
    textIn (g, lit ? "INPUT CLIP  " + juce::String (clipShown, 1) + " dB" : juce::String ("INPUT CLIP"), meterFont(), 44.0f, iy1,
            lit ? lampText() : soft(), juce::Justification::centredLeft);

    // SIDECHAIN LEVEL: lit while a sidechain is connected, with a level bar
    drawLamp (g, 35.0f, iy2 - 4.0f, scConn, scConn ? 3.2f : 3.0f);
    textIn (g, scConn ? "SIDECHAIN LEVEL" : "SIDECHAIN: NONE CONNECTED", meterFont(), 44.0f, iy2,
            scConn ? text() : muted(), juce::Justification::centredLeft);
    const float scW = juce::jlimit (0.0f, 1.0f, scShown) * (scBarW - 2.0f);
    if (scW >= 1.5f)
    {
        g.setColour (text().withAlpha (0.85f));
        g.fillRoundedRectangle (scBarX + 1.0f, iy2 - 7.0f, scW, 3.0f, 1.5f);
    }

    // FM NOW: the FM being applied at the moment (a full bar = 5 octaves)
    const float fmW = juce::jlimit (0.0f, 1.0f, fmShown / kFmFullOct) * (fmBarW - 2.0f);
    if (fmW >= 1.5f)
    {
        g.setColour (text().withAlpha (0.85f));
        g.fillRoundedRectangle (fmBarX + 1.0f, iy2 - 7.0f, fmW, 3.0f, 1.5f);
    }
}

void Ripples2Panel::paintOverChildren (juce::Graphics& g)
{
    const auto clip = g.getClipBounds();
    if (clip.intersects (liveAreas()[(int) std::size (kKnobs)])) paintCurve (g);
    if (clip.intersects (liveAreas()[(int) std::size (kKnobs) + 1]) || clip.intersects (liveAreas()[(int) std::size (kKnobs) + 2])) paintMeters (g);
    if (! vcaOn)                        // LP VCA LEVEL does nothing for the band-pass and high-pass outputs: dimmed
    {
        g.setColour (panel().withAlpha (0.62f));
        g.fillRect (vcaKnob->getBounds().getCentreX() - 42, vcaKnob->getY() - 2, 84, 106);
    }
}

// ================================================================================================ editor

Ripples2Editor::Ripples2Editor (UnofficialRipples2Processor& pr) : juce::AudioProcessorEditor (pr), panel (pr)
{
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, panelW, panelH);
    setResizable (false, false);
    setSize (panelW, panelH);
}

void Ripples2Editor::paint (juce::Graphics& g)
{
    g.fillAll (window());
}
