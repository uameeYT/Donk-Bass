#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

// ONE animation clock for the whole editor: every animated part used to own its own juce::Timer (17 of them, 10-60 Hz).
// AnimTimer has the same calls (startTimerHz / startTimer / stopTimer / isTimerRunning / timerCallback), but they all
// ride on one shared juce::Timer that only runs while something is subscribed, and only wakes when the next one is due.
class AnimTimer
{
public:
    AnimTimer() = default;
    AnimTimer (const AnimTimer&) = delete;
    AnimTimer& operator= (const AnimTimer&) = delete;
    virtual ~AnimTimer() { stopTimer(); }
    virtual void timerCallback() = 0;

    void startTimerHz (int hz)                { if (hz > 0) startTimer (juce::jmax (1, 1000 / hz)); else stopTimer(); }
    void startTimer (int ms)
    {
        if (ms <= 0) { stopTimer(); return; }
        intervalMs = ms;
        due = now() + ms;
        clock().add (this);
    }
    void stopTimer() noexcept                 { if (intervalMs > 0) { intervalMs = 0; clock().remove (this); } }
    bool isTimerRunning() const noexcept      { return intervalMs > 0; }
    int getTimerInterval() const noexcept     { return intervalMs; }

private:
    static double now() noexcept              { return juce::Time::getMillisecondCounterHiRes(); }

    struct Clock : private juce::Timer
    {
        std::vector<AnimTimer*> subs;
        void add (AnimTimer* t)
        {
            if (std::find (subs.begin(), subs.end(), t) == subs.end()) subs.push_back (t);
            if (! inTick) schedule();
        }
        void remove (AnimTimer* t) noexcept
        {
            subs.erase (std::remove (subs.begin(), subs.end(), t), subs.end());
            if (subs.empty()) stopTimer();
        }
        void schedule()
        {
            if (subs.empty()) { stopTimer(); return; }
            double next = 1.0e300;
            for (auto* s : subs) next = juce::jmin (next, s->due);
            startTimer (juce::jlimit (1, 1000, (int) std::ceil (next - now())));
        }
        void timerCallback() override
        {
            inTick = true;
            const auto snapshot = subs;                          // callbacks may start / stop / delete others
            for (auto* s : snapshot)
            {
                if (std::find (subs.begin(), subs.end(), s) == subs.end()) continue;   // stopped / gone meanwhile
                const double t = now();
                if (t + 1.0 < s->due) continue;                  // not yet (1 ms slack)
                s->due = juce::jmax (s->due + s->intervalMs, t + 1.0);
                s->timerCallback();
            }
            inTick = false;
            schedule();
        }
        bool inTick = false;
    };
    static Clock& clock()                     { static Clock* c = new Clock(); return *c; }   // never deleted: no static-destruction order trouble

    int intervalMs = 0;
    double due = 0.0;
};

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

    // SERIOUS mode (the switch in the header): black vintage-gear look, no animations, no Chornobyl. The editor sets
    // this at the start of every paint (and while it draws its cached backgrounds), so the shared drawing code follows it.
    inline bool serious = false;

    // idle = no redraws: the decorative loops (DEEP FRYER bubbles + glow pulse, the radiation sign's drift) only run
    // while something happens: sound playing (the meter pokes) or the mouse moving / clicking in the window.
    inline double lastActivityMs = 0.0;
    inline void poke() noexcept   { lastActivityMs = juce::Time::getMillisecondCounterHiRes(); }
    inline bool awake() noexcept  { return juce::Time::getMillisecondCounterHiRes() - lastActivityMs < 3000.0; }
    juce::String plainTip (const juce::String& tip);   // SERIOUS: the hint without the jokes (unknown hints come back as they are)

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
class GlowOnMouse : public juce::MouseListener, private AnimTimer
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
    std::function<void (juce::PopupMenu&)> extendMenu; // optional: more items after the list (their ids handled by onMenuResult)
    std::function<bool (int)> onMenuResult;            // optional: sees every menu result first; true = handled
    std::function<int()> iconTable;                    // optional: which wave table the icon shows (default: the index)
    std::function<bool()> hideTick;                    // optional: true = no list item is ticked (something else is chosen)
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
class DoctorView : public juce::Component, public juce::SettableTooltipClient, private AnimTimer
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
        float dy = 0.0f, tilt = 0.0f;                                           // once in a while on NEW DONK: a nod or a flinch
        if (reactT < 1.0f)
        {
            const float k = 1.0f - reactT;
            if (reactNod) tilt = 0.55f * std::sin (reactT * juce::MathConstants<float>::pi * 3.0f) * k;
            else          dy = 4.0f * std::sin (juce::jmin (1.0f, reactT * 2.5f) * juce::MathConstants<float>::pi) * k - 1.5f * std::sin (reactT * 9.0f) * k * k;
        }
        drawPlagueDoctor (g, { 2.0f, 12.0f - 10.0f * u + dy, size, size }, juce::jlimit (0.0f, 1.0f, e + tilt), 65.0f, flop);
        drawDoctorHands (g, 2.0f + 1.0f * px, 61.0f, px);
    }
    void mouseEnter (const juce::MouseEvent&) override { target = 1.0f; startTimerHz (60); }
    void mouseExit (const juce::MouseEvent&) override  { target = 0.0f; startTimerHz (60); }
    void react (bool nod) { reactNod = nod; reactT = 0.0f; startTimerHz (60); }   // a nod or a flinch (~0.5 s)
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
        if (reactT < 1.0f) reactT = juce::jmin (1.0f, reactT + 1.0f / 30.0f);
        if (h == target && up == target && settled && reactT >= 1.0f) stopTimer();
    }
    float h = 0.0f, up = 0.0f, target = 0.0f, flop = 0.0f, flopVel = 0.0f;
    float reactT = 1.0f;
    bool reactNod = true;
};

