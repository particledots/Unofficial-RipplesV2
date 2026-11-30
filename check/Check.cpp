// Ripples2Check: runs the plugin layer and the panel without a host and without Logic.
//
//   1. The list of controls is exactly the one from before the restyle (same ids, order, versions, ranges, defaults,
//      menu lists), so saved projects and automation keep working.
//   2. Saved projects: a state saved before the restyle loads with every control as saved (also into an open panel),
//      and this version's state comes back exactly.
//   3. The panel: opens at 760 x 668; "KAWANAMI V2" fits its title area (measured, and checked in the drawn pixels at
//      100% and 200%); every control of the plugin is on the panel and live; every text fits its place (measured, and
//      nothing is drawn outside the frames or cut off); clicks reach the controls; the value texts and typed values
//      work as before; the hover texts fit; the ping button fires and lets go; LP VCA LEVEL dims for band-pass and
//      high-pass.
//   4. Drawing cost: the fixed artwork is a stored picture, and the 30-times-a-second update is much lighter than
//      drawing the whole panel every time.
//
// The build workflow runs it on every push and fails if any check fails.
// "--snapshot <folder>" writes pictures of the panel. "--write-golden" writes the golden files (made once, from the
// code before the restyle). Compiled with RIPPLES2_NO_PANEL it only does 1 and 2 (this is how the golden files were
// made from the old panel's code).

#include "PluginProcessor.h"
#ifndef RIPPLES2_NO_PANEL
 #include "PluginEditor.h"
#endif

#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

static int checks = 0, failures = 0;

#define CHECK(cond, ...)                                                   \
    do {                                                                   \
        ++checks;                                                          \
        if (! (cond)) {                                                    \
            std::printf ("FAIL line %d: %s   ", __LINE__, #cond);          \
            std::printf (__VA_ARGS__);                                     \
            std::printf ("\n");                                            \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

static std::vector<juce::RangedAudioParameter*> allParams (UnofficialRipples2Processor& proc)
{
    std::vector<juce::RangedAudioParameter*> v;
    for (auto* base : proc.getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (base))
            v.push_back (p);
    return v;
}
static juce::RangedAudioParameter* param (UnofficialRipples2Processor& proc, const char* id)
{
    auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (id));
    jassert (p != nullptr);
    return p;
}
static float realValue (juce::RangedAudioParameter* p) { return p->convertFrom0to1 (p->getValue()); }
static void setReal (juce::RangedAudioParameter* p, float v) { p->setValueNotifyingHost (p->convertTo0to1 (v)); }

// ------------------------------------------------------------------------------------------------ 1. the control list

static juce::StringArray dumpLayout (UnofficialRipples2Processor& proc)
{
    juce::StringArray out;
    for (auto* p : allParams (proc))
    {
        const char* type = dynamic_cast<juce::AudioParameterChoice*> (p) ? "choice"
                         : dynamic_cast<juce::AudioParameterBool*> (p)   ? "bool"
                         : dynamic_cast<juce::AudioParameterInt*> (p)    ? "int" : "float";
        const auto range = p->getNormalisableRange();
        juce::String line;
        line << p->paramID << "|" << p->getName (100) << "|v" << p->getVersionHint() << "|" << type
             << "|" << juce::String::formatted ("%.6g %.6g %.6g %.6g", range.start + 0.0f, range.end + 0.0f, range.interval + 0.0f, range.skew + 0.0f)
             << "|default " << juce::String::formatted ("%.6g", std::round (p->convertFrom0to1 (p->getDefaultValue()) * 1.0e4f) / 1.0e4f + 0.0f);
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p))
            line << "|" << c->choices.joinIntoString (";");
        out.add (line);
    }
    return out;
}

static juce::File goldenLayoutFile (const juce::File& dir) { return dir.getChildFile ("layout-before-restyle.txt"); }
static juce::File goldenStateFile (const juce::File& dir)  { return dir.getChildFile ("state-before-restyle.xml"); }

