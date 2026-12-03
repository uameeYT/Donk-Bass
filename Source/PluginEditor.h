#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

namespace ui
{
    // FL Studio-style slate greys; lime is the single accent (curves, knob arcs, LEDs, logo).
    const juce::Colour bgTop     { 0xff4d585e };
    const juce::Colour bgBottom  { 0xff394246 };
    const juce::Colour charcoal  { 0xff1d2225 };   // darkest (outlines, point centres)
    const juce::Colour panel     { 0xff23292d };   // inset graph / display wells
    const juce::Colour grid      { 0xff3a4248 };
    const juce::Colour dim       { 0xffa3aeb3 };
    const juce::Colour light     { 0xffe3e9eb };
    const juce::Colour lime      { 0xffc6ff00 };

    // Oswald (OFL, embedded from Assets/*.ttf): SemiBold for bold text, Medium for the rest. Not there (files not
    // added yet): the old default font, so the plugin always builds.
    juce::Typeface::Ptr typeface (bool bold);

    inline juce::Font font (float h, bool bold = false)
    {
        if (auto tf = typeface (bold))
        {
            const float oh = h * 1.12f;                    // Oswald is narrower: a bit bigger to fill the same space
           #if JUCE_MAJOR_VERSION >= 8
            return juce::Font (juce::FontOptions (tf).withHeight (oh));
           #else
            return juce::Font (tf).withHeight (oh);
           #endif
        }
       #if JUCE_MAJOR_VERSION >= 8
        return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
       #else
        return juce::Font (h, bold ? juce::Font::bold : juce::Font::plain);
       #endif
    }
}

void drawPlagueDoctor (juce::Graphics&, juce::Rectangle<float> area, float hover = 0.0f, float bodyBottom = 1.0e6f, float flop = 0.0f);
void drawDoctorHands (juce::Graphics&, float x, float y, float pixel);   // two gloved hands gripping an edge

class DonkLookAndFeel : public juce::LookAndFeel_V4
{
public:
    DonkLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;   // "bipolar" property: arc from 12 o'clock
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;      // LinearBar = FL-style value bar
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    // menus (presets, size, ...) and dialogs (save / rename / delete): dark steel plate, hazard stripe, lime LEDs
    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    int getPopupMenuBorderSize() override;
    juce::Font getPopupMenuFont() override;
    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight,
                                    int& idealWidth, int& idealHeight) override;
    void drawPopupMenuSectionHeader (juce::Graphics&, const juce::Rectangle<int>&, const juce::String&) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted,
                            bool isTicked, bool hasSubMenu, const juce::String& text, const juce::String& shortcutKeyText,
                            const juce::Drawable* icon, const juce::Colour* textColour) override;
    void drawAlertBox (juce::Graphics&, juce::AlertWindow&, const juce::Rectangle<int>& textArea, juce::TextLayout&) override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowFont() override;
};

// Eye candy: fades a "glow" property (0..1) on a component while the mouse hovers or presses it, and repaints it.
class GlowOnMouse : public juce::MouseListener, private juce::Timer
{
public:
    explicit GlowOnMouse (juce::Component& c) : comp (c) { comp.addMouseListener (this, false); }
    ~GlowOnMouse() override { comp.removeMouseListener (this); stopTimer(); }
    void mouseEnter (const juce::MouseEvent&) override { hover = true;  update(); }
    void mouseExit  (const juce::MouseEvent&) override { hover = false; update(); }
    void mouseDown  (const juce::MouseEvent&) override { down = true;   update(); }
    void mouseUp    (const juce::MouseEvent&) override { down = false;  update(); }
private:
    void update() { target = down ? 1.0f : (hover ? 0.3f : 0.0f); if (! isTimerRunning()) startTimerHz (40); }
    void timerCallback() override
    {
        level += (target - level) * 0.35f;
        if (std::abs (target - level) < 0.02f) { level = target; stopTimer(); }
        comp.getProperties().set ("glow", level);
        comp.repaint();
    }
    juce::Component& comp;
    bool hover = false, down = false;
    float level = 0.0f, target = 0.0f;
};

