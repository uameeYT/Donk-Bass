// Part of PluginEditor.cpp (one translation unit: PluginEditor.cpp #includes every Editor_*.inc in order).
// Split only to keep the files small; never compile this file on its own.

//==============================================================================
void AboutOverlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.62f));                  // the plugin greyed out behind it
    auto box = getLocalBounds().toFloat().withSizeKeepingCentre (260.0f, 178.0f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (box.translated (3.0f, 4.0f), 6.0f);
    g.setColour (juce::Colour (0xff3a4448));
    g.fillRoundedRectangle (box, 6.0f);
    g.setColour (ui::charcoal);
    g.drawRoundedRectangle (box, 6.0f, 1.5f);
    g.setColour (ui::lime.withAlpha (0.8f));
    g.fillRect (box.getX() + 16.0f, box.getY() + 12.0f, box.getWidth() - 32.0f, 2.0f);
    auto t = box.reduced (16.0f, 22.0f);
    g.setColour (ui::lime);
    g.setFont (ui::font (22.0f, true));
    g.drawText ("DONK BASS", t.removeFromTop (30.0f).toNearestInt(), juce::Justification::centred);
    g.setColour (ui::dim);
    g.setFont (ui::font (10.0f, true));
    g.drawText ("v1", t.removeFromTop (14.0f).toNearestInt(), juce::Justification::centred);
    g.setColour (ui::light);
    g.setFont (ui::font (12.0f, true));
    g.drawText ("by uamee", t.removeFromTop (18.0f).toNearestInt(), juce::Justification::centred);
    g.drawText ("2026", t.removeFromTop (18.0f).toNearestInt(), juce::Justification::centred);
    g.setColour (ui::lime);
    g.setFont (ui::font (11.0f, true));
    g.drawText ("FREE AND OPEN SOURCE", t.removeFromTop (20.0f).toNearestInt(), juce::Justification::centred);
    g.setColour (ui::dim);
    g.setFont (ui::font (8.0f, false));
    g.drawFittedText ("special thanks to: silky, alan aztec, romanian gopnik and boris", t.removeFromTop (14.0f).toNearestInt(),
                      juce::Justification::centred, 1, 0.85f);
    g.drawText ("licensed under AGPLv3", t.removeFromTop (12.0f).toNearestInt(), juce::Justification::centred);
}

bool AboutOverlay::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { setVisible (false); return true; }
    return false;
}

void StyleStrip::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced ((float) kOvershoot + 1.0f, 1.0f);   // the strip; the margins are for the overshoot
    g.setColour (ui::panel);
    g.fillRoundedRectangle (b, 4.0f);
    g.setColour (ui::charcoal);
    g.drawRoundedRectangle (b, 4.0f, 1.0f);
    const int n = juce::jmax (1, names.size());
    const float w = b.getWidth() / (float) n;
    for (int i = 1; i < names.size(); ++i)                                 // dividers
    {
        g.setColour (ui::charcoal.withAlpha (0.8f));
        g.fillRect (b.getX() + w * (float) i - 0.5f, b.getY() + 4.0f, 1.0f, b.getHeight() - 8.0f);
    }
    for (int i = 0; i < names.size(); ++i)                                 // hover glow (not under the lime box)
        if (i == hover && std::abs ((float) i - pos) > 0.5f)
            innerGlow (g, juce::Rectangle<float> (b.getX() + w * (float) i, b.getY(), w, b.getHeight()).reduced (2.0f), 3.0f, 0.45f);
    // the lime box, wherever it is on its way (slides between styles)
    {   // overshoot past either end is drawn into the margins, on top of what's beside the strip (never clipped)
        const float maxOver = (float) kOvershoot - 1.0f;
        const float x = juce::jlimit (b.getX() - maxOver, b.getRight() - w + maxOver,
                                      b.getX() + w * juce::jlimit (-0.1f, (float) n - 0.9f, pos));
        paintPressed (g, juce::Rectangle<float> (x, b.getY(), w, b.getHeight()).reduced (2.0f), true, 0.5f);
    }
    g.setFont (ui::font (11.0f, true));
    for (int i = 0; i < names.size(); ++i)
    {
        const auto seg = juce::Rectangle<float> (b.getX() + w * (float) i, b.getY(), w, b.getHeight()).reduced (2.0f);
        const float lit = juce::jlimit (0.0f, 1.0f, 1.0f - std::abs ((float) i - pos));   // lime as the box arrives, grey as it leaves
        const juce::Colour rest = i == hover ? ui::light : ui::dim;
        g.setColour (rest.interpolatedWith (ui::lime, lit));
        g.drawText (names[i], seg.toNearestInt(), juce::Justification::centred);
        if (ui::serious)
        {   // SERIOUS: each style is a latching selection: an LED left of its name, lime on the picked one, black on the rest
            const float tw = juce::GlyphArrangement::getStringWidth (ui::font (11.0f, true), names[i]);
            const juce::Point<float> c (seg.getCentreX() - tw * 0.5f - 9.0f, seg.getCentreY());
            const bool picked = i == index;
            if (picked)
            {
                g.setColour (ui::lime.withAlpha (0.22f));
                g.fillEllipse (c.x - 4.5f, c.y - 4.5f, 9.0f, 9.0f);
            }
            g.setColour (picked ? ui::lime : juce::Colour (0xff0a0b0b));
            g.fillEllipse (c.x - 2.2f, c.y - 2.2f, 4.4f, 4.4f);
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.drawEllipse (c.x - 2.2f, c.y - 2.2f, 4.4f, 4.4f, 0.6f);
        }
    }
}

void StyleStrip::mouseMove (const juce::MouseEvent& e)
{
    const int h = segAt (e.x);
    if (h != hover) { hover = h; repaint(); }
    if (juce::isPositiveAndBelow (h, tips.size())) setTooltip (tips[h]);
}

void FxLed::paint (juce::Graphics& g)
{
    // a small panel LED: lit lime with a soft halo when the FX are on, a dark dead bulb when off
    const auto c = getLocalBounds().toFloat().getCentre();
    const float r = 3.6f;
    if (on)
    {
        g.setColour (ui::lime.withAlpha (hover ? 0.30f : 0.18f));
        g.fillEllipse (c.x - r - 3.0f, c.y - r - 3.0f, 2.0f * (r + 3.0f), 2.0f * (r + 3.0f));
    }
    g.setColour (juce::Colour (0xff0d1012));
    g.fillEllipse (c.x - r - 1.2f, c.y - r - 1.2f, 2.0f * (r + 1.2f), 2.0f * (r + 1.2f));   // bezel
    g.setColour (on ? ui::lime : juce::Colour (hover ? 0xff4a5359 : 0xff30383c));
    g.fillEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.55f : 0.12f));                       // glint
    g.fillEllipse (c.x - r * 0.55f, c.y - r * 0.6f, r * 0.7f, r * 0.55f);
}