// CHERNOBYL DEEP FRYER bar: the higher it's set, the more it glows and bubbles inside its fill (drawn by the
// look-and-feel under the text). Its own 30 Hz timer, idle at 0 %.
class FryerSlider : public juce::Slider, private AnimTimer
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

// EASY: CLASSIC | MODERN | HEAVY as one segmented strip. Click a segment = that style (NEW DONK rolls in it) and the
// panel's theme: the editor wipes one theme over the other as the lime box slides (onMove, wipePos).
class StyleStrip : public juce::Component, public juce::SettableTooltipClient, private AnimTimer
{
public:
    std::function<void (int)> onPick;
    std::function<void()> onMove;                           // every animation frame (the editor's theme wipe follows it)
    juce::StringArray names, tips;
    // The component is kOvershoot px wider than the strip on each side, so the lime box's springy overshoot is drawn
    // over whatever is beside the strip instead of being clipped (copied from DONK RISER). setBounds: the strip expanded by it.
    static constexpr int kOvershoot = 12;
    bool hitTest (int x, int) override { return x >= kOvershoot && x < getWidth() - kOvershoot; }   // only the strip clicks
    ~StyleStrip() override { stopTimer(); }
    float wipePos() const                                   // where the slide is, never past where it started / ends
    {
        return juce::jlimit (juce::jmin (from, (float) index), juce::jmax (from, (float) index), pos);
    }
    int getIndex() const { return index; }
    void setIndex (int i)                                  // the lime box slides over (~0.15 s, a tiny settle at the end)
    {
        if (i == index) return;
        from = pos;
        index = i;
        if (! isShowing() || ui::serious) { pos = from = (float) i; vel = 0.0f; repaint(); if (onMove) onMove(); return; }   // not on screen / SERIOUS: just jump
        startTimerHz (60);
    }
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override { const int i = segAt (e.x); if (onPick) onPick (i); }
private:
    int segAt (int x) const
    {
        const int sw = juce::jmax (1, getWidth() - 2 * kOvershoot);
        return juce::jlimit (0, juce::jmax (0, names.size() - 1), (x - kOvershoot) * juce::jmax (1, names.size()) / sw);
    }
    void timerCallback() override
    {
        vel += ((float) index - pos) * 0.3f;                // spring towards the picked style
        vel *= 0.55f;                                       // damped: arrives quickly, settles once
        pos += vel;
        if (std::abs ((float) index - pos) < 0.002f && std::abs (vel) < 0.002f) { pos = (float) index; vel = 0.0f; from = pos; stopTimer(); }
        repaint();
        if (onMove) onMove();
    }
    int index = 0, hover = -1;
    float pos = 0.0f, vel = 0.0f;                           // where the lime box is now, in segments
    float from = 0.0f;                                      // where the current slide started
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
class ExportButton : public juce::Component, public juce::SettableTooltipClient, private AnimTimer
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

// EASY page: the big NEW DONK button, a slot machine (copied from DONK RISER). Click = 3 reels spin and stop left to
// right with a bounce; the new donk (onClick) lands with the last reel, then the button punches in, rings fly out and
// onAnim flashes the knobs. Three of a kind: onTriple (7s = confetti, skulls = sad faces, anything else = a small hop).
// The spin is always short; DEEP FRYER only makes it meaner (harder shake, flicker, sparks, faster blur).
// SERIOUS (setPlain): a plain key, the new donk on click, no animation. (Its old radiation symbol lives on MORPH DONK.)
class DonkItButton : public juce::Component, public juce::SettableTooltipClient, private AnimTimer
{
public:
    std::function<void()> onClick;
    std::function<void (float)> onAnim;                  // 1 = just clicked .. 0 = animation over
    std::function<void()> onHover;                       // the mouse just moved onto the button (NO REROLL tape wiggles)
    std::function<float()> getCharge;                    // DEEP FRYER 0..1: the button glows as if charged by it
    std::function<void (int)> onTriple;                  // all 3 reels landed on the same symbol (kSeven: jackpot, kSkull: bust)
    std::function<void (float)> onSparks;                // every frame of a fried spin: DEEP FRYER 0..1 (the editor throws sparks)
    static constexpr int kSkull = 1, kSeven = 3;
    DonkItButton() { startTimerHz (15); }                // idle: only the DEEP FRYER charge glow pulses
    ~DonkItButton() override { stopTimer(); }
    void setAllLocked (bool b);                          // every page locked: greyed out + OUT OF ORDER slapped on, clicks do nothing
    void setPlain (bool b) { plain = b; if (b) { spinT = -1.0f; anim = 0.0f; } repaint(); }   // SERIOUS: a plain button, instant roll
    void play (bool buttonToo = true, bool knobsToo = true)   // buttonToo false: knobs only (MORPH); knobsToo false: the button only
    {
        if (plain) return;
        if (fast && knobFx && ! knobsToo && onAnim) onAnim (0.0f);   // a knob swing still running: it finishes now (not restarted)
        anim = 1.0f; buttonFx = buttonToo; knobFx = knobsToo;
        startTimerHz (60); fast = true; repaint();
    }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; if (onHover) onHover(); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    bool isSpinning() const { return spinT >= 0.0f; }
    static void paintSymbol (juce::Graphics&, int symbol, juce::Point<float> c, float size, float alpha);   // a reel symbol
private:
    void timerCallback() override;
    void startSpin();
    void paintReels (juce::Graphics&, juce::Rectangle<float> area);
    float spinT = -1.0f, spinLen = 0.3f;                 // seconds since the pull (< 0: not spinning), time of the last stop
    float spinFry = 0.0f, reelSpeed = 22.0f;             // DEEP FRYER at the pull: same length, meaner look
    bool reelLanded[3] {};
    float winHold = 0.0f;                                // three of a kind: the reels stay up this long, flashing
    static constexpr float kOutHold = 0.18f, kOutLen = 0.25f;   // after the last reel: a short hold, then reels out / label in
    float labelFlash = 0.0f;                             // the soft lime edge flash when the label is back
    // OUT OF ORDER sticker: 0 idle, 1 being slapped on, 2 being peeled off (corner + flick direction vary)
    int stickMode = 0;
    float stickT = 0.0f, peelDir = 1.0f;
    float stickShown() const;                            // 0 = no sticker .. 1 = on
    void paintSticker (juce::Graphics&);
    int reelFinal[3] {};
    float reelStop[3] {};
    static constexpr float kReelSpeed = 22.0f;           // symbols per second at full speed
    static constexpr int kSymbols = 9;                   // trefoil, skull, bars, 7, biohazard, gas mask, geiger, bolt, cherry
    float anim = 0.0f;                                   // 1 -> 0 over ~0.7 s
    bool buttonFx = true;                                // false: only onAnim runs, the button itself stays still
    bool knobFx = true;                                  // false: the button animates, onAnim (the knobs) doesn't
    bool allLocked = false, plain = false;
    bool fast = false;                                   // timer at 60 Hz while spinning / animating, 15 Hz otherwise
    bool hover = false, down = false;
    juce::Random rnd;
};

// MORE, PITCH DROP plate: the BOING curve. Shows the pitch drop over time; drag up / down on it = CURVE (how the
// drop bends), drag on the right end = BOUNCE (overshoot + wobble back). Double-click: back to the classic drop.
class PitchCurveView : public juce::Component, public juce::SettableTooltipClient
{
public:
    PitchCurveView (juce::RangedAudioParameter& amt, juce::RangedAudioParameter& curve, juce::RangedAudioParameter& bounce, juce::UndoManager* um);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; hot = 0; repaint(); }
    void mouseMove (const juce::MouseEvent&) override;
private:
    juce::ParameterAttachment aAmt, aCurve, aBounce;
    float amt = 0.0f, curve = 0.0f, bounce = 0.0f;       // -24..24 st, -100..100, 0..100
    bool hover = false, dragBounce = false;
    int hot = 0, held = 0;                                // the handle under the mouse / being dragged: 1 CURVE, 2 BOUNCE
    juce::Rectangle<float> plotArea() const { return getLocalBounds().toFloat().reduced (1.0f).reduced (5.0f, 6.0f); }
    juce::Point<float> curvePoint (float x) const;        // x: 0..2.2 (the drop, then the bounce)
    juce::Point<float> handlePos (int which) const;
    int handleAt (juce::Point<float>) const;
    float startV = 0.0f;
    int startY = 0;
};