// Stepper with a drop-down:   < [mini wave] NAME >
// Arrows or mouse wheel step through the list, clicking the name opens the full list.
class StepSelector : public juce::Component, public juce::SettableTooltipClient
{
public:
    StepSelector (juce::StringArray itemNames, int arrowWidth, bool waveIcon);
    std::function<void (int)> onPick;                  // called with the new index when something is picked
    std::function<void()> onRightClick;                // optional: right-click on the name
    std::function<juce::String (int)> textFor;         // optional: display text for an index (e.g. "INIT" for -1)
    std::function<juce::PopupMenu()> buildMenu;        // optional: custom list (item id = index + 1)
    std::function<juce::String()> dynamicTip;          // optional: hint text that follows the current value
    std::function<int (int, int)> stepper;             // optional: (index, +1/-1) -> next index (e.g. stay inside a folder)
    juce::StringArray headers;                         // optional: section header before item i ("" = none)
    juce::Array<int> columnStarts;                     // optional: start a new menu column at these items
    int menuColumns = 1;
    void setIndex (int i) { if (i != index) { index = i; repaint(); } }
    void setNames (juce::StringArray n) { names = std::move (n); repaint(); }
    int getIndex() const { return index; }
    juce::String getTooltip() override { return dynamicTip ? dynamicTip() : SettableTooltipClient::getTooltip(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { pressedZone = -1; repaint(); }
    void mouseMove (const juce::MouseEvent& e) override { setHover (zoneAt (e.x)); }
    void mouseExit (const juce::MouseEvent&) override { pressedZone = -1; setHover (-1); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    int zoneAt (int x) const { return x < arrowW ? 0 : (x >= getWidth() - arrowW ? 2 : 1); }
    void setHover (int h) { if (h != hover) { hover = h; repaint(); } }
    void step (int delta);
    juce::StringArray names;
    int arrowW = 22, index = 0, hover = -1, pressedZone = -1;
    bool icon = false;
};

class ParamStepSelector : public StepSelector
{
public:
    ParamStepSelector (juce::RangedAudioParameter& p, juce::StringArray itemNames, int arrowWidth, bool waveIcon);
private:
    juce::ParameterAttachment attachment;
};

// Clickable tab: "MOD 1 / BODY". Lit when its operator's envelope is the one shown.
class OpTab : public juce::Component, public juce::SettableTooltipClient
{
public:
    OpTab (juce::String top, juce::String bottom) : line1 (std::move (top)), line2 (std::move (bottom)) {}
    std::function<void()> onClick;
    void setSelected (bool s) { if (s != selected) { selected = s; repaint(); } }
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
private:
    juce::String line1, line2;
    bool selected = false, hover = false;
};

// A TextButton that knows which mouse button clicked it: left = onClick, right = onRight (if set; otherwise nothing).
class RClickButton : public juce::TextButton
{
public:
    using juce::TextButton::TextButton;
    std::function<void()> onRight;
    bool lastWasRight = false;
    std::function<void()> onDouble;                      // double-click (e.g. FX tab: FX on / off)
    void clicked (const juce::ModifierKeys& m) override { lastWasRight = m.isPopupMenu(); }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && onDouble) onDouble(); }
};

// ABOUT: greys the plugin out and shows a small box in the middle. Click anywhere or ESC closes it.
class AboutOverlay : public juce::Component
{
public:
    AboutOverlay() { setWantsKeyboardFocus (false); setInterceptsMouseClicks (true, false); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { setVisible (false); }
    bool keyPressed (const juce::KeyPress&) override;
};

// The plague doctor in the header: click = ABOUT. On hover the head tilts and the lenses glow (eased in / out).
class DoctorView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    DoctorView() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    ~DoctorView() override { stopTimer(); }
    std::function<void()> onClick;
    void paint (juce::Graphics& g) override
    {
        // peeking over the hazard tape: body cut at its top edge (y 65), hands gripping it. Hover: he pulls himself up
        // ~10 px (shoulders come into view), tilts his head and the lenses glow.
        const float e = h * h * (3.0f - 2.0f * h);                              // smoothstep
        const float u = up * up * (3.0f - 2.0f * up);
        constexpr float size = 72.0f, px = size / 28.0f;
        drawPlagueDoctor (g, { 2.0f, 12.0f - 10.0f * u, size, size }, e, 65.0f, flop);
        drawDoctorHands (g, 2.0f + 1.0f * px, 61.0f, px);
    }
    void mouseEnter (const juce::MouseEvent&) override { target = 1.0f; startTimerHz (60); }
    void mouseExit (const juce::MouseEvent&) override  { target = 0.0f; startTimerHz (60); }
    void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && onClick) onClick(); }