namespace
{
    // every effect has its own colour + icon (chain strip, "+" tiles, editor header): you find it at a glance
    juce::Colour fxColour (int m)
    {
        static const juce::uint32 cols[DonkBassProcessor::kNumFx] = {
            0xfff2dc4e,     // EQ          yellow
            0xff4f8ff7,     // COMP        blue
            0xffff7a3d,     // DRIVE       orange
            0xffa97cf5,     // CHORUS      violet
            0xff2ec4a6,     // DELAY       teal
            0xff5fd3f5,     // WIDTH       sky
            0xffb9d6ff,     // REVERB      ice
            0xffe5484d,     // BRICKWALL   brick red
            0xffe86bd0,     // PHASER      magenta
            0xffff9a8a,     // FLANGER     coral
            0xff5ee07a,     // BITCRUSH    green
            0xfff3ede0,     // TRANSIENT   bone
            0xffc98a55,     // FREQ SHIFT  rust
            0xff9fd8c8,     // COMB        mint
            0xffd4a24c };   // SHAPER      amber
        return juce::Colour (cols[juce::jlimit (0, DonkBassProcessor::kNumFx - 1, m)]);
    }

    // a small line icon in a square box (drawn in code: sharp at every zoom)
    void drawFxIcon (juce::Graphics& g, int m, juce::Rectangle<float> box, juce::Colour col)
    {
        const float s = juce::jmin (box.getWidth(), box.getHeight());
        const auto r = juce::Rectangle<float> (s, s).withCentre (box.getCentre());
        const float x = r.getX(), y = r.getY(), u = s / 12.0f;          // 12 x 12 grid
        auto P = [&] (float px, float py) { return juce::Point<float> (x + px * u, y + py * u); };
        const juce::PathStrokeType stroke (juce::jmax (1.0f, 1.25f * u), juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        juce::Path p;
        auto wave = [&] (float x0, float x1, float cy, float amp, float cycles, float phase = 0.0f)
        {
            juce::Path w;
            for (int i = 0; i <= 24; ++i)
            {
                const float t = (float) i / 24.0f;
                const auto pt = P (x0 + (x1 - x0) * t, cy - amp * std::sin (phase + t * cycles * juce::MathConstants<float>::twoPi));
                if (i == 0) w.startNewSubPath (pt); else w.lineTo (pt);
            }
            return w;
        };
        g.setColour (col);
        switch (m)
        {
            case 0:     // EQ: three faders
            {
                const float ky[3] = { 7.5f, 3.5f, 6.0f };
                for (int i = 0; i < 3; ++i)
                {
                    const float fx = 2.5f + (float) i * 3.5f;
                    p.startNewSubPath (P (fx, 1.5f)); p.lineTo (P (fx, 10.5f));
                }
                g.strokePath (p, juce::PathStrokeType (juce::jmax (0.8f, 0.8f * u)));
                p.clear();
                for (int i = 0; i < 3; ++i)
                {
                    const float fx = 2.5f + (float) i * 3.5f;
                    g.fillRoundedRectangle (juce::Rectangle<float> (P (fx - 1.4f, ky[i] - 1.0f), P (fx + 1.4f, ky[i] + 1.0f)), 0.4f * u);
                }
                break;
            }
            case 1:     // COMP: two arrows squeezing a line
                p.startNewSubPath (P (1.5f, 6.0f)); p.lineTo (P (10.5f, 6.0f));
                p.startNewSubPath (P (6.0f, 0.8f)); p.lineTo (P (6.0f, 4.0f));
                p.startNewSubPath (P (4.3f, 2.5f)); p.lineTo (P (6.0f, 4.2f)); p.lineTo (P (7.7f, 2.5f));
                p.startNewSubPath (P (6.0f, 11.2f)); p.lineTo (P (6.0f, 8.0f));
                p.startNewSubPath (P (4.3f, 9.5f)); p.lineTo (P (6.0f, 7.8f)); p.lineTo (P (7.7f, 9.5f));
                break;
            case 2:     // DRIVE: a flame
                p.startNewSubPath (P (6.0f, 11.0f));
                p.cubicTo (P (2.0f, 11.0f), P (1.5f, 7.0f), P (4.0f, 4.5f));
                p.cubicTo (P (4.0f, 6.5f), P (5.0f, 7.0f), P (5.5f, 7.0f));
                p.cubicTo (P (4.5f, 4.0f), P (6.0f, 2.0f), P (7.0f, 1.0f));
                p.cubicTo (P (7.5f, 3.5f), P (10.5f, 5.0f), P (10.0f, 8.0f));
                p.cubicTo (P (9.7f, 10.0f), P (8.0f, 11.0f), P (6.0f, 11.0f));
                p.closeSubPath();
                break;
            case 3:     // CHORUS: two waves, slightly apart
                p.addPath (wave (1.0f, 11.0f, 5.0f, 2.4f, 1.5f));
                p.addPath (wave (1.0f, 11.0f, 7.0f, 2.4f, 1.5f, 0.9f));
                break;
            case 4:     // DELAY: echoes getting smaller
                for (int i = 0; i < 3; ++i)
                {
                    const float h = 9.0f - (float) i * 2.8f, ex = 2.0f + (float) i * 4.0f;
                    p.startNewSubPath (P (ex, 6.0f - h * 0.5f)); p.lineTo (P (ex, 6.0f + h * 0.5f));
                }
                break;
            case 5:     // WIDTH: a double arrow
                p.startNewSubPath (P (1.0f, 6.0f)); p.lineTo (P (11.0f, 6.0f));
                p.startNewSubPath (P (3.5f, 3.5f)); p.lineTo (P (1.0f, 6.0f)); p.lineTo (P (3.5f, 8.5f));
                p.startNewSubPath (P (8.5f, 3.5f)); p.lineTo (P (11.0f, 6.0f)); p.lineTo (P (8.5f, 8.5f));
                break;
            case 6:     // REVERB: a dot and spreading arcs
                g.fillEllipse (juce::Rectangle<float> (P (1.2f, 4.8f), P (3.6f, 7.2f)));
                for (int i = 0; i < 3; ++i)
                {
                    const float rr = 3.2f + (float) i * 2.6f;
                    p.addCentredArc (x + 2.4f * u, y + 6.0f * u, rr * u, rr * u, 0.0f,
                                     juce::MathConstants<float>::pi * 0.28f, juce::MathConstants<float>::pi * 0.72f, true);
                }
                break;
            case 7:     // BRICKWALL: bricks
                p.addRectangle (juce::Rectangle<float> (P (1.0f, 2.0f), P (11.0f, 10.0f)));
                p.startNewSubPath (P (1.0f, 4.67f)); p.lineTo (P (11.0f, 4.67f));
                p.startNewSubPath (P (1.0f, 7.33f)); p.lineTo (P (11.0f, 7.33f));
                p.startNewSubPath (P (6.0f, 2.0f)); p.lineTo (P (6.0f, 4.67f));
                p.startNewSubPath (P (3.5f, 4.67f)); p.lineTo (P (3.5f, 7.33f));
                p.startNewSubPath (P (8.5f, 4.67f)); p.lineTo (P (8.5f, 7.33f));
                p.startNewSubPath (P (6.0f, 7.33f)); p.lineTo (P (6.0f, 10.0f));
                break;
            case 8:     // PHASER: moon phases
                for (int i = 0; i < 3; ++i)
                {
                    const auto c = P (2.3f + (float) i * 3.7f, 6.0f);
                    const float rr = 1.6f * u;
                    g.drawEllipse (c.x - rr, c.y - rr, 2.0f * rr, 2.0f * rr, juce::jmax (0.9f, 0.9f * u));
                    juce::Path half;
                    half.addPieSegment (c.x - rr, c.y - rr, 2.0f * rr, 2.0f * rr, 0.0f, juce::MathConstants<float>::pi * (0.35f + 0.35f * (float) i), 0.0f);
                    g.fillPath (half);
                }
                break;
            case 9:     // FLANGER: a jet sweep (comb teeth under a swoosh)
                p.startNewSubPath (P (1.0f, 9.0f)); p.quadraticTo (P (6.0f, 0.5f), P (11.0f, 4.0f));
                for (int i = 0; i < 4; ++i)
                {
                    const float tx = 2.5f + (float) i * 2.4f;
                    p.startNewSubPath (P (tx, 11.0f)); p.lineTo (P (tx, 9.0f - (float) i * 0.9f));
                }
                break;
            case 10:    // BITCRUSH: a staircase
                p.startNewSubPath (P (1.0f, 10.0f));
                for (int i = 0; i < 4; ++i)
                {
                    p.lineTo (P (1.0f + (float) i * 2.5f, 10.0f - (float) i * 2.5f));
                    p.lineTo (P (3.5f + (float) i * 2.5f, 10.0f - (float) i * 2.5f));
                }
                p.lineTo (P (11.0f, 2.5f));
                break;
            case 11:    // TRANSIENT: a spike and its tail
                p.startNewSubPath (P (1.0f, 10.0f)); p.lineTo (P (3.5f, 10.0f)); p.lineTo (P (4.5f, 1.5f));
                p.quadraticTo (P (5.5f, 8.5f), P (11.0f, 9.5f));
                break;
            case 13:    // COMB: evenly spaced teeth getting shorter (a ringing resonator)
                p.startNewSubPath (P (1.0f, 10.5f)); p.lineTo (P (11.0f, 10.5f));
                for (int i = 0; i < 5; ++i)
                {
                    const float tx = 1.5f + (float) i * 2.2f;
                    p.startNewSubPath (P (tx, 10.5f)); p.lineTo (P (tx, 1.5f + (float) i * 1.6f));
                }
                break;
            case 14:    // SHAPER: an S-curve (a transfer function) in a box corner
                p.startNewSubPath (P (1.0f, 11.0f)); p.lineTo (P (3.0f, 10.5f));
                p.cubicTo (P (6.0f, 10.0f), P (6.0f, 2.0f), P (9.0f, 1.5f));
                p.lineTo (P (11.0f, 1.0f));
                p.startNewSubPath (P (1.0f, 6.0f)); p.lineTo (P (11.0f, 6.0f));
                break;
            default:    // FREQ SHIFT: a wave pushed up
                p.addPath (wave (1.0f, 8.0f, 7.5f, 2.0f, 1.5f));
                p.startNewSubPath (P (10.0f, 10.0f)); p.lineTo (P (10.0f, 2.0f));
                p.startNewSubPath (P (8.3f, 3.8f)); p.lineTo (P (10.0f, 2.0f)); p.lineTo (P (11.7f, 3.8f));
                break;
        }
        if (m == 2) { g.setColour (col.withAlpha (0.25f)); g.fillPath (p); g.setColour (col); }
        g.strokePath (p, stroke);
    }
}

FxChainButton::FxChainButton (juce::String n, int moduleIndex, juce::RangedAudioParameter& onParam, juce::UndoManager* um)
    : name (std::move (n)), module (moduleIndex),
      att (onParam, [this] (float v) { on = v > 0.5f; repaint(); }, um)
{
    att.sendInitialUpdate();
}

void FxChainButton::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    if (selected) paintPressed (g, b, true, 0.6f);
    else          paintRaised (g, b, hover);
    for (float sx : { b.getX() + 4.0f, b.getRight() - 4.0f })            // a little rack unit: two screws in the top corners
    {
        if (hover && sx > b.getCentreX()) continue;                      // (the x sits there on hover)
        g.setColour (juce::Colour (0xff1d2225));
        g.fillEllipse (sx - 1.6f, b.getY() + 2.4f, 3.2f, 3.2f);
        g.setColour (juce::Colours::white.withAlpha (0.15f));
        g.fillEllipse (sx - 0.9f, b.getY() + 2.8f, 1.2f, 1.2f);
    }
    const float cy = b.getCentreY(), lx = b.getX() + 10.0f;              // LED: lit = module ON
    if (on)
    {
        g.setColour (ui::lime.withAlpha (0.25f));
        g.fillEllipse (lx - 6.0f, cy - 6.0f, 12.0f, 12.0f);
    }
    g.setColour (on ? ui::lime : ui::charcoal);
    g.fillEllipse (lx - 3.5f, cy - 3.5f, 7.0f, 7.0f);
    g.setColour (ui::charcoal.withAlpha (0.9f));
    g.drawEllipse (lx - 3.5f, cy - 3.5f, 7.0f, 7.0f, 1.0f);
    const auto col = fxColour (module);
    g.setColour (col.withAlpha (on ? 0.85f : 0.3f));                      // colour code: a strip along the bottom
    g.fillRoundedRectangle (b.getX() + 5.0f, b.getBottom() - 3.5f, b.getWidth() - 10.0f, 2.0f, 1.0f);
    // icon + name; when the strip gets crowded (lots of FX) just the icon (the hint bar says the name)
    const auto f = ui::font (getWidth() < 62 ? 8.5f : (getWidth() < 82 ? 9.5f : 11.0f), true);
    // the remove x has its own corner (always reserved), so the label never moves when it appears
    const auto area = b.withTrimmedLeft (18.0f).withTrimmedRight (10.0f).withTrimmedBottom (2.0f);
    const float ic = 12.0f, nw = juce::GlyphArrangement::getStringWidth (f, name);
    const auto iconCol = on ? col : col.withMultipliedSaturation (0.4f).withAlpha (0.55f);
    if (nw + ic + 4.0f <= area.getWidth())
    {
        const float x0 = area.getCentreX() - (nw + ic + 4.0f) * 0.5f;
        drawFxIcon (g, module, { x0, area.getCentreY() - ic * 0.5f, ic, ic }, iconCol);
        g.setFont (f);
        g.setColour (selected ? ui::lime : (on ? ui::light : ui::dim));
        g.drawText (name, juce::Rectangle<float> (x0 + ic + 4.0f, area.getY(), nw + 2.0f, area.getHeight()).toNearestInt(),
                    juce::Justification::centredLeft, false);
    }
    else
        drawFxIcon (g, module, juce::Rectangle<float> (14.0f, 14.0f).withCentre (area.getCentre()), iconCol);
    if (hover)                                                            // x = remove
    {
        const float xx = b.getRight() - 7.0f, xy = b.getY() + 7.0f;
        g.setColour (ui::dim.brighter (0.4f));
        g.drawLine (xx - 3.0f, xy - 3.0f, xx + 3.0f, xy + 3.0f, 1.4f);
        g.drawLine (xx - 3.0f, xy + 3.0f, xx + 3.0f, xy - 3.0f, 1.4f);
    }
}