// ROUTING (the ALGORITHM): cables between the operator blocks, see donk::kRt*. Any operator can feed any other
// (BASE only receives) or OUT, no loops; BASE is always heard. The blocks sit on a 5 x 4 grid, signal flowing down
// (like the TX81Z card): a cable leaves a block's bottom and enters the top of what it hits, OUT is a bus along the
// bottom. BASE never moves; BODY / TONE / CLICK go wherever you put them ("rt_layout"; 0 = automatic: the card's
// layout for ALG 1-8, a tidy one for anything else).
namespace routing
{
    inline constexpr int kCols = 5, kRows = 4, kBaseCell = 3 * kCols + 2;   // BASE: bottom row, centre column
    inline constexpr int kLayoutOn = 1 << 15;
    struct Cells { int cell[4] { kBaseCell, 0, 0, 0 }; };
    Cells cardCells (int alg);                                               // ALG 1-8 as on the TX81Z card
    Cells autoCells (int mask);                                              // matchTx ? card : tidy
    Cells cellsFor (int layoutParam, int mask);                              // what's on screen
    int   encode (const Cells&);                                             // -> rt_layout (with kLayoutOn)

    struct Layout
    {
        juce::Rectangle<float> box[4];
        bool  connected[4] { true, true, true, true };    // false: its signal never gets heard
        float busY = 0.0f, busL = 0.0f, busR = 0.0f;      // OUT bus
        juce::Rectangle<float> grid;                       // the cells' area (all of them or the cropped ones)
        float cellW = 0.0f, cellH = 0.0f;
        int   col0 = 0, row0 = 0;                          // first shown cell (cropped)
        int   mask = 0;                                    // the cables drawn
        bool  jacks = false;                               // + an empty jack per block to pull a new cable from (editing)
    };
    // every cable has its own port: one per outgoing cable along a block's bottom, one per incoming cable along the top
    juce::Point<float> outPort (const Layout&, int src, int dst);
    juce::Point<float> inPort (const Layout&, int src, int dst);
    juce::Point<float> newJack (const Layout&, int op);   // the empty jack (only with jacks)
    void drawFlowArrow (juce::Graphics&, const juce::Path&, float size, float at = 0.5f);   // a small arrow along the path, pointing the way the signal goes
    // crop: only the used rows / columns, centred (the small pictures). fbSpace: room right of a box for its FEEDBACK loop
    Layout layout (const Cells&, int mask, juce::Rectangle<float> area, float bw, float bh, float busH, bool crop,
                   float maxCellW, float maxCellH, float fbSpace);
    juce::Rectangle<float> cellRect (const Layout&, int cell);
    juce::Rectangle<float> boxInCell (const Layout&, int cell, float bw, float bh, float fbSpace);
    int   effective (int routing, int alg, int toneRoute, int clickRoute);   // the cables in use now
    int   matchTx (int mask);                                                 // 0..7 = that TX81Z ALG, -1 = CUSTOM
    int   defaultMask();                                                      // what INIT / an older default preset plays
    juce::Path cablePath (const Layout&, int src, int dst);                  // dst 4 = OUT
    juce::Path fbLoop (juce::Rectangle<float> box, float reach);             // the DX7-style feedback wire
    // the small picture (ADVANCED + the ALG tiles): blocks, cables, OUT. numbers: TX81Z op numbers 1-4 instead of names;
    // fbOnFour: draw the feedback wire on op 4 (as the card does)
    void drawSmall (juce::Graphics&, const Layout&, int mask, int selected, juce::Colour col, float fontH, bool numbers, bool fbOnFour);
    extern const char* const kTxNames[donk::kNumTxAlgs];
}