private:
    void timerCallback() override
    {
        auto toward = [this] (float& v, float step) { v = target > v ? juce::jmin (target, v + step) : juce::jmax (target, v - step); };
        toward (h, 1.0f / 9.0f);                                                // tilt + glow: ~150 ms
        const float u0 = up * up * (3.0f - 2.0f * up);
        toward (up, 1.0f / 15.0f);                                              // rise: ~250 ms
        const float u1 = up * up * (3.0f - 2.0f * up);
        // beanie flop: a damped spring kicked by how fast he moves. Rising -> the slouch lags (hangs lower), then bounces;
        // dropping -> it flops up a little. A few px at most, settled in ~0.5 s.
        flopVel += (u1 - u0) * 5.0f;                                           // kicked by his speed (peaks ~2.6 px)
        flopVel -= 0.25f * flop;                                                // spring
        flopVel *= 0.8f;                                                        // damping: one small bounce, then still
        flop = juce::jlimit (-3.5f, 3.5f, flop + flopVel);
        repaint();
        const bool settled = std::abs (flop) < 0.03f && std::abs (flopVel) < 0.03f;
        if (settled) flop = flopVel = 0.0f;
        if (h == target && up == target && settled) stopTimer();
    }
    float h = 0.0f, up = 0.0f, target = 0.0f, flop = 0.0f, flopVel = 0.0f;
};

// CHERNOBYL DEEP FRYER bar: the higher it's set, the more it glows and bubbles inside its fill (drawn by the
// look-and-feel under the text). Its own 30 Hz timer, idle at 0 %.
class FryerSlider : public juce::Slider, private juce::Timer
{
public:
    explicit FryerSlider (const juce::String& name) : juce::Slider (name) { startTimerHz (30); }
    ~FryerSlider() override { stopTimer(); }
    void drawHeat (juce::Graphics&, juce::Rectangle<float> inner, float fillRight);
private:
    void timerCallback() override;
    struct Bubble { float x, y, r, vy, ph; };               // x: 0..1 of the WHOLE bar (the fill reveals them), y: 0..1, 1 = bottom
    std::vector<Bubble> bubbles;
    float t = 0.0f;
    juce::Random rng;
};

// EASY: CLASSIC | MODERN | HEAVY as one segmented strip. Click a segment = that style + a new donk.
class StyleStrip : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    std::function<void (int)> onPick;
    juce::StringArray names, tips;
    ~StyleStrip() override { stopTimer(); }
    void setIndex (int i)                                  // the lime box slides over (~0.15 s, a tiny settle at the end)
    {
        if (i == index) return;
        index = i;
        if (! isShowing()) { pos = (float) i; vel = 0.0f; repaint(); return; }   // not on screen: just jump
        startTimerHz (60);
    }
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override { const int i = segAt (e.x); if (onPick) onPick (i); }
private:
    int segAt (int x) const { return juce::jlimit (0, juce::jmax (0, names.size() - 1), x * juce::jmax (1, names.size()) / juce::jmax (1, getWidth())); }
    void timerCallback() override
    {
        vel += ((float) index - pos) * 0.3f;                // spring towards the picked style
        vel *= 0.55f;                                       // damped: arrives quickly, settles once
        pos += vel;
        if (std::abs ((float) index - pos) < 0.002f && std::abs (vel) < 0.002f) { pos = (float) index; vel = 0.0f; stopTimer(); }
        repaint();
    }
    int index = 0, hover = -1;
    float pos = 0.0f, vel = 0.0f;                           // where the lime box is now, in segments
};