namespace
{
    // one short description per effect: the FX editor's header and the "+" tiles say the same thing
    const char* const kFxDesc[DonkBassProcessor::kNumFx] = { "shape the tone", "squash / OTT", "dirt, 7 types", "wobble, wide",
        "echoes, synced", "stereo + haas", "space", "hard limit", "sweep", "jet", "lo-fi", "punch / tail", "detuned metal",
        "rings at the note", "tube, clip, fold" };
    // knob rows per module (index kOttRow = COMP in OTT mode). The MIX-type knob (last, if any) sits alone on the right.
    struct FxGroup { const char* title; int count; };
    struct FxRow { std::vector<const char*> ids; std::vector<FxGroup> groups; };
    const std::vector<FxRow>& fxRows()
    {
        static const std::vector<FxRow> rows = {
            { { "eq_lowcut", "eq_low", "eq_midhz", "eq_mid", "eq_high" }, { { "LOW", 2 }, { "MID", 2 }, { "HIGH", 1 } } },
            { { "comp_thr", "comp_ratio", "comp_atk", "comp_rel", "comp_mix" }, { { "AMOUNT", 2 }, { "TIMING", 2 } } },
            { { "drv_amt", "drv_tone", "drv_mix" }, {} },
            { { "ch_rate", "ch_depth", "ch_mix" }, {} },
            { { "dly_fb", "dly_tone", "dly_duck", "dly_mix" }, { { "ECHOES", 2 }, { "DUCK", 1 } } },
            { { "width", "haas", "haas_ms", "width_lo" }, {} },
            { { "rv_decay", "rv_size", "rv_damp", "rv_lowcut", "rv_pre", "rv_duck", "reverb" }, { { "ROOM", 3 }, { "TONE", 2 }, { "DUCK", 1 } } },
            { { "clip" }, {} },
            { { "ph_rate", "ph_depth", "ph_fb", "ph_mix" }, { { "SWEEP", 2 }, { "FEEDBACK", 1 } } },
            { { "fl_rate", "fl_depth", "fl_fb", "fl_mix" }, { { "SWEEP", 2 }, { "FEEDBACK", 1 } } },
            { { "bc_bits", "bc_rate", "bc_mix" }, {} },
            { { "tr_attack", "tr_sustain" }, {} },
            { { "fs_hz", "fs_mix" }, {} },
            { { "comb_tune", "comb_fb", "comb_damp", "comb_mix" }, { { "RING", 3 } } },
            { { "shp_drive", "shp_mix" }, {} },
            { { "ott_depth", "ott_time", "ott_up", "ott_down", "ott_low", "ott_mid", "ott_high", "ott_out" },
              { { "AMOUNT", 2 }, { "UP / DOWN", 2 }, { "BANDS", 3 } } } };
        return rows;
    }
    inline bool isMixId (const juce::String& id) { return id.endsWith ("_mix") || id == "reverb" || id == "ott_out"; }
    constexpr int kOttRow = DonkBassProcessor::kNumFx;              // the OTT knob row comes after every module's row
}