// A state with every control set away from its default (so loading it shows every control)
static void setEverything (UnofficialRipples2Processor& p)
{
    setReal (param (p, "freq"), 3333.0f);   setReal (param (p, "reso"), 0.55f);
    setReal (param (p, "taper"), 1.0f);     setReal (param (p, "output"), 1.0f);
    setReal (param (p, "slope"), 0.0f);     setReal (param (p, "vca"), 0.8f);
    setReal (param (p, "ingain"), -5.0f);   setReal (param (p, "trim"), 6.0f);
    setReal (param (p, "outgain"), -3.0f);  setReal (param (p, "in2"), 0.4f);
    setReal (param (p, "fm"), 0.5f);        setReal (param (p, "fmsrc"), 3.0f);
    setReal (param (p, "fmatk"), 20.0f);    setReal (param (p, "fmdec"), 700.0f);
    setReal (param (p, "ping"), 1.0f);
}

static void writeGoldenFiles (const juce::File& dir)
{
    dir.createDirectory();
    UnofficialRipples2Processor proc;
    goldenLayoutFile (dir).replaceWithText (dumpLayout (proc).joinIntoString ("\n") + "\n");
    setEverything (proc);
    juce::MemoryBlock mb;
    proc.getStateInformation (mb);
    if (auto xml = proc.getXmlFromBinary (mb.getData(), (int) mb.getSize()))
        goldenStateFile (dir).replaceWithText (xml->toString());
    std::printf ("golden files written to %s\n", dir.getFullPathName().toRawUTF8());
}

static void testControlList (const juce::File& goldenDir)
{
    UnofficialRipples2Processor proc;
    const auto now = dumpLayout (proc);
    juce::StringArray golden;
    golden.addLines (goldenLayoutFile (goldenDir).loadFileAsString());
    golden.removeEmptyStrings();
    CHECK (golden.size() == 15, "the golden control list has %d controls (15 expected)", golden.size());
    CHECK (now.size() == golden.size(), "the plugin has %d controls, the list from before the restyle has %d", now.size(), golden.size());
    int same = 0;
    for (int i = 0; i < juce::jmin (now.size(), golden.size()); ++i)
    {
        if (now[i] == golden[i]) ++same;
        else { std::printf ("  control %d differs:\n    now:    %s\n    golden: %s\n", i, now[i].toRawUTF8(), golden[i].toRawUTF8());
               CHECK (false, "control %d now [%s] golden [%s]", i, now[i].toRawUTF8(), golden[i].toRawUTF8()); }
    }
    CHECK (same == golden.size(), "every control is exactly as before the restyle (same id, order, version, range, default, menu); %d of %d", same, golden.size());
    std::printf ("control list: %d of %d controls identical to before the restyle\n", same, golden.size());
}

// ------------------------------------------------------------------------------------------------ 2. saved projects

static void loadXml (UnofficialRipples2Processor& proc, const juce::XmlElement& xml)
{
    juce::MemoryBlock mb;
    juce::AudioProcessor::copyXmlToBinary (xml, mb);
    proc.setStateInformation (mb.getData(), (int) mb.getSize());
}