// FX power LED on the left of the FX tab: one click turns every effect off / on, from any page.
class FxLed : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit FxLed (juce::RangedAudioParameter& p, juce::String onTip = "FX: on. click = all off.",
                    juce::String offTip = "FX: off. click = back on.")
        : tipOn (std::move (onTip)), tipOff (std::move (offTip)),
          att (p, [this] (float v) { on = v > 0.5f; setTooltip (on ? tipOn : tipOff); repaint(); })
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        att.sendInitialUpdate();
    }
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
private:
    juce::String tipOn, tipOff;
    juce::ParameterAttachment att;
    bool on = true, hover = false;
};

// "+" on the FX page: a panel of tiles over the FX editor, one per effect with a one-line description.
// Effects already in the chain are greyed out. Click a tile to add it, anywhere else to close.
class FxAddMenu : public juce::Component
{
public:
    std::function<void (int)> onPick;
    std::function<bool (int)> inChain;
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent& e) override { const int h = tileAt (e.getPosition()); if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override;
private:
    juce::Rectangle<float> tile (int i) const;
    int tileAt (juce::Point<int> p) const;
    int hover = -1;
};

// FX page chain strip: one button per module in signal order. Click = edit it in the big panel below,
// click the LED = switch the module on / off.
class FxChainButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    FxChainButton (juce::String name, int module, juce::RangedAudioParameter& onParam, juce::UndoManager* um);
    std::function<void()> onSelect;
    void setSelected (bool s) { if (s != selected) { selected = s; repaint(); } }
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;     // drag left / right = move it in the chain
    void mouseUp (const juce::MouseEvent&) override;
    std::function<void (int leftX)> onDrag;                // left edge in the parent's coordinates
    std::function<void()> onRemove;                        // x (on hover) or right-click > REMOVE
    std::function<void()> onDragEnd;
private:
    juce::String name;
    int module = 0;                                        // which effect (its colour + icon)
    juce::ParameterAttachment att;
    bool on = false, selected = false, hover = false, ledClick = false, dragging = false;
    int grabX = 0;
};

// FL Studio-style hint bar: shows what the control under the mouse does (no pop-ups covering the controls).
class HintBar : public juce::Component
{
public:
    void setText (const juce::String& t) { if (t != text) { text = t; repaint(); } }
    void paint (juce::Graphics&) override;
private:
    juce::String text;
};

// PLAY pad: hold to hear a note without the DAW. Mouse wheel picks the note.
class PlayPad : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PlayPad (DonkBassProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    DonkBassProcessor& proc;
    int note = 60, playing = -1;                     // C5 (FL Studio numbering)
    bool hover = false;
};

// DRAG: the little export button with a red light next to PLAY. Drag it into FL = the donk as a WAV
// (C5, one beat at the song tempo). Right-click: EXPORT WAV..., OPEN RENDERS FOLDER.
class ExportButton : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit ExportButton (DonkBassProcessor& p) : proc (p) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = pressed = false; repaint(); }
private:
    void timerCallback() override;
    void exportMenu();
    static void drawClip (juce::Graphics&, juce::Rectangle<float> clip, int cycles, float stroke);   // the clip icon
    DonkBassProcessor& proc;
    bool hover = false, dragging = false, started = false, pressed = false;   // pressed / dragging: pushed in, shows a clip
    int blink = 0;                                   // > 0: the 'saved' blink after an export
    std::unique_ptr<juce::FileChooser> chooser;
};