//---------------------------------------------------------------- "+" tiles
juce::Rectangle<float> FxAddMenu::tile (int i) const
{
    // 15 small tiles: 8 on top, 7 below (that row nudged half a tile in, like bricks), the whole grid centred
    constexpr int perRow = 8;
    const float tw = 74.0f, th = 64.0f, gap = 7.0f, top = 30.0f, bottom = 10.0f;
    // grouped by job, left to right: tone + dynamics, dirt, FREQ SHIFT | modulation, space
    static const int order[DonkBassProcessor::kNumFx] = { 0, 1, 11, 7, 14, 2, 10, 12,   // EQ COMP TRANSIENT BRICKWALL SHAPER DRIVE BITCRUSH FREQ SHIFT
                                                         3, 8, 9, 13, 4, 6, 5 };     // CHORUS PHASER FLANGER COMB DELAY REVERB WIDTH
    int slot = 0;
    while (slot < DonkBassProcessor::kNumFx - 1 && order[slot] != i) ++slot;
    const int row = slot / perRow, col = slot % perRow;
    const int inRow = juce::jmin (perRow, DonkBassProcessor::kNumFx - row * perRow);
    const int rows = (DonkBassProcessor::kNumFx + perRow - 1) / perRow;
    const float rowW = (float) inRow * tw + (float) (inRow - 1) * gap;
    const float gridH = (float) rows * th + (float) (rows - 1) * gap;
    const float y0 = top + juce::jmax (0.0f, ((float) getHeight() - top - bottom - gridH) * 0.5f);
    return { ((float) getWidth() - rowW) * 0.5f + (float) col * (tw + gap), y0 + (float) row * (th + gap), tw, th };
}