static void testSavedProjects (const juce::File& goldenDir)
{
    auto xml = juce::XmlDocument::parse (goldenStateFile (goldenDir));
    CHECK (xml != nullptr, "the golden state from before the restyle can be read");
    if (xml == nullptr) return;
    {
        UnofficialRipples2Processor proc;
        loadXml (proc, *xml);
        int n = 0, ok = 0;
        for (auto* c : xml->getChildIterator())
        {
            if (! c->hasTagName ("PARAM")) continue;
            ++n;
            const auto id = c->getStringAttribute ("id");
            const float expect = (float) c->getDoubleAttribute ("value");
            const float got = proc.apvts.getRawParameterValue (id)->load();
            if (std::fabs (got - expect) < 1e-4f) ++ok;
            else std::printf ("  %s: saved %.5f, loaded %.5f\n", id.toRawUTF8(), expect, got);
        }
        CHECK (n == 15 && ok == n, "a project saved before the restyle loads with every control as saved (%d of %d)", ok, n);
        std::printf ("saved project from before the restyle: %d of %d controls loaded as saved\n", ok, n);
    }
    {
        // this version's own state round trip
        UnofficialRipples2Processor a, b;
        setEverything (a);
        juce::MemoryBlock mb;
        a.getStateInformation (mb);
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        int same = 0;
        for (auto* p : allParams (a)) if (std::fabs (realValue (p) - realValue (param (b, p->paramID.toRawUTF8()))) < 1e-4f) ++same;
        CHECK (same == 15, "this version's saved state comes back exactly (%d of 15)", same);
    }
}

#ifndef RIPPLES2_NO_PANEL

// ------------------------------------------------------------------------------------------------ 3. the panel

static juce::Component* findById (juce::Component& c, const juce::String& id)
{
    if (c.getComponentID() == id) return &c;
    for (auto* child : c.getChildren())
        if (auto* f = findById (*child, id)) return f;
    return nullptr;
}