// EASY page: the big NEW DONK button. Click = a new donk in the lit style, with a short animation
// (the button punches in, rings fly out, the text shakes; onAnim lets the editor flash the knobs along with it).
class DonkItButton : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    std::function<void()> onClick;
    std::function<void (float)> onAnim;                  // 1 = just clicked .. 0 = animation over
    std::function<void()> onHover;                       // the mouse just moved onto the button (NO REROLL tape wiggles)
    std::function<float()> getCharge;                    // DEEP FRYER 0..1: the button glows as if charged by it
    DonkItButton() { startTimerHz (15); }                // the radiation symbol always drifts a little (15 fps is plenty for ~1 turn a minute)
    ~DonkItButton() override { stopTimer(); }
    void setAllLocked (bool b) { if (b != allLocked) { allLocked = b; repaint(); } }   // every page locked: greyed out, clicks do nothing
    void play (bool buttonToo = true)                    // false: knobs only (MORPH)
    {
        const bool fresh = anim < 0.999f;                   // NEW DONK calls play() twice in one click: spin once
        anim = 1.0f; buttonFx = buttonToo;
        if (buttonToo && fresh)                             // the radiation symbol: a quarter turn, random direction
        {
            spinFrom = restAngle;
            spinDir = juce::Random::getSystemRandom().nextBool() ? 1.0f : -1.0f;
            restAngle += spinDir * juce::MathConstants<float>::halfPi;
        }
        startTimerHz (60); fast = true; repaint();
    }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; if (onHover) onHover(); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
private:
    void timerCallback() override;
    float anim = 0.0f;                                   // 1 -> 0 over ~0.7 s
    bool buttonFx = true;                                // false: only onAnim runs, the button itself stays still
    bool allLocked = false;
    float restAngle = 0.0f, spinFrom = 0.0f;              // radiation symbol rotation
    float spinDir = juce::Random::getSystemRandom().nextBool() ? 1.0f : -1.0f;   // last spin direction: it keeps drifting that way
    bool fast = false;                                   // timer at 60 Hz while the click animation runs, 15 Hz otherwise
    bool hover = false, down = false;
    juce::Random rnd;
};

// ADVANCED, OP BASE row: TRIM, the level trim NEW DONK sets (the hidden "autoGain"), now visible and editable.
// Not a parameter: a property of the plugin state (undoable, saved with presets and projects).
class TrimBar : public juce::Slider, private juce::Timer
{
public:
    explicit TrimBar (DonkBassProcessor& p) : juce::Slider ("TRIM"), proc (p)
    {
        setSliderStyle (juce::Slider::LinearBar);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setRange (-24.0, 24.0, 0.1);
        setDoubleClickReturnValue (true, 0.0);
        textFromValueFunction = [] (double v) { return (v > 0.04 ? "+" : "") + juce::String (v, 1) + " dB"; };
        getProperties().set ("trim", true);
        setValue (current(), juce::dontSendNotification);
        startTimerHz (10);                                   // NEW DONK / presets / undo change it behind our back
    }
    ~TrimBar() override { stopTimer(); }
    void startedDragging() override { proc.undo.beginNewTransaction ("Trim"); }
    void valueChanged() override { proc.apvts.state.setProperty ("autoGain", (float) getValue(), &proc.undo); }
private:
    double current() const { return juce::jlimit (-24.0, 24.0, (double) (float) proc.apvts.state.getProperty ("autoGain", 0.0f)); }
    void timerCallback() override
    {
        if (isMouseButtonDown()) return;
        const double v = current();
        if (std::abs (v - getValue()) > 0.01) setValue (v, juce::dontSendNotification);
    }
    DonkBassProcessor& proc;
};

// An invisible click spot that opens a web page (the uamee logo -> YouTube).
class LinkSpot : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit LinkSpot (juce::String u) : url (std::move (u)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu() && getLocalBounds().contains (e.getPosition())) juce::URL (url).launchInDefaultBrowser();
    }
private:
    juce::String url;
};