int FxAddMenu::tileAt (juce::Point<int> p) const
{
    for (int i = 0; i < DonkBassProcessor::kNumFx; ++i)
        if (tile (i).contains (p.toFloat())) return i;
    return -1;
}

void FxAddMenu::mouseDown (const juce::MouseEvent& e)
{
    const int t = tileAt (e.getPosition());
    if (t >= 0 && ! (inChain && inChain (t))) { if (onPick) onPick (t); return; }
    if (t < 0) setVisible (false);                                        // outside the tiles: close
}

void FxAddMenu::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xf0282f33));
    g.fillRoundedRectangle (b, 5.0f);
    g.setColour (ui::lime.withAlpha (0.8f));
    g.drawRoundedRectangle (b.reduced (0.5f), 5.0f, 1.2f);
    g.setFont (ui::font (12.0f, true));
    g.setColour (ui::lime);
    g.drawText ("ADD FX", 12, 7, 200, 18, juce::Justification::centredLeft);
    g.setFont (ui::font (9.0f, true));
    g.setColour (ui::dim);
    g.drawText ("click outside to close", getWidth() - 212, 7, 200, 18, juce::Justification::centredRight);
    for (int i = 0; i < DonkBassProcessor::kNumFx; ++i)
    {
        const auto r = tile (i);
        const bool used = inChain && inChain (i);
        const auto col = fxColour (i);
        if (used) { g.setColour (juce::Colour (0xff2c3337)); g.fillRoundedRectangle (r, 3.0f); }
        else      paintRaised (g, r, i == hover);
        g.setColour (i == hover && ! used ? col.withAlpha (0.9f) : ui::charcoal);
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
        g.setColour (col.withAlpha (used ? 0.25f : 0.85f));                  // colour code: a strip along the top
        g.fillRoundedRectangle (r.getX() + 5.0f, r.getY() + 3.0f, r.getWidth() - 10.0f, 2.0f, 1.0f);
        drawFxIcon (g, i, { r.getCentreX() - 9.0f, r.getY() + 9.0f, 18.0f, 18.0f },
                    used ? col.withMultipliedSaturation (0.4f).withAlpha (0.4f) : col);
        g.setFont (ui::font (11.0f, true));
        g.setColour (used ? ui::dim.withAlpha (0.5f) : (i == hover ? ui::lime : ui::light));
        g.drawText (DonkBassProcessor::kFxNames[i], juce::Rectangle<float> (r.getX() + 2.0f, r.getY() + 30.0f, r.getWidth() - 4.0f, 15.0f).toNearestInt(),
                    juce::Justification::centred, true);
        g.setFont (ui::font (8.5f, false));
        g.setColour (used ? ui::dim.withAlpha (0.5f) : ui::dim);
        g.drawText (used ? juce::String ("in chain") : juce::String (kFxDesc[i]),
                    juce::Rectangle<float> (r.getX() + 2.0f, r.getY() + 45.0f, r.getWidth() - 4.0f, 13.0f).toNearestInt(), juce::Justification::centred, true);
    }
}

void FxChainButton::mouseDown (const juce::MouseEvent& e)
{
    dragging = false;
    grabX = e.x;
    ledClick = true;                                                      // (no drag from here on unless set below)
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu m;
        m.addItem (1, "REMOVE " + name);
        juce::Component::SafePointer<FxChainButton> safe (this);
        m.setLookAndFeel (&getLookAndFeel());                     // menus are their own windows: hand them the plugin's look
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                         [safe] (int r) { if (safe != nullptr && r == 1 && safe->onRemove) safe->onRemove(); });
        return;
    }
    if (e.x > getWidth() - 14 && e.y < 14) { if (onRemove) onRemove(); return; }   // the x
    if (e.x < 20) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); return; }   // LED = on / off
    ledClick = false;
    if (onSelect) onSelect();
}

void FxChainButton::mouseDrag (const juce::MouseEvent& e)
{
    if (ledClick || getParentComponent() == nullptr) return;
    if (! dragging && e.getDistanceFromDragStartX() * e.getDistanceFromDragStartX() < 25) return;
    dragging = true;
    if (onDrag) onDrag (e.getEventRelativeTo (getParentComponent()).x - grabX);
}

void FxChainButton::mouseUp (const juce::MouseEvent&)
{
    if (dragging && onDragEnd) onDragEnd();
    dragging = false;
}

void OpTab::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    if (selected) paintPressed (g, b, true, hover ? 0.55f : 0.35f);
    else          paintRaised (g, b, hover);
    g.setFont (ui::font (10.5f, true));
    g.setColour (selected ? ui::lime : ui::light);
    const bool two = line2.isNotEmpty();
    g.drawText (line1, b.withHeight (two ? b.getHeight() * 0.55f : b.getHeight()).withTrimmedTop (two ? 2.0f : 0.0f).toNearestInt(),
                two ? juce::Justification::centredBottom : juce::Justification::centred);
    if (two)
    {
        g.setFont (ui::font (9.5f, true));
        g.setColour (selected ? ui::lime : ui::lime.withAlpha (0.65f));
        g.drawText (line2, b.withTrimmedTop (b.getHeight() * 0.55f).toNearestInt(), juce::Justification::centredTop);
    }
}

void HintBar::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (ui::panel);
    g.fillRoundedRectangle (b, 3.0f);
    g.setColour (ui::charcoal);
    g.drawRoundedRectangle (b, 3.0f, 1.0f);
    const float cy = b.getCentreY();                          // little "i" badge (faded while there's nothing to say)
    g.setColour (ui::lime.withAlpha (text.isEmpty() ? 0.3f : 0.85f));
    g.drawEllipse (b.getX() + 6.0f, cy - 6.5f, 13.0f, 13.0f, 1.3f);
    g.setFont (ui::font (10.0f, true));
    g.drawText ("i", juce::Rectangle<float> (b.getX() + 6.0f, cy - 6.5f, 13.0f, 13.0f).toNearestInt(), juce::Justification::centred);
    g.setColour (ui::dim);
    g.setFont (ui::font (9.5f, false));
    g.drawFittedText (text, b.withTrimmedLeft (25.0f).reduced (2.0f, 1.0f).toNearestInt(), juce::Justification::centredLeft, 2, 0.8f);
}