// The cable editor. big = the overlay. Locked: levels + FEEDBACK (drag / wheel on a block or its loop). Unlocked: move
// blocks (press, drag, release; a ghost shows the cell), patch from a block's jack, click a cable to cut it.
// small = ADVANCED's picture: read only, click = open the overlay.
class RoutingCanvas : public juce::Component, private AnimTimer
{
public:
    explicit RoutingCanvas (bool bigOne) : big (bigOne) { setWantsKeyboardFocus (big); }
    std::function<int()> getMask, getLayout;
    std::function<void (int)> setMask;                       // routing (with the layout frozen first, see setBoth)
    std::function<void (int mask, int layout)> setBoth;      // one undo step: cables + where the blocks sit
    std::function<int()> getShown;                           // the lit block
    std::function<void()> onClick;                           // small: clicked
    std::function<juce::RangedAudioParameter* (int op)> levelParam, fbParam;   // big
    std::function<void (const juce::String&)> onStatus;      // what the mouse is over (big: shown in the title row)
    std::function<void()> onUnlockedEdit;                    // big: tried to change a level while unlocked
    std::function<void()> newTransaction;                    // an undo step starts
    std::function<int()> getNoteSerial;                      // big: a dot runs down the cables on every note (normal themes)
    bool locked = true;
    void visibilityChanged() override { if (big && isShowing()) startTimerHz (60); }
    void glide();                                            // big: the next layout change slides there (ALG / INIT)
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
private:
    void timerCallback() override;
    routing::Layout makeLayout (const routing::Cells&, int mask) const;
    routing::Cells cellsNow() const;
    int  boxAt (juce::Point<float>) const;                   // -1 = none
    bool onJack (int op, juce::Point<float>) const;
    bool onLoop (int op, juce::Point<float>) const;          // big: the FEEDBACK wire
    int  cableAt (juce::Point<float>) const;                 // the cable bit under the point (0 = none); -1 = BASE > OUT
    int  dropAt (juce::Point<float>) const;                  // op 0..3, 4 = OUT, -1 = nothing
    int  cellAt (juce::Point<float>) const;                  // grid cell, -1 = outside
    void status (const juce::String& s) { if (onStatus) onStatus (s); }
    void hoverStatus (juce::Point<float>);
    void adjust (int op, int kind, float delta);             // kind 1 = LEVEL, 2 = FEEDBACK (0..1 steps)
    const bool big;
    routing::Layout lay;
    int mask = 0;
    juce::Point<float> hoverPt { -100.0f, -100.0f }, pressPt, grabOff;
    int dragSrc = -1, pressBox = -1, adjOp = -1, adjKind = 0, moveOp = -1;   // adjKind 1 = LEVEL, 2 = FEEDBACK
    bool moved = false, hovering = false;
    float adjStart = 0.0f;
    // glide (ALG / INIT): the blocks slide from where they were
    juce::Rectangle<float> animFrom[4];
    double animT0 = 0.0;
    bool animArmed = false, animating = false;
    int lastLayoutKey = -1;
    juce::Rectangle<float> shownBox[4];
    int lastSerial = -1;
    double pulseT0 = -1.0e9;
};