// Output level meter (peak, -48..0 dB), next to OUTPUT.
class MeterView : public juce::Component, private juce::Timer
{
public:
    explicit MeterView (DonkBassProcessor& p) : proc (p) { startTimerHz (30); }
    ~MeterView() override { stopTimer(); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    DonkBassProcessor& proc;
    float shown[2] { 0.0f, 0.0f }, hold[2] { 0.0f, 0.0f };
    int holdTime[2] { 0, 0 };
    float tick = 0.0f;                                      // Geiger LED, 1 = just clicked
    juce::Random rng;
};

// EASY page display: the waveform you are hearing (top) and its spectrum (bottom).
class ScopeView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    juce::Rectangle<float> waveArea() const                  // WAVE section: under its label (y 16), above the divider (mid - 4)
    {
        const float mid = (float) getHeight() * 0.5f;
        return { 8.0f, 16.0f, (float) getWidth() - 16.0f, juce::jmax (4.0f, mid - 4.0f - 16.0f) };
    }
    explicit ScopeView (DonkBassProcessor& p);
    ~ScopeView() override { stopTimer(); }
    void paint (juce::Graphics&) override;
    void visibilityChanged() override { if (isVisible()) startTimerHz (30); else stopTimer(); }
private:
    void timerCallback() override;
    static constexpr int kN = 2048, kBands = 28;              // SPECTRUM: 2048-point FFT, 28 log bars 30 Hz .. 20 kHz
    DonkBassProcessor& proc;
    float buf[DonkBassProcessor::kScopeSize] {};
    float window[kN] {};
    float re[kN] {}, im[kN] {};
    float bands[kBands] {}, peaks[kBands] {}, peakHold[kBands] {};
    juce::Path wave;
    float waveAlpha = 0.0f;                                  // the line fades out (~0.4 s) when the sound stops
    bool live = false;
};

// FL Studio-style envelope editor on a grid of square cells: drag the attack, decay/sustain and release points,
// drag the small rings to bend each segment, double-click to reset. A white dot follows the note you play.
// The values are shown in a line UNDER the grid, never on top of what you are editing.
// With SYNC on, the grid is in note lengths at the project tempo and the points snap to it.
class EnvelopeView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    EnvelopeView (DonkBassProcessor&, int op);
    ~EnvelopeView() override { stopTimer(); }
    void paint (juce::Graphics&) override;
    void visibilityChanged() override { if (isVisible()) startTimerHz (30); else stopTimer(); }
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { setHover (None); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    static constexpr int kReadoutH = 18, kTitleH = 20;
private:
    enum Item { None = -1, NodeA, NodeD, NodeR, CurveA, CurveD, CurveR };
    enum P { pa, pd, ps, pr, pca, pcd, pcr, kNumP };

    void timerCallback() override;
    juce::Rectangle<float> well() const { return getLocalBounds().toFloat().withTrimmedTop ((float) kTitleH).withTrimmedBottom ((float) kReadoutH); }
    juce::Rectangle<float> plot() const { return well().reduced (4.0f); }
    float pps() const { return plot().getWidth() / donk::kEnvViewSec[op]; }   // pixels per (drawn) second
    float offX() const { return plot().getX() + plot().getWidth() * (float) donk::kEnvOffCol / (float) donk::kEnvCols; }
    bool synced() const { return syncParam != nullptr && syncParam->load() > 0.5f; }
    float snapMs (float ms) const;
    juce::String timeText (float ms) const;
    juce::Point<float> itemPos (Item) const;
    Item itemAt (juce::Point<float>) const;
    void setHover (Item i) { if (i != hover) { hover = i; repaint(); } }
    void setParam (int k, float v);

    DonkBassProcessor& proc;
    const int op;
    juce::RangedAudioParameter* params[kNumP] {};
    std::unique_ptr<juce::ParameterAttachment> attach[kNumP], syncAttach;
    std::atomic<float>* syncParam = nullptr;
    float val[kNumP] {};                     // a, d, r in ms; s in %; curves -1..1
    Item hover = None, drag = None;
    float dragStartY = 0.0f, dragStartCurve = 0.0f;
    bool dotOn = false;
    juce::Point<float> dot;
};

// Bottom-right corner grip: drag to resize the whole window (same layout, scaled; the ratio stays fixed).
class DonkBassEditor;
class ZoomGrip : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ZoomGrip (DonkBassEditor& e) : ed (e) { setMouseCursor (juce::MouseCursor::BottomRightCornerResizeCursor); setTooltip ("SIZE: drag. bigger donk."); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    DonkBassEditor& ed;
    float startZoom = 1.0f;
    juce::Point<int> startScreen;
};

class DonkBassEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ValueTree::Listener, private juce::AsyncUpdater
{
public:
    explicit DonkBassEditor (DonkBassProcessor&);
    ~DonkBassEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;   // feeds the hint bar (listens to every child)
    void mouseDrag (const juce::MouseEvent& e) override { mouseMove (e); }
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;   // every click starts a new undo step
private:
    enum Page { Easy, Adv, More, FxPage, kNumPages, Always = -1 };
    static constexpr int kOps = donk::kOps;

    void timerCallback() override;           // waits for the native window, then switches to the software renderer
    void renderBackground();                 // everything static is drawn once into a cached image
    void paintBackground (juce::Graphics&);
    void setPage (int page);
    void refreshVisibility();
    void selectOp (int op);
    void place (juce::Component& c, int page);
    juce::Slider& addBar (const juce::String& id, const juce::String& name, const juce::String& tip, int page, bool bipolar = false,
                          const juce::String& key = {});
    juce::Slider& addKnob (const juce::String& id, const juce::String& label, const juce::String& tip, int page, bool bipolar = false,
                           const juce::String& key = {});
    juce::TextButton& addToggle (const juce::String& id, const juce::String& text, const juce::String& tip, int page);
    juce::TextButton& addButton (const juce::String& text, const juce::String& tip, int page, std::function<void()> onClick);
    juce::Component& c (const juce::String& id) { return *byId.at (id); }
    void setParamValue (const juce::String& id, float value);
    void applyEnvShape (int shape);
    void copyEnv();
    void pasteEnv();
    juce::PopupMenu ratioMenu (int op);
    juce::String ratioHint (int op);
    void updateABButtons();
    void updateStyleButtons();
    void selectFx (int module);
    // ZOOM / SIZE: 75-200 %. Drag the corner grip, or the % button in the footer (or right-click the background) for
    // presets. Saved with the project, and the last one used is the default for new windows (settings.xml).
    void setScaleFactor (float newScale) override;
    void applyZoom (float z, bool redrawNow = true);      // redrawNow false: while dragging the corner (cache redrawn on release)
    void flashHint (const juce::String& t);               // a message that stays ~2 s, even if the mouse moves
    juce::uint32 hintHoldUntil = 0;
    friend class ZoomGrip;
    void zoomMenu (juce::Point<int> at);
    juce::Component menuAnchor;                            // 1 px, where the SIZE menu was asked for (so it scales)
    LinkSpot logoLink { "https://www.youtube.com/@uamee" };
    float logoAspect = 3.0f;                               // uamee logo width / height (set from the image)
    static juce::File settingsFile();
    static float loadZoom();
    static void saveZoom (float z);
    float userZoom = 1.0f, hostScale = 1.0f;
    void layoutFxTabs();
    void updateHistoryButtons();
    void afterNewSound (bool animate = true, bool buttonAnim = true);
    void refreshLocks();
    void shakeTapes();                                     // the NO REROLL tape on locked tabs wiggles, each a bit later
    struct TapeShaker : juce::Timer
    {
        std::function<void()> tick;
        void timerCallback() override { if (tick) tick(); }
    } tapeShaker;
    double tapeShakeStart = 0.0;
    void presetActionsMenu();
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier& id) override
    {
        if (id.toString() == "fxChain" || id.toString() == "octComp") triggerAsyncUpdate();
    }
    void valueTreeRedirected (juce::ValueTree&) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { chainChanged(); updateOctave(); }
    void updateOctave();
    bool isShown (juce::Component*) const;
    void syncGrit();
    void syncWide();
    void captureKnobs();
    void refreshPresets();
    void savePresetDialog();
    void askOverwrite (const juce::String& name);
    static constexpr int kMenuSave = 100000, kMenuOpenFolder = 100001;   // preset menu actions (not presets)
    static constexpr int kMenuDelete = 100002, kMenuRename = 100003, kMenuShow = 100004, kMenuRestore = 100005;
    void deletePresetDialog();
    void themeDialog (juce::AlertWindow* w) { w->setLookAndFeel (&laf); openDialog = w; }   // dialogs wear the plugin's look
    juce::Component::SafePointer<juce::Component> openDialog;
    void renamePresetDialog();
    juce::Array<juce::File> presetFileList;

    struct KnobLabel { juce::Component* comp; juce::String text; int page; };

    DonkBassProcessor& proc;
    DonkLookAndFeel laf;                                   // must outlive the components below
    std::vector<std::unique_ptr<juce::Slider>> sliders;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAtts;
    std::vector<std::unique_ptr<juce::TextButton>> buttons;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAtts;
    std::vector<std::unique_ptr<GlowOnMouse>> glows;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<std::unique_ptr<juce::ParameterAttachment>> watchers;
    std::map<juce::String, juce::Component*> byId;
    std::vector<std::pair<juce::Component*, int>> pageOf;
    std::vector<KnobLabel> knobLabels;

    ParamStepSelector* waves[kOps] {};
    ParamStepSelector* ratios[kOps] {};
    OpTab* tabs[kOps] {};
    EnvelopeView* envs[kOps] {};
    StyleStrip* styleStrip = nullptr;
    StepSelector* octSel = nullptr;
    DonkItButton* donkIt = nullptr;
    juce::Slider* gritKnob = nullptr;
    juce::Slider* wideKnob = nullptr;
    FxChainButton* fxTabs[DonkBassProcessor::kNumFx] {};
    std::unique_ptr<FxAddMenu> addMenu;                  // the "+" tiles (over the FX editor)
    void openAddMenu();
    std::map<juce::Component*, int> fxModuleOf;            // FX page controls -> module (shown only when it is selected)
    std::map<juce::Component*, int> fxTabOf;               // chain buttons -> module (shown only while it is in the chain)
    std::map<juce::Component*, int> compModeOf;            // COMP knobs -> 0 NORMAL / 1 OTT
    std::map<juce::Component*, int> opExtraOf;             // ADV per-operator extras (SOFT, PHASE) -> operator
    void chainChanged();
    int shownFx = 0, draggingFx = -1;
    juce::Rectangle<int> fxStrip, fxPanel;                      // GRIT macro: moves MOD 1 feedback + DRIVE (not a parameter itself)
    bool gritMoving = false;
    bool wideMoving = false;
    ScopeView* scopeView = nullptr;
    juce::TextButton* pageTabs[kNumPages] {};
    juce::TextButton* abButtons[3] {};                     // A, B, copy
    StepSelector presetSelector;
    HintBar hint;

    juce::Image pageBg[kNumPages];                       // one cached background per page, drawn the first time it's shown
    bool bgDirty[kNumPages] { true, true, true, true };
    juce::Image grime;                                     // grain + dirt + scratches, built once per window (fixed seed)
    juce::Image dust;                                      // smudges + speckles + scratches + vignette, built once per window
    struct BgUpdater : juce::AsyncUpdater                  // background redraws asked for in a burst: done once
    {
        std::function<void()> fn;
        void handleAsyncUpdate() override { if (fn) fn(); }
    } bgUpdater;
    // FX-page artwork changed (chain, selected module, comp mode): only the FX page's cache, redrawn now only if it shows
    void requestBackground() { bgDirty[FxPage] = true; if (page == FxPage) bgUpdater.triggerAsyncUpdate(); }
    void invalidateBackgrounds();                        // size / zoom / layout changed: every page's cache is stale
    juce::Rectangle<int> playPlate;
    DoctorView doctor;                                     // header logo, click = ABOUT
    AboutOverlay about;
    juce::Rectangle<int> strips[kOps], rows[3], envPanel, subPlate, footerPlate, easyTop, scopePanel, easyKnobs, morePlates[7];
    int page = 0, shownOp = 1;
    std::array<float, 7> envClipboard {};
    bool envClipboardFull = false;
    int rendererTries = 0;
    bool rendererFixed = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DonkBassEditor)
};