//==============================================================================
EnvelopeView::EnvelopeView (DonkBassProcessor& p, int opIndex) : proc (p), op (opIndex)
{
    const char* ids[kNumP] = { "a", "d", "s", "r", "ca", "cd", "cr" };
    for (int k = 0; k < kNumP; ++k)
    {
        params[k] = proc.apvts.getParameter (DonkBassProcessor::opPrefix (op) + ids[k]);
        attach[k] = std::make_unique<juce::ParameterAttachment> (*params[k], [this, k] (float v) { val[k] = v; repaint(); });
        attach[k]->sendInitialUpdate();
    }
    syncParam = proc.apvts.getRawParameterValue ("env_sync");
    syncAttach = std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter ("env_sync"), [this] (float) { repaint(); });
    setTooltip (op == donk::Car ? "ENVELOPE: volume over time. drag the dots."
                                : "ENVELOPE: how hard it hits, over time. drag the dots.");
}

// SYNC: times are stored as ms at 120 BPM. Snap to half a grid cell (BASE 1/32, MOD 1 1/64, MOD 2 1/256 note).
float EnvelopeView::snapMs (float ms) const
{
    if (! synced()) return ms;
    const float stepMs = donk::kEnvViewSec[op] * 1000.0f / (float) donk::kEnvCols * 0.5f;
    return std::round (ms / stepMs) * stepMs;
}

juce::String EnvelopeView::timeText (float ms) const
{
    if (synced())                                             // note length: 2000 ms at 120 BPM = one bar (1/1)
    {
        int n = juce::roundToInt (ms / 2000.0f * 256.0f), d = 256;
        if (n == 0) return "0";
        while (n % 2 == 0 && d > 1) { n /= 2; d /= 2; }
        return juce::String (n) + "/" + juce::String (d);
    }
    return (ms < 10.0f ? juce::String (ms, 1) : juce::String (juce::roundToInt (ms))) + " ms";
}

void EnvelopeView::setParam (int k, float v)
{
    v = params[k]->convertFrom0to1 (params[k]->convertTo0to1 (v));   // snap to the parameter's step
    val[k] = v;
    attach[k]->setValueAsPartOfGesture (v);
}

juce::Point<float> EnvelopeView::itemPos (Item it) const
{
    const auto p = plot();
    const float a = val[pa] * 0.001f, d = val[pd] * 0.001f, s = val[ps] * 0.01f, r = val[pr] * 0.001f;
    const float xA = juce::jmin (p.getX() + a * pps(), offX());
    const float xD = juce::jmin (xA + d * pps(), offX());
    const float xR = juce::jmin (offX() + r * pps(), p.getRight());
    auto yOf = [&] (float v) { return p.getBottom() - v * p.getHeight(); };
    switch (it)
    {
        case NodeA:  return { xA, p.getY() };
        case NodeD:  return { xD, yOf (s) };
        case NodeR:  return { xR, p.getBottom() };
        case CurveA: return { (p.getX() + xA) * 0.5f, yOf (donk::curveShape (0.5f, donk::segK (val[pca], true))) };
        case CurveD: return { (xA + xD) * 0.5f, yOf (1.0f + (s - 1.0f) * donk::curveShape (0.5f, donk::segK (val[pcd], false))) };
        case CurveR: return { (offX() + xR) * 0.5f, yOf (s * (1.0f - donk::curveShape (0.5f, donk::segK (val[pcr], false)))) };
        case None: default: return {};
    }
}

EnvelopeView::Item EnvelopeView::itemAt (juce::Point<float> m) const
{
    Item best = None;
    float bestDist = 10.0f;
    for (Item it : { NodeA, NodeD, NodeR })                   // points first (nearest wins), then the curve rings
    {
        const float dd = ballPos (it).getDistanceFrom (m);
        if (dd <= bestDist) { bestDist = dd; best = it; }
    }
    if (best != None) return best;
    bestDist = 9.0f;
    for (Item it : { CurveA, CurveD, CurveR })
    {
        const float dd = ballPos (it).getDistanceFrom (m);
        if (dd <= bestDist) { bestDist = dd; best = it; }
    }
    return best;
}

void EnvelopeView::mouseMove (const juce::MouseEvent& e)
{
    const auto it = itemAt (e.position);
    setHover (it);
    setMouseCursor (it == None ? juce::MouseCursor::NormalCursor
                   : (it >= CurveA ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::DraggingHandCursor));
}

static void paramsFor (int item, int& k1, int& k2)
{
    switch (item)                          // which parameters an item edits (k2 = -1 if only one)
    {
        case 0: k1 = 0; k2 = 1;  break;    // attack point: attack (and decay, if it has to make room)
        case 1: k1 = 1; k2 = 2;  break;    // decay point: decay + sustain
        case 2: k1 = 3; k2 = -1; break;    // release point
        case 3: k1 = 4; k2 = -1; break;
        case 4: k1 = 5; k2 = -1; break;
        case 5: k1 = 6; k2 = -1; break;
        default: k1 = -1; k2 = -1; break;
    }
}

void EnvelopeView::mouseDown (const juce::MouseEvent& e)
{
    drag = itemAt (e.position);
    if (drag == None) return;
    int k1, k2;
    paramsFor ((int) drag, k1, k2);
    if (k1 >= 0) attach[k1]->beginGesture();
    if (k2 >= 0) attach[k2]->beginGesture();
    dragStartY = e.position.y;
    dragStartCurve = drag == CurveA ? val[pca] : (drag == CurveD ? val[pcd] : val[pcr]);
    hover = drag;
    repaint();
}

void EnvelopeView::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == None) return;
    const auto p = plot();
    const float maxAD = donk::envMaxAD (op) * 1000.0f, maxR = donk::envMaxR (op) * 1000.0f;
    const float x = e.position.x, y = e.position.y;
    switch (drag)
    {
        case NodeA:
        {
            const float a = juce::jlimit (0.0f, maxAD, snapMs ((x - p.getX()) / pps() * 1000.0f));
            setParam (pa, a);
            if (a + val[pd] > maxAD) setParam (pd, maxAD - a);
            break;
        }
        case NodeD:
        {
            const float xA = p.getX() + val[pa] * 0.001f * pps();
            setParam (pd, juce::jlimit (0.0f, juce::jmax (0.0f, maxAD - val[pa]), snapMs ((x - xA) / pps() * 1000.0f)));
            setParam (ps, juce::jlimit (0.0f, 100.0f, (p.getBottom() - y) / p.getHeight() * 100.0f));
            break;
        }
        case NodeR:
            setParam (pr, juce::jlimit (0.0f, maxR, snapMs ((x - offX()) / pps() * 1000.0f)));
            break;
        case CurveA: case CurveD: case CurveR:
        {
            const int k = drag == CurveA ? pca : (drag == CurveD ? pcd : pcr);
            setParam (k, juce::jlimit (-1.0f, 1.0f, dragStartCurve + (dragStartY - y) / 45.0f));
            break;
        }
        case None: default: break;
    }
    repaint();
}