// ADVANCED, top left: the current routing, centred, read only. Hover = it lights up + a pencil; click = the editor.
class AlgoView : public juce::Component, public juce::SettableTooltipClient
{
public:
    AlgoView();
    std::function<int()> getMask, getLayout;
    std::function<int()> getShown;
    std::function<void()> onOpenPicker;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override;
    void refresh() { repaint(); canvas.repaint(); }
private:
    RoutingCanvas canvas { false };
    bool hover = false;
};

// The ALGORITHM editor: an opaque panel over the ADVANCED page in the current theme. Title row: LOCK, what the mouse is
// over, TAME, X. The grid editor in the middle, the eight 81FM algorithms + INIT at the bottom. Click outside or X = close.
class AlgoPicker : public juce::Component, public juce::TooltipClient
{
public:
    AlgoPicker();
    ~AlgoPicker() override;
    std::function<int()> getMask, getLayout, getTheme;
    std::function<void (int)> setMask;
    std::function<void (int mask, int layout)> setBoth;
    std::function<void()> onInit, newTransaction;
    std::function<void (const juce::String&)> onHint;       // the editor's tips go to the plugin's hint bar
    std::function<int()> getNoteSerial;                      // notes played (the cable pulse)
    juce::String getTooltip() override { return hintText(); }
    std::function<juce::RangedAudioParameter* (int op)> levelParam, fbParam;
    juce::RangedAudioParameter* tameParam = nullptr;
    juce::Rectangle<int> fullBounds, riseFrom;             // where it sits open / the ADVANCED plate it rises out of
    bool animated = false;                                 // normal themes: rises up / sinks back (~0.15 s)
    void open();
    void refresh() { repaint(); canvas.repaint(); }
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { hoverTile = -1; closeHover = lockHover = tameHover = false; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override;
    bool keyPressed (const juce::KeyPress&) override;
private:
    void globalDown (const juce::MouseEvent&);
    void close();
    void setLocked (bool);
    struct Global : juce::MouseListener { AlgoPicker* o = nullptr; void mouseDown (const juce::MouseEvent& e) override { o->globalDown (e); } } global;
    juce::Rectangle<float> tile (int i) const;               // 0..7 = ALG 1-8, 8 = INIT
    // the three keys line up with the ADVANCED / MORE / FX page tabs above (tabs at 312 + i * 93, 90 wide; this panel sits at x 16)
    static juce::Rectangle<float> keyUnderTab (int tab) { return { (float) (312 + tab * 93 - 16), 4.0f, 90.0f, 19.0f }; }
    juce::Rectangle<float> closeBox() const { return keyUnderTab (3); }
    juce::Rectangle<float> lockBox() const  { return keyUnderTab (1); }
    juce::String hintText() const;
    void hintChanged() { if (onHint) onHint (hintText()); }
    juce::Rectangle<float> tameBox() const  { return keyUnderTab (2); }
    RoutingCanvas canvas { true };
    juce::String statusText;
    int hoverTile = -1;
    bool closeHover = false, lockHover = false, tameHover = false, listening = false;
    juce::uint32 openedAt = 0, lockBlinkAt = 0;
};

// The ragged edge of the CLASSIC / MODERN / HEAVY theme wipe (the background wipe under the controls, as in DONK RISER)
struct WipeFront
{
    static juce::Path frontLine (float edge, float H);
};

// EASY page, under DEEP FRYER: ROLLS 00042, an odometer of how many times this instance rolled NEW DONK
// (lime flash on a new one). Saved with the project, never in presets.
class RollCounter : public juce::Component, private AnimTimer
{
public:
    RollCounter() { setInterceptsMouseClicks (false, false); }
    ~RollCounter() override { stopTimer(); }
    void setValue (int v)
    {
        if (v == value) return;
        flash = (value >= 0 && v > value) ? 1.0f : 0.0f;   // no flash when the editor first opens
        value = v;
        if (flash > 0.0f) startTimerHz (30);
        repaint();
    }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { flash = juce::jmax (0.0f, flash - 1.0f / 18.0f); if (flash <= 0.0f) stopTimer(); repaint(); }
    int value = -1;
    float flash = 0.0f;
};

// Over the whole window, never takes clicks: confetti for a jackpot (three 7s), sad frowny faces for three skulls,
// a few hopping symbols for any other three of a kind.
class ConfettiLayer : public juce::Component, private AnimTimer
{
public:
    ConfettiLayer() { setInterceptsMouseClicks (false, false); setAlwaysOnTop (true); }
    ~ConfettiLayer() override { stopTimer(); }
    void burst (juce::Rectangle<float> from, bool sad);
    void popSymbols (juce::Rectangle<float> from, int symbol);
    void sparks (juce::Rectangle<float> from, float heat);     // fried NEW DONK spin: a few hot sparks off its edges (per frame)
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    struct Bit { float x, y, vx, vy, rot, vrot, size, age, life, grav; juce::Colour col; bool frown; int sym = -1;
                 bool spark = false, splits = false; };
    std::vector<Bit> bits;
    juce::Random rnd;
};

// MORPH DONK's radiation symbol (moved over from NEW DONK): drifts ~1 turn a minute, spins a quarter turn on a morph.
// Drawn by the look-and-feel behind the button text, from the button's properties (radAngle, radFx, radCharge).
struct RadiationSpinner : private AnimTimer
{
    juce::Component* button = nullptr;
    std::function<float()> getCharge;                    // DEEP FRYER 0..1
    std::function<bool()> isLocked;                      // all locked: no drift
    void start() { startTimerHz (15); }
    void stop() { stopTimer(); }
    void spin()
    {
        if (anim < 0.001f)
        {
            spinFrom = restAngle;
            spinDir = juce::Random::getSystemRandom().nextBool() ? 1.0f : -1.0f;
            restAngle += spinDir * juce::MathConstants<float>::halfPi;
        }
        anim = 1.0f; fast = true; startTimerHz (60);
    }
private:
    void timerCallback() override;
    float restAngle = 0.0f, spinFrom = 0.0f, anim = 0.0f;
    float spinDir = juce::Random::getSystemRandom().nextBool() ? 1.0f : -1.0f;
    bool fast = false;
};

// ADVANCED, OP BASE row: TRIM, the level trim NEW DONK sets (the hidden "autoGain"), now visible and editable.
// Not a parameter: a property of the plugin state (undoable, saved with presets and projects).
class TrimBar : public juce::Slider, private AnimTimer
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
class MeterView : public juce::Component, private AnimTimer
{
public:
    explicit MeterView (DonkBassProcessor& p) : proc (p) { startTimerHz (30); }
    ~MeterView() override { stopTimer(); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    DonkBassProcessor& proc;
    float shown[2] { 0.0f, 0.0f }, hold[2] { 0.0f, 0.0f };
    float disp[2] { 0.0f, 0.0f }, vel[2] { 0.0f, 0.0f };     // the shown bar on a spring (normal themes)
    int holdTime[2] { 0, 0 };
    float tick = 0.0f;                                      // Geiger LED, 1 = just clicked
    juce::Random rng;
};

// EASY page display: the waveform you are hearing (top) and its spectrum (bottom).
class ScopeView : public juce::Component, public juce::SettableTooltipClient, private AnimTimer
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
class EnvelopeView : public juce::Component, public juce::SettableTooltipClient, private AnimTimer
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
    juce::Rectangle<float> plot() const { return well().reduced (7.5f); }   // one ball-radius in: the balls sit on the curve, fully on the glass (fill + grid still run to the edges)
    float pps() const { return plot().getWidth() / donk::kEnvViewSec[op]; }   // pixels per (drawn) second
    float offX() const { return plot().getX() + plot().getWidth() * (float) donk::kEnvOffCol / (float) donk::kEnvCols; }
    bool synced() const { return syncParam != nullptr && syncParam->load() > 0.5f; }
    float snapMs (float ms) const;
    juce::String timeText (float ms) const;
    juce::Point<float> itemPos (Item) const;
    juce::Point<float> ballPos (Item it) const { return itemPos (it); }   // (the plot is inset, so no clamping needed)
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

// A picture of something leaving: it shrinks (to shrinkTo of its size) and fades over a short time, then calls onDone.
class GhostFade : public juce::Component, private AnimTimer
{
public:
    GhostFade (juce::Image im, float shrinkTo, double ms) : img (std::move (im)), endScale (shrinkTo), lenMs (ms)
    {
        setInterceptsMouseClicks (false, false);
        t0 = juce::Time::getMillisecondCounterHiRes();
        startTimerHz (60);
    }
    ~GhostFade() override { stopTimer(); }
    std::function<void()> onDone;
    void paint (juce::Graphics& g) override
    {
        const float t = progress(), e = t * t;
        const float sc = 1.0f + (endScale - 1.0f) * e;
        const auto b = getLocalBounds().toFloat();
        g.setOpacity (1.0f - t);
        g.drawImage (img, b.withSizeKeepingCentre (b.getWidth() * sc, b.getHeight() * sc));
    }
private:
    float progress() const { return juce::jlimit (0.0f, 1.0f, (float) ((juce::Time::getMillisecondCounterHiRes() - t0) / lenMs)); }
    void timerCallback() override { repaint(); if (progress() >= 1.0f) { stopTimer(); if (onDone) onDone(); } }
    juce::Image img;
    float endScale;
    double lenMs, t0 = 0.0;
};

class DonkBassEditor : public juce::AudioProcessorEditor, private AnimTimer, private juce::ValueTree::Listener, private juce::AsyncUpdater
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
    void algoMenu();                                       // ALGORITHM picker (click the diagram on ADVANCED)
    AlgoView* algoView = nullptr;
    std::unique_ptr<AlgoPicker> algoPicker;
    juce::Rectangle<int> algoPlate;
    void applyAlgorithm();                                 // labels + route selectors follow the ALGORITHM; arrows redrawn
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
    void layoutFxTabs (bool animate = false);
    void updateHistoryButtons();
    void afterNewSound (bool animate = true, bool buttonAnim = true);
    void refreshLocks();
    void shakeTapes();                                     // the NO REROLL tape on locked tabs wiggles, each a bit later
    struct TapeShaker : AnimTimer
    {
        std::function<void()> tick;
        void timerCallback() override { if (tick) tick(); }
    } tapeShaker;
    double tapeShakeStart = 0.0;
    std::vector<std::unique_ptr<GhostFade>> ghosts;       // leaving things (removed FX, the old page) fading out on top
    void spawnGhost (juce::Component& source, juce::Rectangle<int> areaInSource, float shrinkTo, double ms);
    TapeShaker fxPop;                                      // FX units popping into the chain
    // the same gestures on every knob / bar: drag, SHIFT = fine, wheel, double-click = type a value,
    // CTRL / CMD + click = default, right-click = DEFAULT / TYPE VALUE menu
    struct SliderGestures : juce::MouseListener
    {
        DonkBassEditor* ed = nullptr;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        juce::Component::SafePointer<juce::Slider> pendingDefault;   // CTRL + click: reset on release
    } sliderGestures;
    void setupSliderGestures();
    void sliderToDefault (juce::Slider&);
    void typeValue (juce::Slider&);
    void closeTyper (bool apply);
    std::unique_ptr<juce::TextEditor> typer;
    juce::Component::SafePointer<juce::Slider> typerTarget;
    TapeShaker presetDirtyPoll;                            // the * after the preset name (something changed since load / save)
    bool shownDirty = false;
    std::map<int, double> fxPopStart;
    std::vector<int> lastChainShown;
    TapeShaker bouncer;                                    // toggles' press-bounce
    std::map<juce::Button*, double> bounceStart;
    void bounceButton (juce::Button&);
    struct BounceListener : juce::Button::Listener
    {
        DonkBassEditor* ed = nullptr;
        void buttonClicked (juce::Button* b) override { if (ed != nullptr) ed->bounceButton (*b); }
    } bounceListener;
    TapeShaker tapeAnim;                                   // NO REROLL tapes slapped on / peeled off
    double tapeAnimLast = 0.0;
    juce::Random tapeRnd;
    void startTapeAnim();
    bool morphJiggle = false;
    int doctorCountdown = 25;                              // NEW DONK rolls until the plague doctor next reacts (~every 25)                              // the knob swing running now came from MORPH: a small wobble
    TapeShaker morphFader;                                 // MORPH DONK dims + sinks when everything is locked (and back)
    float morphDimV = 0.0f, morphFrom = 0.0f;
    bool morphDimTarget = false, morphDimInit = false;
    double morphFadeStart = 0.0;
    void applyMorphDim (float v);
    void presetActionsMenu();
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier& id) override
    {
        if (id.toString() == "fxChain" || id.toString() == "octComp") triggerAsyncUpdate();
    }
    void valueTreeRedirected (juce::ValueTree&) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override
    {
        chainChanged(); updateOctave(); updateStyleButtons(); rollCounter.setValue (proc.rollCount);   // + a project loaded while open
        if (proc.uiSerious >= 0 && (proc.uiSerious != 0) != serious) setSerious (proc.uiSerious != 0, false);
    }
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