static juce::MouseEvent mouseAt (juce::Component& c, float x, float y)
{
    const juce::Point<float> p (x, y);
    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                             &c, &c, juce::Time::getCurrentTime(), p, juce::Time::getCurrentTime(), 1, false);
}
static void click (juce::Component& c, float x, float y)
{
    const auto e = mouseAt (c, x, y);
    c.mouseDown (e);
    c.mouseUp (e);
}
static void waitMs (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

static float brightnessAt (const juce::Image& img, float s, float x, float y)
{
    return img.getPixelAt (juce::jlimit (0, img.getWidth() - 1, (int) (x * s)), juce::jlimit (0, img.getHeight() - 1, (int) (y * s))).getBrightness();
}

static void testPanel()
{
    using namespace AnmStyle;
    const float w = titleWidth();
    CHECK (w > 60.0f && w <= titleRight - titleLeft, "title width %.1f fits the title area (%.0f)", w, titleRight - titleLeft);
    std::printf ("title \"%s\": %.1f of %.0f panel units\n", titleString(), w, titleRight - titleLeft);

    // every control of the plugin is on the panel, live, and its labels are the same words as before
    {
        UnofficialRipples2Processor proc;
        std::unique_ptr<juce::AudioProcessorEditor> edBase (proc.createEditor());
        auto* ed = dynamic_cast<Ripples2Editor*> (edBase.get());
        CHECK (ed != nullptr && ed->getWidth() == panelW && ed->getHeight() == panelH, "the window is %d x %d", ed ? ed->getWidth() : 0, ed ? ed->getHeight() : 0);
        if (ed == nullptr) return;
        auto& panel = ed->getPanel();
        int found = 0, knobCount = 0, segCount = 0;
        for (auto* p : allParams (proc))
        {
            auto* c = findById (panel, p->paramID);
            const bool ok = c != nullptr && c->isEnabled();
            CHECK (ok, "control %s is on the panel and live", p->paramID.toRawUTF8());
            if (ok) ++found;
            if (dynamic_cast<AnmKnob*> (c)) ++knobCount;
            if (dynamic_cast<AnmSegments*> (c)) ++segCount;
        }
        std::printf ("panel controls: %d of %d on the panel (%d knobs, %d switches)\n", found, (int) allParams (proc).size(), knobCount, segCount);
        CHECK (knobCount == 10 && segCount == 5, "10 knobs and 5 switches (4 choices and the ping button): %d and %d", knobCount, segCount);
        auto labels = [&] (const char* id) { return dynamic_cast<AnmSegments*> (findById (panel, id))->getLabels().joinIntoString ("|"); };
        CHECK (labels ("output") == "LOW-PASS|BAND-PASS|HIGH-PASS", "output labels: %s", labels ("output").toRawUTF8());
        CHECK (labels ("slope") == "12 dB|24 dB", "slope labels: %s", labels ("slope").toRawUTF8());
        CHECK (labels ("taper") == "SMOOTH|AS DRAWN", "taper labels: %s", labels ("taper").toRawUTF8());
        CHECK (labels ("fmsrc") == "SIDECHAIN|OWN INPUT|ENVELOPE|PING ENV.", "fm source labels: %s", labels ("fmsrc").toRawUTF8());
        CHECK (labels ("ping") == "FIRE PING", "ping label: %s", labels ("ping").toRawUTF8());
        for (const char* id : { "output", "slope", "taper", "fmsrc" })
        {
            auto* ch = dynamic_cast<juce::AudioParameterChoice*> (param (proc, id));
            CHECK (dynamic_cast<AnmSegments*> (findById (panel, id))->getLabels().size() == ch->choices.size(), "%s: one label per choice", id);
        }
        CHECK (panel.getBackdrop().getCachedComponentImage() != nullptr, "the panel's fixed artwork is stored as a picture");

        // clicks reach the switches
        auto list = [&] (const char* id, int rows, int row)
        {
            auto* c = findById (panel, id);
            click (*c, 20.0f, (float) c->getHeight() / (float) rows * ((float) row + 0.5f));
            CHECK ((int) realValue (param (proc, id)) == row, "clicking row %d of %s sets it", row, id);
        };
        for (int r : { 1, 2, 3, 0 }) list ("fmsrc", 4, r);
        auto pill = [&] (const char* id, int cells, int cell)
        {
            auto* c = findById (panel, id);
            click (*c, (float) c->getWidth() / (float) cells * ((float) cell + 0.5f), 10.0f);
            CHECK ((int) realValue (param (proc, id)) == cell, "clicking cell %d of %s sets it", cell, id);
        };
        for (int i : { 1, 2, 0 }) pill ("output", 3, i);
        for (int i : { 0, 1 }) pill ("slope", 2, i);
        for (int i : { 1, 0 }) pill ("taper", 2, i);

        // the ping button: pressed = 1, let go = 0 a moment later (as before)
        {
            auto* c = findById (panel, "ping");
            const auto e = mouseAt (*c, 20.0f, 17.0f);
            c->mouseDown (e);
            CHECK (realValue (param (proc, "ping")) == 1.0f, "pressing FIRE PING sets ping to 1");
            c->mouseUp (e);
            waitMs (250);
            CHECK (realValue (param (proc, "ping")) == 0.0f, "letting go of FIRE PING sets ping back to 0");
        }

        // LP VCA LEVEL is dimmed (and does not respond) unless the output is low-pass
        auto* vca = findById (panel, "vca");
        setReal (param (proc, "output"), 1.0f);
        panel.refreshLive();
        CHECK (! vca->isEnabled(), "band-pass: LP VCA LEVEL is dimmed");
        setReal (param (proc, "output"), 2.0f);
        panel.refreshLive();
        CHECK (! vca->isEnabled(), "high-pass: LP VCA LEVEL is dimmed");
        setReal (param (proc, "output"), 0.0f);
        panel.refreshLive();
        CHECK (vca->isEnabled(), "low-pass: LP VCA LEVEL is live again");

        // the value texts and typed values, as before
        auto text = [&] (const char* id, double v) { return dynamic_cast<AnmKnob*> (findById (panel, id))->getTextFromValue (v); };
        auto typed = [&] (const char* id, const char* s) { return dynamic_cast<AnmKnob*> (findById (panel, id))->getValueFromText (s); };
        CHECK (text ("freq", 1000.0) == "1.00 kHz" && text ("freq", 440.0) == "440 Hz" && text ("freq", 55.0) == "55.0 Hz", "frequency texts: %s %s %s",
               text ("freq", 1000.0).toRawUTF8(), text ("freq", 440.0).toRawUTF8(), text ("freq", 55.0).toRawUTF8());
        CHECK (text ("reso", 0.62) == "62 %" && text ("fm", -0.5) == "-50 %" && text ("in2", 0.35) == "35 %" && text ("vca", 0.3) == "30 %",
               "percent texts: %s %s %s %s", text ("reso", 0.62).toRawUTF8(), text ("fm", -0.5).toRawUTF8(), text ("in2", 0.35).toRawUTF8(), text ("vca", 0.3).toRawUTF8());
        CHECK (text ("fmatk", 1.0) == "1.0 ms" && text ("fmdec", 150.0) == "150 ms" && text ("fmdec", 2000.0) == "2.00 s", "time texts: %s %s %s",
               text ("fmatk", 1.0).toRawUTF8(), text ("fmdec", 150.0).toRawUTF8(), text ("fmdec", 2000.0).toRawUTF8());
        CHECK (text ("trim", 0.0) == "0.0 dB" && text ("ingain", 1.2) == "1.2 dB" && text ("outgain", -24.0) == "-24.0 dB", "dB texts: %s %s %s",
               text ("trim", 0.0).toRawUTF8(), text ("ingain", 1.2).toRawUTF8(), text ("outgain", -24.0).toRawUTF8());
        CHECK (std::fabs (typed ("freq", "1.5k") - 1500.0) < 1e-6 && std::fabs (typed ("freq", "250") - 250.0) < 1e-6 && std::fabs (typed ("reso", "35") - 0.35) < 1e-9,
               "typed values: 1.5k = %g, 250 = %g, 35 = %g", typed ("freq", "1.5k"), typed ("freq", "250"), typed ("reso", "35"));

        // the hover texts
        panel.showHintFor (findById (panel, "freq"));
        CHECK (panel.getHintText().startsWith ("FREQUENCY:"), "hovering Frequency shows its hint");
        panel.showHintFor (findById (panel, "ping"));
        CHECK (panel.getHintText().startsWith ("FIRE PING:"), "hovering FIRE PING shows its hint");
        panel.showHintFor (nullptr);
        CHECK (panel.getHintText() == Ripples2Panel::defaultHint(), "moving away shows the standard hint");
        CHECK (Ripples2Panel::allHints().size() == 15, "15 hover texts (one per control)");
    }

    // a project saved before the restyle, loaded while the panel is open: the panel follows
    {
        UnofficialRipples2Processor proc;
        std::unique_ptr<juce::AudioProcessorEditor> edBase (proc.createEditor());
        auto& panel = dynamic_cast<Ripples2Editor*> (edBase.get())->getPanel();
        juce::File dir (RIPPLES2_GOLDEN_DIR);
        auto xml = juce::XmlDocument::parse (goldenStateFile (dir));
        loadXml (proc, *xml);
        panel.refreshLive();
        auto* freq = dynamic_cast<AnmKnob*> (findById (panel, "freq"));
        CHECK (std::fabs (freq->getValue() - 3333.0) < 1.0 && freq->getTextFromValue (freq->getValue()) == "3.33 kHz", "loading a saved project moves the Frequency knob (%s)",
               freq->getTextFromValue (freq->getValue()).toRawUTF8());
        CHECK (! findById (panel, "vca")->isEnabled(), "... and the saved band-pass output dims LP VCA LEVEL");
        auto* fs = dynamic_cast<AnmSegments*> (findById (panel, "fmsrc"));
        CHECK (fs->selectedIndex() == 3, "... and the FM source shows PING ENV. (%d)", fs->selectedIndex());
        auto* sl = dynamic_cast<AnmSegments*> (findById (panel, "slope"));
        CHECK (sl->selectedIndex() == 0, "... and the slope shows 12 dB (%d)", sl->selectedIndex());
        waitMs (150);
    }

    // every text fits its place (measured)
    {
        float worst = 1.0e9f; juce::String worstWhat;
        for (const auto& it : Ripples2Panel::fitItems())
        {
            const float tw = widthOf (it.text, it.font), room = it.x1 - it.x0;
            CHECK (tw <= room, "text fits: %s needs %.1f of %.1f units", it.what.toRawUTF8(), tw, room);
            if (room - tw < worst) { worst = room - tw; worstWhat = it.what; }
        }
        std::printf ("texts: %d measured, tightest: %s with %.1f units to spare\n", (int) Ripples2Panel::fitItems().size(), worstWhat.toRawUTF8(), worst);

        // the curve's two captions share a line and must not touch
        const float c1 = widthOf ("FILTER SHAPE", font (11.0f, false, 1.5f)), c2 = widthOf (juce::String::fromUTF8 ("SMALL SIGNALS  \xc2\xb7  NOT A MEASUREMENT"), font (11.0f, false, 1.0f));
        CHECK (c1 + c2 + 16.0f <= 518.0f, "the curve's captions fit side by side (%.0f + %.0f of 518)", c1, c2);

        // the value texts: the widest text each knob can show fits under it (80 units, 4 for the border)
        UnofficialRipples2Processor proc;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto& panel = dynamic_cast<Ripples2Editor*> (ed.get())->getPanel();
        float widest = 0.0f;
        for (auto* c : panel.getChildren())
            if (auto* k = dynamic_cast<AnmKnob*> (c))
            {
                const auto range = k->getRange();
                for (double v : { range.getStart(), range.getEnd(), k->getValue(), 0.0 })
                {
                    const float vw = widthOf (k->getTextFromValue (v), font (11.0f));
                    widest = juce::jmax (widest, vw);
                    CHECK (vw <= 74.0f, "value text %s of %s fits under its knob (%.1f of 74)", k->getTextFromValue (v).toRawUTF8(), k->getComponentID().toRawUTF8(), vw);
                }
            }
        std::printf ("widest knob value text: %.1f of 74 units\n", widest);

        // the hover texts fit the hint box (at most 3 lines)
        int maxLines = 0;
        for (const auto& h : Ripples2Panel::allHints())
        {
            juce::AttributedString as;
            as.append (h, font (11.0f), juce::Colours::white);
            as.setJustification (juce::Justification::topLeft);
            juce::TextLayout tl;
            tl.createLayout (as, (float) Ripples2Panel::kHintWidth);
            maxLines = juce::jmax (maxLines, tl.getNumLines());
            CHECK (tl.getNumLines() <= Ripples2Panel::kHintLines, "the hint \"%.30s...\" takes %d lines (limit %d)", h.toRawUTF8(), tl.getNumLines(), Ripples2Panel::kHintLines);
        }
        std::printf ("hover texts: the longest takes %d of %d lines\n", maxLines, Ripples2Panel::kHintLines);
    }

    // in the drawn pixels, at 100% and 200%
    for (float s : { 1.0f, 2.0f })
    {
        UnofficialRipples2Processor proc;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, s);
        CHECK (img.isValid() && img.getWidth() == juce::roundToInt (panelW * s), "scale %.0f%%: the panel draws (%d wide)", s * 100.0f, img.getWidth());
        // the title's gold stays inside its area, and nothing bright sits in the gaps between the title area and the ornament lines
        int spill = 0, inside = 0;
        for (int y = (int) (10 * s); y < (int) (40 * s); ++y)
        {
            for (int x = (int) std::ceil (titleLeft * s); x < (int) (titleRight * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++inside;
            for (int x = (int) std::ceil ((ornamentLeftEnd + 1.5f) * s); x < (int) ((titleLeft - 0.5f) * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++spill;
            for (int x = (int) std::ceil ((titleRight + 0.5f) * s); x < (int) ((ornamentRightStart - 1.5f) * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++spill;
        }
        CHECK (inside > 60 && spill == 0, "scale %.0f%%: title drawn inside its area (%d lit pixels inside, %d outside)", s * 100.0f, inside, spill);
        // nothing is drawn outside the frames (left and right of them)
        int outside = 0;
        for (int y = (int) (44 * s); y < (int) (646 * s); ++y)
        {
            for (int x = 0; x < (int) (12.0f * s); ++x)              if (img.getPixelAt (x, y).getBrightness() > 0.35f) ++outside;
            for (int x = (int) (748.0f * s); x < img.getWidth(); ++x) if (img.getPixelAt (x, y).getBrightness() > 0.35f) ++outside;
        }
        CHECK (outside == 0, "scale %.0f%%: nothing drawn outside the frames (%d lit pixels)", s * 100.0f, outside);
        // no text is cut off at the right edge of its switch (list, round button)
        int cut = 0;
        auto& panel = dynamic_cast<Ripples2Editor*> (ed.get())->getPanel();
        for (auto* c : panel.getChildren())
            if (auto* seg = dynamic_cast<AnmSegments*> (c))
            {
                if (seg->getKind() == AnmSegments::Kind::Pill) continue;
                const auto b = seg->getBounds();
                for (int y = b.getY(); y < b.getBottom(); ++y)
                    for (int dx = 1; dx <= 2; ++dx)
                        if (brightnessAt (img, s, (float) b.getRight() - (float) dx * 0.5f, (float) y) > 0.35f) ++cut;
            }
        CHECK (cut == 0, "scale %.0f%%: no switch text is cut off at its edge (%d lit pixels)", s * 100.0f, cut);
        // the knob value texts stay inside their 80-unit boxes: nothing bright just outside a box's left and right edges
        int spillValue = 0;
        for (auto* c : panel.getChildren())
            if (auto* k = dynamic_cast<AnmKnob*> (c))
            {
                const auto b = k->getBounds();
                for (int y = b.getY() + 86; y < b.getY() + 103; ++y)
                    for (int dx : { -2, -1, 80, 81 })
                        if (brightnessAt (img, s, (float) (b.getX() + dx), (float) y) > 0.35f) ++spillValue;
            }
        CHECK (spillValue == 0, "scale %.0f%%: no knob value text runs past its box (%d lit pixels)", s * 100.0f, spillValue);
    }
}

// ------------------------------------------------------------------------------------------------ 4. drawing cost

static void testDrawingCost()
{
    for (float s : { 1.0f, 2.0f })
    {
        UnofficialRipples2Processor proc;
        // the busiest state: everything lit, bars moving, a long hint showing
        proc.clipDb.store (2.4f); proc.scLevel.store (0.7f); proc.scConnected.store (true); proc.fmNow.store (2.5f);
        std::unique_ptr<juce::AudioProcessorEditor> edBase (proc.createEditor());
        auto* ed = dynamic_cast<Ripples2Editor*> (edBase.get());
        if (ed == nullptr) { CHECK (false, "the panel opens"); return; }
        for (int i = 0; i < 40; ++i) ed->getPanel().refreshLive();
        ed->getPanel().showHintFor (ed->getPanel().findChildWithID ("fmsrc"));
        juce::Image img (juce::Image::ARGB, juce::roundToInt (ed->getWidth() * s), juce::roundToInt (ed->getHeight() * s), true);
        juce::RectangleList<int> live;
        for (const auto& a : Ripples2Panel::liveAreas())
            live.add (a.toFloat().transformedBy (juce::AffineTransform::scale (s)).getSmallestIntegerContainer());
        auto timeIt = [&] (bool liveOnly, int n)
        {
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < n; ++i)
            {
                juce::Graphics g (img);
                if (liveOnly) g.reduceClipRegion (live);
                g.addTransform (juce::AffineTransform::scale (s));
                ed->paintEntireComponent (g, true);
            }
            return std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count() / n;
        };
        auto& backdrop = ed->getPanel().getBackdrop();
        backdrop.setBufferedToImage (false);
        timeIt (false, 3);
        const double whole = timeIt (false, 20);
        backdrop.setBufferedToImage (true);
        timeIt (true, 3);
        const double tick = timeIt (true, 60);
        std::printf ("drawing at %.0f%%: live update %.2f ms, whole panel every time %.2f ms\n", s * 100.0f, tick, whole);
        CHECK (tick < 0.6 * whole, "scale %.0f%%: the live update (%.2f ms) is much lighter than drawing the whole panel (%.2f ms)", s * 100.0f, tick, whole);
        CHECK (tick < 6.0, "scale %.0f%%: the live update takes %.2f ms (limit 6 ms; 30 updates a second)", s * 100.0f, tick);
    }
}

// ------------------------------------------------------------------------------------------------ pictures of the panel

static void writeSnapshots (const juce::File& dir)
{
    dir.createDirectory();
    auto shoot = [&] (UnofficialRipples2Processor& proc, const char* name, float scale, const char* hoverId = nullptr)
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
        auto& panel = dynamic_cast<Ripples2Editor*> (editor.get())->getPanel();
        for (int i = 0; i < 60; ++i) panel.refreshLive();
        if (hoverId != nullptr) panel.showHintFor (panel.findChildWithID (hoverId));
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, scale);
        juce::PNGImageFormat png;
        juce::FileOutputStream out (dir.getChildFile (name));
        out.setPosition (0);
        out.truncate();
        png.writeImageToStream (image, out);
    };
    { UnofficialRipples2Processor p; shoot (p, "panel-first-load-100.png", 1.0f); }
    { UnofficialRipples2Processor p; shoot (p, "panel-first-load-200.png", 2.0f); }
    {
        UnofficialRipples2Processor p;                          // everything away from its default, lamps lit, bars moving, long hint
        setEverything (p);
        setReal (param (p, "ping"), 0.0f);
        p.clipDb.store (2.4f); p.scLevel.store (0.6f); p.scConnected.store (true); p.fmNow.store (2.0f);
        shoot (p, "panel-everything-on-band-pass-100.png", 1.0f, "fmsrc");
    }
    {
        UnofficialRipples2Processor p;                          // the widest value texts, a resonant high-pass curve
        setReal (param (p, "freq"), 21700.0f); setReal (param (p, "reso"), 1.0f); setReal (param (p, "output"), 2.0f);
        setReal (param (p, "trim"), -24.0f);   setReal (param (p, "outgain"), -24.0f); setReal (param (p, "ingain"), -14.0f);
        setReal (param (p, "fm"), -1.0f);      setReal (param (p, "fmdec"), 3000.0f); setReal (param (p, "fmatk"), 100.0f);
        setReal (param (p, "in2"), 1.0f);      setReal (param (p, "taper"), 1.0f);
        p.clipDb.store (24.0f); p.scConnected.store (false); p.fmNow.store (5.0f);
        shoot (p, "panel-extremes-100.png", 1.0f, "vca");
    }
}

#endif // RIPPLES2_NO_PANEL

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    juce::File goldenDir (RIPPLES2_GOLDEN_DIR);
    for (int i = 1; i < argc; ++i)
    {
        if (juce::String (argv[i]) == "--write-golden") { writeGoldenFiles (goldenDir); return 0; }
#ifndef RIPPLES2_NO_PANEL
        if (juce::String (argv[i]) == "--snapshot" && i + 1 < argc) { writeSnapshots (juce::File (argv[i + 1])); return 0; }
#endif
    }

    testControlList (goldenDir);
    testSavedProjects (goldenDir);
#ifndef RIPPLES2_NO_PANEL
    testPanel();
    testDrawingCost();
#endif

    std::printf ("plugin checks: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