void EnvelopeView::mouseUp (const juce::MouseEvent& e)
{
    if (drag != None)
    {
        int k1, k2;
        paramsFor ((int) drag, k1, k2);
        if (k1 >= 0) attach[k1]->endGesture();
        if (k2 >= 0) attach[k2]->endGesture();
    }
    drag = None;
    setHover (itemAt (e.position));
    repaint();
}

void EnvelopeView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto it = itemAt (e.position);
    auto reset = [this] (int k) { attach[k]->setValueAsCompleteGesture (params[k]->convertFrom0to1 (params[k]->getDefaultValue())); };
    switch (it)
    {
        case NodeA:  reset (pa); break;
        case NodeD:  reset (pd); reset (ps); break;
        case NodeR:  reset (pr); break;
        case CurveA: reset (pca); break;
        case CurveD: reset (pcd); break;
        case CurveR: reset (pcr); break;
        case None: default: break;
    }
}

void EnvelopeView::timerCallback()
{
    // moving dot: where the most recent note is in this envelope. Only repaints when it actually moved.
    const bool active = proc.dispActive[op].load (std::memory_order_acquire);
    if (! active)
    {
        if (dotOn) { dotOn = false; repaint(); }
        return;
    }
    const auto p = plot();
    const int stage = proc.dispStage[op].load (std::memory_order_relaxed);
    const float el = proc.dispElapsed[op].load (std::memory_order_relaxed)
                     / juce::jmax (0.05f, proc.dispScale[op].load (std::memory_order_relaxed));     // real time -> drawn time
    const float v  = proc.dispValue[op].load (std::memory_order_relaxed);
    float x = offX();
    if (stage == 1)      x = p.getX() + el * pps();
    else if (stage == 2) x = itemPos (NodeA).x + el * pps();
    else if (stage == 4) x = offX() + el * pps();
    x = juce::jlimit (p.getX(), p.getRight(), x);
    const juce::Point<float> np (x, p.getBottom() - juce::jlimit (0.0f, 1.0f, v) * p.getHeight());
    if (! dotOn || np.getDistanceFrom (dot) > 0.4f)
    {
        dotOn = true;
        dot = np;
        repaint();
    }
}