    // one cached background per page AND theme (CLASSIC / MODERN / HEAVY, follows the EASY style), drawn when needed.
    // themeOk: that theme's picture of the page is up to date (renderBackground draws only the lit theme, the others
    // are drawn when a style change needs them for the wipe).
    juce::Image pageBg[kNumPages][3];
    bool themeOk[kNumPages][3] {};
    bool bgDirty[kNumPages] { true, true, true, true };
    int bgTheme = 1;                                       // the theme paintBackground is drawing right now
    void renderTheme (int theme);                          // draw this page in one theme into its cache
    void trimBackgrounds();                                // RAM: frees background pictures that can't show right now
    void ensureThemes (float fromPos, int to);             // every theme a wipe from fromPos to `to` passes through
    void paintTheme (juce::Graphics&, int theme);          // the theme's look over the panel (MODERN: the panel as it always was)
    RollCounter rollCounter;
    ConfettiLayer confetti;
    RadiationSpinner morphSpinner;
    // SERIOUS mode: remembered like the zoom (the project's own choice, else the last one used on this computer)
    bool serious = false;
    void setSerious (bool on, bool remember);
    static bool loadSerious();
    static void saveSerious (bool on);
    int shownTheme() const { return serious ? 1 : (styleStrip != nullptr ? styleStrip->getIndex() : proc.easyStyle); }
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