void EnvelopeView::paint (juce::Graphics& g)
{
    const bool crt = ! ui::serious;                           // the CRT screen look: CLASSIC / MODERN / HEAVY (SERIOUS = plain)
    {   // title: which operator this envelope belongs to and what it controls
        const auto t = getLocalBounds().toFloat().withHeight ((float) kTitleH);
        const char* names[donk::kOps] = { "OP BASE  (carrier)", "MOD 1  BODY", "MOD 2  TONE", "MOD 3  CLICK" };
        const char* whats[donk::kOps] = { "= volume (+ SUB)", "= donk depth", "= tone depth", "= click depth" };
        const char* name = names[juce::jlimit (0, donk::kOps - 1, op)];
        const juce::String what = juce::String (whats[juce::jlimit (0, donk::kOps - 1, op)]) + (synced() ? "   SYNC" : "");
        g.setFont (ui::font (11.0f, true));
        g.setColour (ui::lime);
        g.drawText (name, t.toNearestInt(), juce::Justification::centredLeft);
        g.setFont (ui::font (9.5f, true));
        g.setColour (synced() ? ui::lime : ui::dim);
        g.drawText (what, t.toNearestInt(), juce::Justification::centredRight);
    }
    const auto w = well();
    g.setColour (crt ? juce::Colour (0xff060c07) : ui::panel);   // SERIOUS: a dark green-black CRT tube
    g.fillRoundedRectangle (w, 3.0f);
    g.setColour (ui::charcoal);
    g.drawRoundedRectangle (w.reduced (0.5f), 3.0f, 1.2f);
    g.setColour (juce::Colour (0x22ffffff));
    g.drawHorizontalLine ((int) w.getBottom() - 1, w.getX() + 3, w.getRight() - 3);

    const auto p = plot();
    {   // the grid: 16 x 8 cells over the plot, its outer lines included (left = 0 ms, top = full, bottom = silence),
        // the same spacing carried on into the margins up to the screen's edge
        const float cw = p.getWidth() / (float) donk::kEnvCols, chh = p.getHeight() / (float) donk::kEnvRows;
        auto lineCol = [crt] (bool major) { return crt ? ui::lime.withAlpha (major ? 0.13f : 0.06f) : ui::grid.withAlpha (major ? 1.0f : 0.6f); };
        for (int i = -2; i <= donk::kEnvCols + 2; ++i)
        {
            const float x = std::round (p.getX() + cw * (float) i);
            if (x <= w.getX() + 1.0f || x >= w.getRight() - 1.0f) continue;
            g.setColour (lineCol (i == 0 || i % 4 == 0));
            g.drawVerticalLine ((int) x, w.getY() + 1.0f, w.getBottom() - 1.0f);
        }
        for (int j = -2; j <= donk::kEnvRows + 2; ++j)
        {
            const float y = std::round (p.getY() + chh * (float) j);
            if (y <= w.getY() + 1.0f || y >= w.getBottom() - 1.0f) continue;
            g.setColour (lineCol (j == 0 || j == donk::kEnvRows / 2 || j == donk::kEnvRows));
            g.drawHorizontalLine ((int) y, w.getX() + 1.0f, w.getRight() - 1.0f);
        }
        g.setColour (crt ? ui::lime.withAlpha (0.22f) : ui::grid.brighter (0.35f));   // the floor: silence (-inf)
        g.drawHorizontalLine ((int) std::round (p.getBottom()), w.getX() + 1.0f, w.getRight() - 1.0f);
    }

    const float dashes[] = { 4.0f, 3.0f };                    // note-off marker
    g.setColour (ui::lime.withAlpha (0.35f));
    g.drawDashedLine ({ offX(), p.getY(), offX(), p.getBottom() }, dashes, 2, 1.0f);
    g.setFont (ui::font (8.5f, true));
    g.setColour (ui::dim.withAlpha (0.7f));
    g.drawText ("OFF", juce::Rectangle<float> (offX() + 3.0f, p.getY() + 1.0f, 24.0f, 10.0f).toNearestInt(), juce::Justification::centredLeft);

    // the envelope itself
    const float s = val[ps] * 0.01f;
    const auto A = itemPos (NodeA), D = itemPos (NodeD), Rn = itemPos (NodeR);
    auto yOf = [&] (float v) { return p.getBottom() - v * p.getHeight(); };
    juce::Path env;
    env.startNewSubPath (p.getX(), p.getBottom());
    constexpr int N = 32;
    const float kA = donk::segK (val[pca], true), kD = donk::segK (val[pcd], false), kR = donk::segK (val[pcr], false);
    for (int i = 1; i <= N; ++i) { const float t = (float) i / N; env.lineTo (p.getX() + (A.x - p.getX()) * t, yOf (donk::curveShape (t, kA))); }
    for (int i = 1; i <= N; ++i) { const float t = (float) i / N; env.lineTo (A.x + (D.x - A.x) * t, yOf (1.0f + (s - 1.0f) * donk::curveShape (t, kD))); }
    env.lineTo (offX(), yOf (s));
    for (int i = 1; i <= N; ++i) { const float t = (float) i / N; env.lineTo (offX() + (Rn.x - offX()) * t, yOf (s * (1.0f - donk::curveShape (t, kR)))); }

    std::unique_ptr<juce::Graphics::ScopedSaveState> crtClip;   // SERIOUS: everything on the screen stays inside its glass
    if (crt)
    {
        crtClip = std::make_unique<juce::Graphics::ScopedSaveState> (g);
        juce::Path tube;
        tube.addRoundedRectangle (w.reduced (1.0f), 3.0f);
        g.reduceClipRegion (tube);
    }
    juce::Path fill (env);
    fill.lineTo (Rn.x, p.getBottom());
    fill.closeSubPath();
    g.setColour (ui::lime.withAlpha (0.10f));
    g.fillPath (fill);
    {   // the fill runs on down to the bottom of the screen (the curve's floor sits a ball-radius up)
        juce::Graphics::ScopedSaveState fs (g);
        juce::Path glass;
        glass.addRoundedRectangle (w.reduced (1.0f), 3.0f);
        g.reduceClipRegion (glass);
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (p.getX(), p.getBottom(), Rn.x, w.getBottom()));
    }
    if (crt)
    {   // a faint phosphor tint over the whole tube
        g.setColour (ui::lime.withAlpha (0.025f));
        g.fillRect (w);
    }
    g.setColour (ui::lime.withAlpha (crt ? 0.08f : 0.05f));       // SERIOUS: a stronger phosphor bloom
    for (int k = crt ? 4 : 3; k >= 1; --k)
        g.strokePath (env, juce::PathStrokeType (2.0f + (float) k * 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (ui::lime);
    g.strokePath (env, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const Item active = drag != None ? drag : hover;
    auto ballClip = std::make_unique<juce::Graphics::ScopedSaveState> (g);   // the balls (and their glow) stay inside the screen
    {
        juce::Path glass;
        glass.addRoundedRectangle (w.reduced (1.0f), 3.0f);
        g.reduceClipRegion (glass);
    }
    for (Item it : { CurveA, CurveD, CurveR })                // curve rings
    {
        const auto c = ballPos (it);
        const bool on = it == active;
        if (on) { g.setColour (ui::lime.withAlpha (0.25f)); g.fillEllipse (c.x - 7.0f, c.y - 7.0f, 14.0f, 14.0f); }
        g.setColour (ui::charcoal);
        g.fillEllipse (c.x - 3.5f, c.y - 3.5f, 7.0f, 7.0f);
        g.setColour (on ? ui::lime : ui::dim);
        g.drawEllipse (c.x - 3.5f, c.y - 3.5f, 7.0f, 7.0f, 1.3f);
    }
    for (Item it : { NodeA, NodeD, NodeR })                   // points
    {
        const auto c = ballPos (it);
        const bool on = it == active;
        const float r = on ? 6.0f : 5.0f;
        if (on)
        {
            g.setColour (ui::lime.withAlpha (drag == it ? 0.35f : 0.2f));
            g.fillEllipse (c.x - 11.0f, c.y - 11.0f, 22.0f, 22.0f);
        }
        g.setColour (ui::charcoal);
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        g.setColour (ui::lime);
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.7f);
    }

    if (dotOn)                                                // playhead of the note you are playing
    {
        g.setColour (ui::lime.withAlpha (0.18f));
        g.drawVerticalLine ((int) dot.x, p.getY(), p.getBottom());
        g.setColour (ui::lime.withAlpha (0.3f));
        g.fillEllipse (dot.x - 6.0f, dot.y - 6.0f, 12.0f, 12.0f);
        g.setColour (juce::Colours::white);
        g.fillEllipse (dot.x - 2.5f, dot.y - 2.5f, 5.0f, 5.0f);
    }

    ballClip.reset();
    crtClip.reset();                                          // (the screen filter does its own clipping)
    if (crt) crtScreenFilter (g, w);                         // scanlines, vignette, glass reflection, bezel

    // value line UNDER the grid: A / D / S / R, the one you touch lights up
    auto line = getLocalBounds().toFloat().withTop (w.getBottom() + 2.0f);
    g.setFont (ui::font (10.0f, true));
    auto ms = [this] (float v) { return timeText (v); };
    if (active >= CurveA)
    {
        const int k = active == CurveA ? pca : (active == CurveD ? pcd : pcr);
        const char* seg = active == CurveA ? "ATTACK" : (active == CurveD ? "DECAY" : "RELEASE");
        const float c = val[k];
        const auto txt = juce::String (seg) + " CURVE  " + (c == 0.0f ? juce::String ("STRAIGHT") : (c > 0 ? "+" : "") + juce::String (juce::roundToInt (c * 100.0f)) + " %");
        g.setColour (ui::lime);
        g.drawText (txt, line.toNearestInt(), juce::Justification::centredLeft);
        g.setColour (ui::dim);
        g.drawText ("0 = straight dB line", line.toNearestInt(), juce::Justification::centredRight);
        return;
    }
    const juce::String susDb = val[ps] <= 0.0f ? juce::String ("-inf dB")
                                               : juce::String (juce::roundToInt ((val[ps] * 0.01f - 1.0f) * donk::kEnvRangeDb)) + " dB";
    const juce::String cells[4] = { "A  " + ms (val[pa]), "D  " + ms (val[pd]), "S  " + susDb, "R  " + ms (val[pr]) };
    const bool lit[4] = { active == NodeA, active == NodeD, active == NodeD, active == NodeR };
    const float cw = line.getWidth() / 4.0f;
    for (int i = 0; i < 4; ++i)
    {
        g.setColour (lit[i] ? ui::lime : ui::dim);
        g.drawText (cells[i], line.withX (line.getX() + cw * (float) i).withWidth (cw).toNearestInt(), juce::Justification::centredLeft);
    }
}


