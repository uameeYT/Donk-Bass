#include "PluginEditor.h"
#include <BinaryData.h>          // credit logo, fonts, factory presets, embedded by CMake (juce_add_binary_data)

static juce::Image loadAsset (const void* data, size_t size);

juce::Typeface::Ptr ui::typeface (bool bold)
{
    // looked up once by file name in the embedded data (Assets/Oswald-SemiBold.ttf, Assets/Oswald-Medium.ttf)
    auto load = [] (const char* fileName) -> juce::Typeface::Ptr
    {
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
            if (juce::String (BinaryData::originalFilenames[i]).equalsIgnoreCase (fileName))
            {
                int size = 0;
                if (auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
                    return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
            }
        return nullptr;
    };
    static const juce::Typeface::Ptr semi = load ("Oswald-SemiBold.ttf");
    static const juce::Typeface::Ptr medium = load ("Oswald-Medium.ttf");
    if (bold) return semi != nullptr ? semi : medium;
    return medium != nullptr ? medium : semi;
}

namespace
{
    // the plague doctor's corner of the header (16..92 x 0..72): scratches stay out of it. scale: 2 for the 2x grime image
    bool crossesDoctor (juce::Line<float> l, float scale) noexcept
    {
        const juce::Rectangle<float> doc (14.0f * scale, 0.0f, 80.0f * scale, 74.0f * scale);
        if (doc.contains (l.getStart()) || doc.contains (l.getEnd())) return true;
        const juce::Line<float> edges[4] = { { doc.getTopLeft(), doc.getTopRight() }, { doc.getTopRight(), doc.getBottomRight() },
                                             { doc.getBottomRight(), doc.getBottomLeft() }, { doc.getBottomLeft(), doc.getTopLeft() } };
        for (const auto& e : edges) if (l.intersects (e)) return true;
        return false;
    }

    // Shadows made from a few stacked translucent shapes. No temporary images (juce::DropShadow allocates
    // blur images on every call, which with JUCE 8's Direct2D defaults means GPU-backed memory).
    void softShadowRect (juce::Graphics& g, juce::Rectangle<float> r, int radius, float corner, float alpha, float dy)
    {
        r = r.translated (0.0f, dy);
        g.setColour (juce::Colours::black.withAlpha (alpha / (float) radius * 1.4f));
        for (int i = radius; i >= 1; --i)
            g.fillRoundedRectangle (r.expanded ((float) i), corner + (float) i);
    }

    void softShadowEllipse (juce::Graphics& g, juce::Rectangle<float> r, int radius, float alpha, float dy)
    {
        r = r.translated (0.0f, dy);
        g.setColour (juce::Colours::black.withAlpha (alpha / (float) radius * 1.4f));
        for (int i = radius; i >= 1; --i)
            g.fillEllipse (r.expanded ((float) i));
    }

    void softShadowPath (juce::Graphics& g, const juce::Path& p, int radius, float alpha, float dy)
    {
        const auto t = juce::AffineTransform::translation (0.0f, dy);
        g.setColour (juce::Colours::black.withAlpha (alpha / (float) radius * 1.4f));
        for (int i = radius; i >= 1; --i)
            g.strokePath (p, juce::PathStrokeType ((float) i * 2.0f), t);
        g.fillPath (p, t);
    }

    // lime glow just inside a rounded rectangle (a button "lighting up")
    void innerGlow (juce::Graphics& g, juce::Rectangle<float> b, float corner, float amount)
    {
        if (amount <= 0.01f) return;
        for (int k = 1; k <= 5; ++k)
        {
            g.setColour (ui::lime.withAlpha (amount * (float) (6 - k) * 0.045f));
            g.drawRoundedRectangle (b.reduced ((float) k * 0.8f), juce::jmax (1.0f, corner - (float) k * 0.5f), 1.3f);
        }
    }

    void paintRaised (juce::Graphics& g, juce::Rectangle<float> b, bool highlighted)
    {
        softShadowRect (g, b, 3, 3.0f, 0.55f, 1.0f);
        const float lift = highlighted ? 0.08f : 0.0f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff66727a).brighter (lift), 0.0f, b.getY(),
                                                 juce::Colour (0xff48535a).brighter (lift), 0.0f, b.getBottom(), false));
        g.fillRoundedRectangle (b, 3.0f);
        g.setColour (juce::Colour (0x33ffffff));
        g.drawHorizontalLine ((int) b.getY() + 1, b.getX() + 3, b.getRight() - 3);
        {   // worn: a rubbed, lighter patch on the top edge and one corner (same spot every time for this size)
            juce::Random wear ((juce::int64) (b.getWidth() * 31.0f + b.getHeight() * 17.0f));
            const float len = b.getWidth() * (0.2f + 0.3f * wear.nextFloat());
            const float x = b.getX() + 2.0f + wear.nextFloat() * juce::jmax (1.0f, b.getWidth() - 4.0f - len);
            g.setColour (juce::Colours::white.withAlpha (0.16f));
            g.fillRect (x, b.getY() + 0.5f, len, 1.5f);
            g.setColour (juce::Colours::white.withAlpha (0.10f));
            g.fillEllipse (wear.nextBool() ? b.getX() + 0.5f : b.getRight() - 3.5f, b.getY() + 0.5f, 3.0f, 2.0f);
        }
        g.setColour (highlighted ? ui::lime.withAlpha (0.45f) : ui::charcoal);          // hover: lime rim + faint glow
        g.drawRoundedRectangle (b, 3.0f, 1.0f);
        if (highlighted) innerGlow (g, b, 3.0f, 0.35f);
    }

    void paintPressed (juce::Graphics& g, juce::Rectangle<float> b, bool accent, float glow = 0.0f)
    {
        g.setColour (juce::Colour (0xff2d353a));
        g.fillRoundedRectangle (b, 3.0f);
        g.setColour (accent ? ui::lime.withAlpha (0.75f) : ui::charcoal);
        g.drawRoundedRectangle (b, 3.0f, 1.2f);
        innerGlow (g, b, 3.0f, glow);                                                    // lights up while pressed / switched on
    }

    void drawGrime (juce::Graphics& g, int w, int h)
    {
        juce::Random rnd (0xD0BC);
        for (int i = 0; i < 18; ++i)                              // soft oily smudges
        {
            const float cx = rnd.nextFloat() * (float) w, cy = rnd.nextFloat() * (float) h, r = 30.0f + rnd.nextFloat() * 100.0f;
            g.setGradientFill (juce::ColourGradient (juce::Colour (0x16000000), cx, cy, juce::Colour (0x00000000), cx + r, cy, true));
            g.fillEllipse (cx - r, cy - r, r * 2, r * 2);
        }
        for (int i = 0; i < 3200; ++i)                            // dirt + dust speckles
        {
            const float sx = rnd.nextFloat() * (float) w, sy = rnd.nextFloat() * (float) h, sz = 0.5f + rnd.nextFloat() * 1.3f;
            g.setColour (rnd.nextFloat() < 0.7f ? juce::Colours::black.withAlpha (0.10f + rnd.nextFloat() * 0.35f)
                                                : juce::Colours::white.withAlpha (0.03f + rnd.nextFloat() * 0.07f));
            g.fillEllipse (sx, sy, sz, sz);
        }
        for (int i = 0; i < 70; ++i)                              // scratches
        {
            const float sx = rnd.nextFloat() * (float) w, sy = rnd.nextFloat() * (float) h;
            const float len = 15.0f + rnd.nextFloat() * 130.0f;
            const float ang = (rnd.nextFloat() - 0.5f) * 1.2f + (rnd.nextBool() ? 0.0f : 1.2f);
            g.setColour ((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.05f + rnd.nextFloat() * 0.10f));
            const juce::Line<float> ln (sx, sy, sx + std::cos (ang) * len, sy + std::sin (ang) * len);
            if (crossesDoctor (ln, 1.0f)) continue;                   // nothing runs across the plague doctor
            g.drawLine (ln, 0.6f);
        }
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x00000000), (float) w * 0.5f, (float) h * 0.5f,
                                                 juce::Colour (0x70000000), 0.0f, 0.0f, true));    // vignette
        g.fillAll();
    }
}

//==============================================================================
// Pixel-art plague doctor (28 x 28): slouchy black beanie with a pompom and a ribbed flap, black headphones under
// it, hood, long leather beak and baby-blue lenses. Drawn as plain squares (crisp at any zoom). hover 0..1: the head tilts in 3 stepped frames, lenses glow.
void drawPlagueDoctor (juce::Graphics& g, juce::Rectangle<float> a, float hover, float bodyBottom, float flop)
{
    static const char* const frames[3][28] = {
        {
            "KKK.........................",
            "KNNKKKKK....................",
            "KKNNNNNNKKKKKK..............",
            "..KKNNNNNNNNNNKK............",
            "....KNNNNNNNNNNNK...........",
            "....KKKKKKKKKKKKKKK.........",
            "...KnNnNnNnNnNnNnnK.........",
            "...KnNnNnNnNnNnNnnK.........",
            "...KnNnNnNnNnNnNnnK.........",
            ".PPPPKKKKKKKKKKKKKKK........",
            "PPppPPDKLLLLKGKLBBK.........",
            "PpPPPPKLBBBbLKGKKBK.........",
            "PpPPPPLbWWBbLKGGGKK.........",
            "PPPPPPLbBBBbLKGGGGGK........",
            ".PPPPKKLbBbbLKGGGGGGK.......",
            ".....KKLLbbLKGGGGGGGGK......",
            ".....KHKKLLKGGGGGGGGGGK.....",
            "......KHHHHHKKTTTTTTTTTK....",
            ".......KHHHHHHKKKTTTTTTTK...",
            ".......HKKKKKKH..KKTTTTTK...",
            ".......HHHHHHHH....KKKTTTK..",
            "......KHHHHHHHHKK.....KKKTK.",
            "...KMMMMDDDDDDDDDKK......KK.",
            "..KDDDDDDDDDDDDDDDDK........",
            ".KDDDDDDDDDDDDDDDDDDK.......",
            ".KHHHHHHHHHHHHHHHHHHK.......",
            "KHHHHHHHHHHHHHHHHHHHHK......",
            "HHHHHHHHHHHHHHHHHHHHHK......"
        },
        {
            "KKK.........................",
            "KNNKKKKK....................",
            "KKNNNNNNKKKKKK..............",
            "..KKNNNNNNNNNNKK............",
            "....KNNNNNNNNNNNK...........",
            "....KKKKKKKKKKKKKKK.........",
            "...KnNnNnNnNnNnNnnK.........",
            "...KnNnNnNnNnNnNnnK.........",
            "...KnNnNnNnNnNnNnnK.........",
            ".PPPPKKKKKKKKKKKKKKK........",
            "PPppPPKLLLLKGKKBBK..........",
            "PpPPPPLLBBbLKGGKKK..........",
            "PpPPPPLBWBBbLGGGGGK.........",
            "PPPPPPLBBBBbLGGGGGGKK.......",
            ".PPPPKLbBBbLLGGGGGGGGK......",
            "....KHKLbbbLKGGGGGGGGGK.....",
            ".....KHKLLLKTTTTTTTTTTTK....",
            ".....KHHHHHHKKKTTTTTTTTK....",
            "......KKHHHHHKKKKKTTTTTTK...",
            ".......HKKKKKHH...KKKTTTTK..",
            ".......HHHHHHHH......KKKTTK.",
            "......KHHHHHHHHKK.......KKK.",
            "...KMMMMDDDDDDDDDKK.........",
            "..KDDDDDDDDDDDDDDDDK........",
            ".KDDDDDDDDDDDDDDDDDDK.......",
            ".KHHHHHHHHHHHHHHHHHHK.......",
            "KHHHHHHHHHHHHHHHHHHHHK......",
            "HHHHHHHHHHHHHHHHHHHHHK......"
        },
        {
            "KKK.........................",
            "KNNKKKKK....................",
            "KKNNNNNNKKKKKK..............",
            "..KKNNNNNNNNNNKK............",
            "....KNNNNNNNNNNNK...........",
            "....KKKKKKKKKKKKKKK.........",
            "...KnNnNnNnNnNnNnnK.........",
            "...KnNnNnNnNnNnNnnK.........",
            "...KnNnNnNnNnNnNnnK.........",
            ".PPPPKKKKKKKKKKKKKKK........",
            "PPppPPKLLLLKKKKBBK..........",
            "PpPPPPLbBBbLKGGKKK..........",
            "PpPPPPLWWBbLKGGGGGKK........",
            "PPPPPPLBBBbLKGGGGGGGK.......",
            ".PPPPKLbBBbLKGGGGGGGGK......",
            "....KHLLbbLLKGGGGGGGGGK.....",
            ".....KKKLLLKTTTTTTTTTTTK....",
            ".....KHHKKHHKKKTTTTTTTTTK...",
            "......KHHHHHHKHKKKKTTTTTTK..",
            ".......KKKKKKHH....KKKKTTK..",
            ".......HHHHHHHH........KKKK.",
            "......KHHHHHHHHKK...........",
            "...KMMMMDDDDDDDDDKK.........",
            "..KDDDDDDDDDDDDDDDDK........",
            ".KDDDDDDDDDDDDDDDDDDK.......",
            ".KHHHHHHHHHHHHHHHHHHK.......",
            "KHHHHHHHHHHHHHHHHHHHHK......",
            "HHHHHHHHHHHHHHHHHHHHHK......"
        }
    };

    const juce::Colour lensHot (0xffc4ecff);
    auto colourFor = [hover, lensHot] (char c) -> juce::Colour
    {
        switch (c)
        {
            case 'K': return juce::Colour (0xff0a0c0d);   // outline
            case 'D': return juce::Colour (0xff2a3236);   // cloth
            case 'H': return juce::Colour (0xff1a1f22);   // cloth shade
            case 'M': return juce::Colour (0xff424d53);   // hat / collar
            case 'T': return juce::Colour (0xff465259);   // beak
            case 'G': return juce::Colour (0xff606c73);   // beak, lit side
            case 'L': return juce::Colour (0xff96a2a8);   // lens ring
            case 'B': return juce::Colour (0xff89cff0).interpolatedWith (lensHot, hover);            // baby-blue lens
            case 'b': return juce::Colour (0xff58aad6).interpolatedWith (juce::Colour (0xff89cff0), hover * 0.8f);
            case 'W': return juce::Colours::white;
            case 'S': return ui::lime;                    // (lime accent)
            case 'N': return juce::Colour (0xff262c30);   // beanie
            case 'n': return juce::Colour (0xff181c1f);   // beanie rib shade
            case 'P': return juce::Colour (0xff060708);   // headphones
            case 'p': return juce::Colour (0xff69747a);   // headphone cup highlight
            default:  return juce::Colours::transparentBlack;
        }
    };

    // squares overlap their neighbours by a fraction of a pixel: no seams at fractional display scales
    const int frame = hover < 0.34f ? 0 : (hover < 0.67f ? 1 : 2);
    const float s = a.getWidth() / 28.0f;
    // no tile: he sits straight on the header. A soft drop shadow first so he lifts off it.
    for (int pass = 0; pass < 2; ++pass)
    {
        const float ox = pass == 0 ? 1.5f : 0.0f, oy = pass == 0 ? 2.5f : 0.0f;
        if (pass == 0) g.setColour (juce::Colours::black.withAlpha (0.35f));
        for (int y = 0; y < 28; ++y)
            for (int x = 0; x < 28; ++x)
            {
                const char c = frames[frame][y][x];
                if (c == '.') continue;
                // the beanie's slouch + pompom (top left) flop: moved by flop px, more towards the tip; the cell is
                // stretched over the distance it moved, so no gaps open up between it and the rest of the beanie
                float fy = 0.0f;
                if (y <= 3 && x <= 7) fy = flop * ((y <= 1 && x <= 3) ? 1.3f : (8.0f - (float) x) / 8.0f);
                // below bodyBottom (the top of the hazard tape) only the beak is drawn: he peeks out from behind it
                float py = a.getY() + oy + (float) y * s - 0.2f;
                float ph = s + 0.4f;
                if (fy > 0.0f) { ph += fy; }                       // flopped down: top stays, cell grows downward
                else if (fy < 0.0f) { py += fy; ph -= fy; }        // flopped up
                const bool beak = y <= 22 && (c == 'T' || c == 'G' || (c == 'K' && x >= 20));   // only the beak rows (no shoulders)
                if (! beak) ph = juce::jmin (ph, bodyBottom - py);
                if (ph <= 0.0f) continue;
                if (pass == 1) g.setColour (colourFor (c));
                g.fillRect (a.getX() + ox + (float) x * s - 0.2f, py, s + 0.4f, ph);
            }
    }
}

// Two small gloved hands (same palette + shadow as the doctor), gripping the top edge of the hazard tape.
void drawDoctorHands (juce::Graphics& g, float x, float y, float s)
{
    static const char* const hand[4] = { ".K.K.K.", "KDKDKDK", "KDDDDDK", ".KKKKK." };
    for (int pass = 0; pass < 2; ++pass)
        for (int k = 0; k < 2; ++k)                                       // left hand, right hand (under the beak)
        {
            const float hx = x + (float) (k * 13) * s + (pass == 0 ? 1.5f : 0.0f), hy = y + (pass == 0 ? 2.5f : 0.0f);
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 7; ++c)
                {
                    const char ch = hand[r][c];
                    if (ch == '.') continue;
                    g.setColour (pass == 0 ? juce::Colours::black.withAlpha (0.35f)
                                           : (ch == 'K' ? juce::Colour (0xff0a0c0d) : juce::Colour (0xff2a3236)));
                    g.fillRect (hx + (float) c * s - 0.2f, hy + (float) r * s - 0.2f, s + 0.4f, s + 0.4f);
                }
        }
}

//==============================================================================
DonkLookAndFeel::DonkLookAndFeel()
{
    if (auto tf = ui::typeface (false)) setDefaultSansSerifTypeface (tf);   // menus, text boxes, dialogs: Oswald too
    setColour (juce::Slider::textBoxTextColourId, ui::light);
    setColour (juce::Slider::textBoxOutlineColourId, ui::charcoal);
    setColour (juce::Slider::textBoxBackgroundColourId, ui::panel);
    setColour (juce::Slider::textBoxHighlightColourId, ui::lime.withAlpha (0.3f));
    setColour (juce::TooltipWindow::backgroundColourId, ui::panel);
    setColour (juce::TooltipWindow::textColourId, ui::light);
    setColour (juce::TooltipWindow::outlineColourId, ui::charcoal);
    setColour (juce::PopupMenu::backgroundColourId, ui::panel);
    setColour (juce::PopupMenu::textColourId, ui::light);
    setColour (juce::PopupMenu::headerTextColourId, ui::dim);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, ui::lime.withAlpha (0.22f));
    setColour (juce::PopupMenu::highlightedTextColourId, ui::lime);
    setColour (juce::AlertWindow::backgroundColourId, ui::panel);
    setColour (juce::AlertWindow::textColourId, ui::light);
    setColour (juce::AlertWindow::outlineColourId, ui::lime.withAlpha (0.6f));
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff2e363b));
    setColour (juce::TextEditor::textColourId, ui::light);
    setColour (juce::TextEditor::outlineColourId, ui::charcoal);
    setColour (juce::TextEditor::focusedOutlineColourId, ui::lime);
    setColour (juce::TextEditor::highlightColourId, ui::lime.withAlpha (0.3f));
    setColour (juce::CaretComponent::caretColourId, ui::lime);
}

void DonkLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, juce::Slider& slider)
{
    {   // after NEW DONK & co the EASY knobs swing from their old to their new position (display only)
        const float at = (float) slider.getProperties().getWithDefault ("animT", 1.0f);
        if (at < 1.0f)
        {
            const float from = (float) slider.getProperties().getWithDefault ("animFrom", pos);
            const float e = 1.0f - (1.0f - at) * (1.0f - at) * (1.0f - at);   // ease out
            pos = from + (pos - from) * e;
        }
    }
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    {   // the knob sits at the top of its box (its label is just above), as big as the width allows
        const float side = juce::jmin (b.getWidth(), b.getHeight());
        b = juce::Rectangle<float> (side, side).withCentre ({ b.getCentreX(), b.getY() + side * 0.5f });
    }
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float arcR = r - 2.0f;
    const float glow = (float) slider.getProperties().getWithDefault ("glow", 0.0f);     // 0..1, set by GlowOnMouse

    juce::Path track, value;
    const bool bipolar = (bool) slider.getProperties().getWithDefault ("bipolar", false);
    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;        // bipolar: arc grows from 12 o'clock
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
    g.setColour (ui::charcoal);
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    if (glow > 0.01f)                                                   // halo around the value arc
    {
        g.setColour (ui::lime.withAlpha (0.06f * glow));
        for (int k = 4; k >= 1; --k)
            g.strokePath (value, juce::PathStrokeType (3.0f + (float) k * 2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    }
    g.setColour (ui::lime);
    g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

    // flat, minimal cap: one soft shadow, one gentle top-to-bottom shade, a thin rim, a single pointer line
    const float bodyR = arcR - 9.0f;
    softShadowEllipse (g, { c.x - bodyR, c.y - bodyR, bodyR * 2, bodyR * 2 }, 6, 0.5f, 3.0f);
    if (glow > 0.01f)                                                   // the knob lights up while you hold it
    {
        g.setColour (ui::lime.withAlpha (0.05f * glow));
        for (int k = 5; k >= 1; --k)
            g.fillEllipse (c.x - bodyR - (float) k * 1.4f, c.y - bodyR - (float) k * 1.4f, (bodyR + (float) k * 1.4f) * 2.0f, (bodyR + (float) k * 1.4f) * 2.0f);
    }
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff434b50).brighter (0.12f * glow), c.x, c.y - bodyR,
                                             juce::Colour (0xff30373b).brighter (0.12f * glow), c.x, c.y + bodyR, false));
    g.fillEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2, bodyR * 2);
    g.setColour (glow > 0.01f ? ui::charcoal.interpolatedWith (ui::lime, 0.7f * glow) : ui::charcoal);
    g.drawEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2, bodyR * 2, 1.0f + 0.8f * glow);

    // pointer: a dot near the rim
    const float dotR = juce::jmax (1.8f, bodyR * 0.09f), dotAt = bodyR - dotR - 3.0f;
    g.setColour (ui::light.interpolatedWith (ui::lime, glow));
    g.fillEllipse (c.x + std::sin (angle) * dotAt - dotR, c.y - std::cos (angle) * dotAt - dotR, dotR * 2.0f, dotR * 2.0f);

    // the value, inside the knob, in the thinner cut of the font
    // number on top, unit (if any) smaller underneath; each line centred by its real ink, not its advance width
    const auto valueText = slider.getTextFromValue (slider.getValue()).trim();
    juce::String number = valueText, unit;
    {
        int k = 0;                                                     // the number: sign, digits, dot, comma
        while (k < valueText.length() && juce::String ("+-0123456789.,").containsChar (valueText[k])) ++k;
        if (k > 0 && k < valueText.length()) { number = valueText.substring (0, k).trim(); unit = valueText.substring (k).trim(); }
    }
    const float fs = juce::jlimit (8.0f, 13.0f, bodyR * 0.5f), us = fs * 0.72f;
    const float maxW = (bodyR - dotR * 2.0f - 3.0f) * 1.7f;
    g.setColour (ui::light.withAlpha (0.92f).interpolatedWith (ui::lime, glow));
    auto drawCentred = [&] (const juce::String& t, float size, float midY) -> juce::Rectangle<float>
    {
        if (t.isEmpty()) return {};
        auto f = ui::font (size, false);
        juce::GlyphArrangement ga;
        ga.addLineOfText (f, t, 0.0f, 0.0f);
        auto ink = ga.getBoundingBox (0, -1, true);
        if (ink.getWidth() > maxW && ink.getWidth() > 0.0f)            // too wide: squeeze it in
        {
            const float k = maxW / ink.getWidth();
            ga.clear();
            f = ui::font (size * k, false);
            ga.addLineOfText (f, t, 0.0f, 0.0f);
            ink = ga.getBoundingBox (0, -1, true);
        }
        ga.moveRangeOfGlyphs (0, -1, c.x - ink.getCentreX(), midY - ink.getCentreY());
        ga.draw (g);
        return ink.translated (c.x - ink.getCentreX(), midY - ink.getCentreY());
    };
    const auto numInk = drawCentred (number, fs, c.y);                 // every number dead centre, unit or not
    if (unit.isNotEmpty())
    {
        g.setColour (ui::dim.interpolatedWith (ui::lime, glow));
        bool hasLetters = false;
        for (auto ch : unit) if (juce::CharacterFunctions::isLetter (ch)) { hasLetters = true; break; }
        if (hasLetters)                                                // dB, ms, Hz...: hangs below the number
            drawCentred (unit, us, c.y + fs * 0.36f + 2.5f + us * 0.36f);
        else
        {   // %, :1, # ...: small and dim, just right of the number (the number stays dead centre)
            juce::GlyphArrangement ga;
            ga.addLineOfText (ui::font (us, false), unit, 0.0f, 0.0f);
            const auto ink = ga.getBoundingBox (0, -1, true);
            ga.moveRangeOfGlyphs (0, -1, numInk.getRight() + 1.5f - ink.getX(), numInk.getBottom() - ink.getBottom());
            ga.draw (g);
        }
    }
}

void DonkLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                            bool highlighted, bool down)
{
    auto b = button.getLocalBounds().toFloat().reduced (1.0f);
    if (! button.isEnabled())                                 // greyed out (LEARN KICK outside SC INPUT)
    {
        g.setColour (juce::Colour (0xff2c3438));
        g.fillRoundedRectangle (b, 3.0f);
        g.setColour (ui::charcoal.withAlpha (0.8f));
        g.drawRoundedRectangle (b, 3.0f, 1.0f);
        return;
    }
    const bool on = button.getToggleState();
    if (down || on) paintPressed (g, b, on || down, down ? 1.0f : 0.25f);
    else            paintRaised (g, b, highlighted);
}

void DonkLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool down)
{
    const bool off = (bool) button.getProperties().getWithDefault ("off", false);   // e.g. the FX tab while the FX are off
    g.setColour (off ? ui::dim.withAlpha (0.55f)
                     : ! button.isEnabled() ? ui::dim.withAlpha (0.35f) : (button.getToggleState() || down) ? ui::lime : ui::light);
    const bool isTab = (bool) button.getProperties().getWithDefault ("tab", false);
    const bool taped = isTab && (bool) button.getProperties().getWithDefault ("locked", false);
    const auto text = button.getProperties().getWithDefault ("label", button.getButtonText()).toString();   // shown label
    if (text == "<" || text == ">")
    {   // arrow buttons: a filled triangle, exactly like the preset browser's arrows
        const float cx = (float) button.getWidth() * 0.5f, cy = (float) button.getHeight() * 0.5f;
        juce::Path tri;
        if (text == "<") tri.addTriangle (cx + 2.5f, cy - 4.0f, cx + 2.5f, cy + 4.0f, cx - 3.0f, cy);
        else             tri.addTriangle (cx - 2.5f, cy - 4.0f, cx - 2.5f, cy + 4.0f, cx + 3.0f, cy);
        g.fillPath (tri);
        return;
    }
    g.setFont (ui::font (isTab ? 13.5f : (button.getHeight() <= 22 ? 9.5f : 11.5f), true));   // small buttons get small text
    if (button.getProperties().getWithDefault ("icon", {}).toString() == "sub")
    {   // SUB: one cycle of a sine next to the word
        const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text), ic = 15.0f, gap = 5.0f;
        const float x0 = ((float) button.getWidth() - (ic + gap + tw)) * 0.5f, cy = (float) button.getHeight() * 0.5f;
        juce::Path sine;
        for (int k = 0; k <= 24; ++k)
        {
            const float t = (float) k / 24.0f;
            const float px = x0 + ic * t, py = cy - 4.5f * std::sin (t * juce::MathConstants<float>::twoPi);
            if (k == 0) sine.startNewSubPath (px, py); else sine.lineTo (px, py);
        }
        g.strokePath (sine, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawText (text, juce::Rectangle<float> (x0 + ic + gap, 0.0f, tw + 2.0f, (float) button.getHeight()).toNearestInt(),
                    juce::Justification::centredLeft, false);
    }
    else
        g.drawText (text, button.getLocalBounds(), juce::Justification::centred);
    if (off)                                                              // strike-through first: the NO REROLL tape covers it
    {
        const float cy = (float) button.getHeight() * 0.5f, w = (float) button.getWidth();
        g.fillRect (w * 0.25f, cy, w * 0.5f, 1.2f);
    }
    if (taped)
    {   // locked page: a strip of masking tape slapped over the name, "NO REROLL" in marker (NEW DONK skips this page)
        const juce::String tapeText ("NO REROLL");
        const auto tf = ui::font (10.5f, true);
        const float tw = juce::GlyphArrangement::getStringWidth (tf, tapeText) + 14.0f, th = 14.0f;
        const float cx = (float) button.getWidth() * 0.5f, cy = (float) button.getHeight() * 0.5f + 1.0f;
        const float shakeAng = (float) button.getProperties().getWithDefault ("tapeAng", 0.0f);   // NEW DONK hover wiggle
        juce::Path tape;                                                  // torn ends: a couple of zig-zags
        tape.startNewSubPath (-tw * 0.5f, -th * 0.5f + 0.6f);
        tape.lineTo (tw * 0.5f, -th * 0.5f);
        tape.lineTo (tw * 0.5f - 1.6f, -th * 0.5f + 3.0f);
        tape.lineTo (tw * 0.5f, th * 0.5f - 2.5f);
        tape.lineTo (tw * 0.5f - 0.8f, th * 0.5f);
        tape.lineTo (-tw * 0.5f + 0.6f, th * 0.5f - 0.6f);
        tape.lineTo (-tw * 0.5f + 1.6f, th * 0.5f - 3.5f);
        tape.lineTo (-tw * 0.5f, -th * 0.5f + 3.0f);
        tape.closeSubPath();
        const auto tr = juce::AffineTransform::rotation (-0.06f + shakeAng).translated (cx, cy);
        tape.applyTransform (tr);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillPath (tape, juce::AffineTransform::translation (0.0f, 1.2f));
        g.setColour (juce::Colour (0xffe6dcbd));
        g.fillPath (tape);
        juce::Graphics::ScopedSaveState keepTape (g);
        g.addTransform (tr);
        g.setColour (juce::Colour (0xff1b1f21));
        g.setFont (tf);
        g.drawText (tapeText, juce::Rectangle<float> (-tw * 0.5f, -th * 0.5f, tw, th).toNearestInt(), juce::Justification::centred);
    }
}

//---------------------------------------------------------------- menus + dialogs: dark steel plate, hazard stripe, lime
namespace
{
    void hazardStripe (juce::Graphics& g, juce::Rectangle<float> r, float alpha = 0.85f)
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (r.toNearestInt());
        g.setColour (juce::Colour (0xff101315));
        g.fillRect (r);
        g.setColour (ui::lime.withAlpha (alpha));
        const float h = r.getHeight();
        for (float sx = r.getX() - h * 2.0f; sx < r.getRight() + h; sx += h * 2.2f)
        {
            juce::Path stripe;
            stripe.startNewSubPath (sx, r.getBottom()); stripe.lineTo (sx + h * 1.1f, r.getBottom());
            stripe.lineTo (sx + h * 2.1f, r.getY());     stripe.lineTo (sx + h, r.getY());
            stripe.closeSubPath();
            g.fillPath (stripe);
        }
    }

    void plateScrew (juce::Graphics& g, float cx, float cy)
    {
        g.setColour (juce::Colour (0xff15191b));
        g.fillEllipse (cx - 2.2f, cy - 2.2f, 4.4f, 4.4f);
        g.setColour (juce::Colour (0xff5b666c));
        g.fillEllipse (cx - 1.6f, cy - 1.6f, 3.2f, 3.2f);
        g.setColour (juce::Colour (0xff15191b));
        g.drawLine (cx - 1.2f, cy + 0.6f, cx + 1.2f, cy - 0.6f, 0.8f);   // slot
    }

    void steelPlate (juce::Graphics& g, juce::Rectangle<float> b, bool stripe)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b3337), 0.0f, b.getY(), juce::Colour (0xff1f2528), 0.0f, b.getBottom(), false));
        g.fillRect (b);
        juce::Random grit (0xF00D);                                       // a little grime, same every time
        for (int i = 0; i < (int) (b.getWidth() * b.getHeight() / 220.0f); ++i)
        {
            g.setColour (grit.nextBool() ? juce::Colours::black.withAlpha (0.10f) : juce::Colours::white.withAlpha (0.025f));
            g.fillRect (b.getX() + grit.nextFloat() * b.getWidth(), b.getY() + grit.nextFloat() * b.getHeight(), 1.0f + grit.nextFloat() * 2.0f, 1.0f);
        }
        if (stripe) hazardStripe (g, b.withHeight (4.0f));
        g.setColour (ui::lime.withAlpha (0.55f));
        g.drawRect (b, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawRect (b.reduced (1.0f), 1.0f);
    }
}

void DonkLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    const auto b = juce::Rectangle<float> ((float) width, (float) height);
    steelPlate (g, b, true);
    if (width > 60 && height > 40)
        for (auto pt : { juce::Point<float> (6.0f, 10.0f), { b.getRight() - 6.0f, 10.0f },
                         { 6.0f, b.getBottom() - 6.0f }, { b.getRight() - 6.0f, b.getBottom() - 6.0f } })
            plateScrew (g, pt.x, pt.y);
}

int DonkLookAndFeel::getPopupMenuBorderSize() { return 6; }

juce::Font DonkLookAndFeel::getPopupMenuFont() { return ui::font (12.5f, true); }

void DonkLookAndFeel::getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight,
                                                 int& idealWidth, int& idealHeight)
{
    if (isSeparator) { idealWidth = 50; idealHeight = 9; return; }
    juce::LookAndFeel_V4::getIdealPopupMenuItemSize (text, isSeparator, standardMenuItemHeight, idealWidth, idealHeight);
    idealHeight = juce::jmax (idealHeight, 22);
    idealWidth += 14;                                                     // room for the LED on the left
}

void DonkLookAndFeel::drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name)
{
    const auto r = area.toFloat().reduced (8.0f, 0.0f);
    const auto f = ui::font (10.0f, true);
    g.setFont (f);
    g.setColour (ui::lime.withAlpha (0.8f));
    const auto txt = name.toUpperCase();
    const float tw = juce::GlyphArrangement::getStringWidth (f, txt);
    g.drawText (txt, r.withTrimmedTop (4.0f).toNearestInt(), juce::Justification::centredLeft, true);
    if (r.getWidth() - tw - 10.0f > 8.0f)                                 // a dashed rule after the name
    {
        g.setColour (ui::dim.withAlpha (0.25f));
        for (float x = r.getX() + tw + 8.0f; x < r.getRight() - 2.0f; x += 5.0f)
            g.fillRect (x, r.getCentreY() + 2.0f, 3.0f, 1.0f);
    }
}

void DonkLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                         bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                         const juce::String& shortcutKeyText, const juce::Drawable* icon, const juce::Colour* textColour)
{
    auto r = area.toFloat();
    if (isSeparator)
    {
        g.setColour (ui::dim.withAlpha (0.25f));
        for (float x = r.getX() + 8.0f; x < r.getRight() - 8.0f; x += 5.0f)
            g.fillRect (x, r.getCentreY(), 3.0f, 1.0f);
        return;
    }
    if (isHighlighted && isActive)
    {
        const auto hl = r.reduced (3.0f, 1.0f);
        g.setColour (ui::lime.withAlpha (0.13f));
        g.fillRoundedRectangle (hl, 2.0f);
        g.setColour (ui::lime.withAlpha (0.5f));
        g.drawRoundedRectangle (hl, 2.0f, 1.0f);
        g.setColour (ui::lime);
        g.fillRect (hl.getX() + 1.0f, hl.getY() + 3.0f, 2.0f, hl.getHeight() - 6.0f);   // notch
    }
    // LED: lit = the current one (ticked)
    const float lx = r.getX() + 12.0f, cy = r.getCentreY();
    if (isTicked)
    {
        g.setColour (ui::lime.withAlpha (0.25f));
        g.fillEllipse (lx - 5.0f, cy - 5.0f, 10.0f, 10.0f);
    }
    g.setColour (isTicked ? ui::lime : juce::Colour (0xff141819));
    g.fillEllipse (lx - 2.8f, cy - 2.8f, 5.6f, 5.6f);
    auto content = r.withTrimmedLeft (22.0f).withTrimmedRight (8.0f);
    if (icon != nullptr)                                                  // e.g. the little wave pictures
    {
        const auto ib = content.removeFromLeft (content.getHeight() * 1.8f).reduced (1.0f, 2.0f);
        icon->drawWithin (g, ib, juce::RectanglePlacement::centred, isActive ? 1.0f : 0.4f);
        content.removeFromLeft (6.0f);
    }
    if (hasSubMenu)
    {
        const float ax = content.getRight() - 3.0f;
        juce::Path tri;
        tri.addTriangle (ax - 4.0f, cy - 4.0f, ax - 4.0f, cy + 4.0f, ax + 1.0f, cy);
        g.setColour (isHighlighted ? ui::lime : ui::dim);
        g.fillPath (tri);
        content.removeFromRight (12.0f);
    }
    g.setFont (getPopupMenuFont());
    g.setColour (! isActive ? ui::dim.withAlpha (0.35f)
                 : textColour != nullptr ? *textColour
                 : (isHighlighted || isTicked) ? ui::lime : ui::light);
    if (shortcutKeyText.isNotEmpty())
    {
        g.setFont (ui::font (10.0f, false));
        g.drawText (shortcutKeyText, content.toNearestInt(), juce::Justification::centredRight, true);
        g.setFont (getPopupMenuFont());
    }
    g.drawFittedText (text, content.toNearestInt(), juce::Justification::centredLeft, 1, 0.9f);
}

void DonkLookAndFeel::drawAlertBox (juce::Graphics& g, juce::AlertWindow& alert, const juce::Rectangle<int>& textArea, juce::TextLayout& textLayout)
{
    const auto b = alert.getLocalBounds().toFloat();
    steelPlate (g, b, true);
    for (auto pt : { juce::Point<float> (8.0f, 12.0f), { b.getRight() - 8.0f, 12.0f },
                     { 8.0f, b.getBottom() - 8.0f }, { b.getRight() - 8.0f, b.getBottom() - 8.0f } })
        plateScrew (g, pt.x, pt.y);
    textLayout.draw (g, textArea.toFloat());                              // (no icon: the title says it all)
}

juce::Font DonkLookAndFeel::getAlertWindowTitleFont()   { return ui::font (17.0f, true); }
juce::Font DonkLookAndFeel::getAlertWindowMessageFont() { return ui::font (12.5f, false); }
juce::Font DonkLookAndFeel::getAlertWindowFont()        { return ui::font (12.5f, false); }

// Embedded artwork: decoded once into a software image (never GPU-backed), drawn into the cached background, then freed.
static juce::Image loadAsset (const void* data, size_t size)
{
    const auto loaded = juce::ImageFileFormat::loadFrom (data, size);
    if (! loaded.isValid()) return {};
    juce::Image sw (juce::Image::ARGB, loaded.getWidth(), loaded.getHeight(), true, juce::SoftwareImageType());
    juce::Graphics gg (sw);
    gg.drawImageAt (loaded, 0, 0);
    return sw;
}

// ---- "damaged Soviet apartment block" dressing: everything below is drawn once into the cached background ----
static void drawRustyScrew (juce::Graphics& g, float cx, float cy, float r, float angle, bool phillips, bool rust)
{
    if (rust)                                                 // rust streak running down from the screw
    {
        const juce::Colour rustC (0xff7b4b2a);
        g.setGradientFill (juce::ColourGradient (rustC.withAlpha (0.4f), cx, cy, rustC.withAlpha (0.0f), cx, cy + r * 5.0f, false));
        g.fillRect (cx - r * 0.45f, cy, r * 0.9f, r * 5.0f);
    }
    softShadowEllipse (g, { cx - r, cy - r, r * 2.0f, r * 2.0f }, 3, 0.6f, 1.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff9aa5ab), cx, cy - r, juce::Colour (0xff3b454a), cx, cy + r, false));
    g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
    g.setColour (ui::charcoal);
    g.drawEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f, 1.0f);
    const float dx = std::cos (angle) * r * 0.7f, dy = std::sin (angle) * r * 0.7f;
    g.drawLine (cx - dx, cy - dy, cx + dx, cy + dy, 1.5f);
    if (phillips) g.drawLine (cx + dy, cy - dx, cx - dy, cy + dx, 1.5f);
}

// Tar-sealed joint between two concrete wall panels.
static void drawSeam (juce::Graphics& g, bool vertical, float pos, float from, float to, int seed)
{
    juce::Random rnd (seed);
    const float len = to - from;
    auto R = [&] (float a, float b, float c, float d) { return vertical ? juce::Rectangle<float> (a, b, c, d) : juce::Rectangle<float> (b, a, d, c); };
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.fillRect (R (pos - 3.0f, from, 1.5f, len));
    g.setColour (juce::Colour (0xff141819));
    g.fillRect (R (pos - 1.5f, from, 3.0f, len));
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillRect (R (pos + 1.5f, from, 1.0f, len));
    for (float t = from; t < to; t += 14.0f + rnd.nextFloat() * 30.0f)      // blobs of squeezed-out tar
    {
        const float o = (rnd.nextFloat() - 0.5f) * 3.0f, w = 3.0f + rnd.nextFloat() * 4.0f;
        g.setColour (juce::Colour (0xff141819).withAlpha (0.85f));
        if (vertical) g.fillEllipse (pos + o - w * 0.5f, t, w, w * 1.4f);
        else          g.fillEllipse (t, pos + o - w * 0.5f, w * 1.4f, w);
    }
}

// Rust / water stains running down from a horizontal edge.
static void drawRustStreaks (juce::Graphics& g, float x0, float x1, float y0, int n, float maxLen, int seed)
{
    juce::Random rnd (seed);
    const juce::Colour rust (0xff7b4b2a);
    for (int i = 0; i < n; ++i)
    {
        const float x = x0 + rnd.nextFloat() * (x1 - x0);
        const float len = maxLen * (0.3f + 0.7f * rnd.nextFloat()), w = 1.0f + rnd.nextFloat() * 3.5f;
        g.setGradientFill (juce::ColourGradient (rust.withAlpha (0.10f + 0.22f * rnd.nextFloat()), x, y0,
                                                 rust.withAlpha (0.0f), x, y0 + len, false));
        g.fillRect (x, y0, w, len);
    }
}

// Extra wear, drawn over the panel and the plates (controls, labels and displays still go on top): darker grime
// splotches where hands rub, rust stains, and rust rings around the four corner screws. Fixed seed: always the same.
// Kept off the header's left corner (plague doctor + logo) and off the hazard tape.
static void drawWearSplotches (juce::Graphics& g, float W, float H)
{
    juce::Random rnd (0x5107);
    auto keepOut = [W] (float x, float y, float r)
    {
        if (x - r < 330.0f && y - r < 80.0f) return true;                       // doctor + logo corner
        if (y + r > 61.0f && y - r < 76.0f) return true;                        // hazard tape (+ its glow)
        return x < 0.0f || x > W;
    };
    auto blot = [&g] (float x, float y, float r, juce::Colour c, float alpha, juce::Random& rr)
    {
        for (int k = 0; k < 6; ++k)                                             // a few overlapping soft blobs: irregular edge
        {
            const float ox = (rr.nextFloat() - 0.5f) * r * 1.1f, oy = (rr.nextFloat() - 0.5f) * r * 0.8f;
            const float rad = r * (0.45f + 0.5f * rr.nextFloat());
            const juce::Point<float> cpt (x + ox, y + oy);
            g.setGradientFill (juce::ColourGradient (c.withAlpha (alpha * (0.6f + 0.4f * rr.nextFloat())), cpt,
                                                     c.withAlpha (0.0f), cpt.translated (rad, 0.0f), true));
            g.fillEllipse (cpt.x - rad, cpt.y - rad * 0.8f, rad * 2.0f, rad * 1.6f);
        }
    };
    const juce::Colour dirt (0xff15130f), rust (0xff7b4b2a), rustDark (0xff4a2a17);
    // grime: biased towards the corners of the knob row and the footer, where hands go
    const juce::Point<float> hot[] = { { 30.0f, 260.0f }, { W - 30.0f, 262.0f }, { 40.0f, 370.0f }, { W - 40.0f, 372.0f },
                                       { 30.0f, 395.0f }, { W * 0.5f, 400.0f }, { W - 60.0f, 398.0f }, { 360.0f, 140.0f } };
    for (int i = 0; i < 22; ++i)
    {
        juce::Point<float> c;
        if (i < 14) c = hot[(size_t) (i % 8)].translated ((rnd.nextFloat() - 0.5f) * 70.0f, (rnd.nextFloat() - 0.5f) * 30.0f);
        else        c = { 20.0f + rnd.nextFloat() * (W - 40.0f), 90.0f + rnd.nextFloat() * (H - 110.0f) };
        const float r = 10.0f + rnd.nextFloat() * 22.0f;
        if (keepOut (c.x, c.y, r)) continue;
        blot (c.x, c.y, r, dirt, 0.10f + 0.08f * rnd.nextFloat(), rnd);
    }
    // rust stains: along the bottom edges of the panels, with a few darker specks in them
    for (int i = 0; i < 12; ++i)
    {
        const float x = 20.0f + rnd.nextFloat() * (W - 40.0f);
        const float y = (rnd.nextBool() ? 118.0f : (rnd.nextBool() ? 372.0f : H - 8.0f)) + (rnd.nextFloat() - 0.5f) * 6.0f;
        const float r = 5.0f + rnd.nextFloat() * 10.0f;
        if (keepOut (x, y, r)) continue;
        blot (x, y, r, rust, 0.12f + 0.10f * rnd.nextFloat(), rnd);
        for (int k = 0; k < 4; ++k)
        {
            g.setColour (rustDark.withAlpha (0.25f + 0.2f * rnd.nextFloat()));
            const float sz = 0.8f + rnd.nextFloat() * 1.6f;
            g.fillEllipse (x + (rnd.nextFloat() - 0.5f) * r * 1.4f, y + (rnd.nextFloat() - 0.5f) * r, sz, sz);
        }
    }
    // rust rings around the four corner screws (the screws are drawn on top of these)
    for (auto sc : { juce::Point<float> (11.0f, 11.0f), juce::Point<float> (W - 11.0f, 11.0f),
                     juce::Point<float> (11.0f, H - 11.0f), juce::Point<float> (W - 11.0f, H - 11.0f) })
    {
        g.setGradientFill (juce::ColourGradient (rust.withAlpha (0.35f), sc, rust.withAlpha (0.0f), sc.translated (11.0f, 0.0f), true));
        g.fillEllipse (sc.x - 11.0f, sc.y - 11.0f, 22.0f, 22.0f);
        for (int k = 0; k < 5; ++k)
        {
            const float a = rnd.nextFloat() * juce::MathConstants<float>::twoPi, d = 6.0f + rnd.nextFloat() * 4.0f;
            g.setColour (rustDark.withAlpha (0.3f));
            g.fillEllipse (sc.x + std::cos (a) * d - 0.9f, sc.y + std::sin (a) * d - 0.9f, 1.8f, 1.8f);
        }
    }
    // more rust streaks running down from the concrete seams
    drawRustStreaks (g, 0.0f, W, 123.0f, 14, 16.0f, 77);
    drawRustStreaks (g, 0.0f, W, 376.0f, 10, 10.0f, 78);
}

// Grime layer over the panel AND the plates (displays, knobs and text are drawn on top, so they stay clean):
// fine grain, blotchy dirt patches, a few light scratches. Built once (fixed seed: looks the same every time) at 2x.
static const juce::Image& grimeOverlay (juce::Image& img, int w, int h)       // img: the editor's cache
{
    if (img.isValid() && img.getWidth() == w * 2 && img.getHeight() == h * 2) return img;
    const int W = w * 2, H = h * 2;
    img = juce::Image (juce::Image::ARGB, W, H, true, juce::SoftwareImageType());
    juce::Random rnd (0x6123);
    // value noise, two octaves: big soft patches + smaller blotches
    auto grid = [&rnd] (int gw, int gh) { std::vector<float> v ((size_t) (gw * gh)); for (auto& x : v) x = rnd.nextFloat(); return v; };
    const int c1 = 170, c2 = 46;
    const int g1w = W / c1 + 2, g1h = H / c1 + 2, g2w = W / c2 + 2, g2h = H / c2 + 2;
    const auto n1 = grid (g1w, g1h), n2 = grid (g2w, g2h);
    auto sample = [] (const std::vector<float>& n, int gw, int cell, int x, int y)
    {
        const float fx = (float) x / (float) cell, fy = (float) y / (float) cell;
        const int ix = (int) fx, iy = (int) fy;
        float tx = fx - (float) ix, ty = fy - (float) iy;
        tx = tx * tx * (3.0f - 2.0f * tx); ty = ty * ty * (3.0f - 2.0f * ty);
        auto at = [&] (int a, int b) { return n[(size_t) (b * gw + a)]; };
        const float top = at (ix, iy) + (at (ix + 1, iy) - at (ix, iy)) * tx;
        const float bot = at (ix, iy + 1) + (at (ix + 1, iy + 1) - at (ix, iy + 1)) * tx;
        return top + (bot - top) * ty;
    };
    {
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
            {
                const float n = 0.65f * sample (n1, g1w, c1, x, y) + 0.35f * sample (n2, g2w, c2, x, y);
                float dirt = juce::jlimit (0.0f, 1.0f, (n - 0.56f) * 2.6f) * 0.30f;          // patches: up to ~30 %
                const float r = rnd.nextFloat();
                if (r < 0.12f)      bd.setPixelColour (x, y, juce::Colour (0xffffffff).withAlpha (0.035f + 0.03f * rnd.nextFloat()));
                else
                {
                    dirt += r * 0.07f;                                                         // grain: 0..7 % dark
                    bd.setPixelColour (x, y, juce::Colour (0xff15130f).withAlpha (juce::jmin (0.45f, dirt)));
                }
            }
    }
    juce::Graphics g (img);
    for (int i = 0; i < 26; ++i)                                                               // light scratches, also over plates
    {
        const float sx = rnd.nextFloat() * (float) W, sy = rnd.nextFloat() * (float) H;
        const float len = 30.0f + rnd.nextFloat() * 200.0f, ang = (rnd.nextFloat() - 0.5f) * 2.4f;
        g.setColour (juce::Colours::white.withAlpha (0.07f + rnd.nextFloat() * 0.09f));
        if (crossesDoctor ({ sx, sy, sx + std::cos (ang) * len, sy + std::sin (ang) * len }, 2.0f)) continue;   // (image is 2x)
        g.drawLine (sx, sy, sx + std::cos (ang) * len, sy + std::sin (ang) * len, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.12f));
        g.drawLine (sx, sy + 1.5f, sx + std::cos (ang) * len, sy + 1.5f + std::sin (ang) * len, 1.0f);
    }
    return img;
}

static void drawCrack (juce::Graphics& g, float x, float y, float angle, float length, int seed, int depth)
{
    juce::Random rnd (seed);
    juce::Path path;
    path.startNewSubPath (x, y);
    float a = angle, travelled = 0.0f;
    while (travelled < length)
    {
        a += (rnd.nextFloat() - 0.5f) * 1.0f;
        const float step = 3.0f + rnd.nextFloat() * 4.0f;
        x += std::cos (a) * step;
        y += std::sin (a) * step;
        path.lineTo (x, y);
        travelled += step;
        if (depth < 1 && rnd.nextFloat() < 0.12f)
            drawCrack (g, x, y, a + (rnd.nextBool() ? 0.9f : -0.9f), length * 0.45f, seed * 7 + (int) travelled, depth + 1);
    }
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.strokePath (path, juce::PathStrokeType (1.1f));
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.strokePath (path, juce::PathStrokeType (1.0f), juce::AffineTransform::translation (1.0f, 1.0f));
}
juce::Label* DonkLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (slider);
    l->setFont (ui::font (11.5f, true));
    l->setJustificationType (juce::Justification::centred);
    l->setColour (juce::Label::outlineColourId, ui::charcoal);
    l->setColour (juce::Label::backgroundColourId, ui::panel);
    l->setColour (juce::Label::textColourId, ui::light);
    return l;
}

// FL-style value bar: dark well, lime fill up to the value, name on the left, value on the right.
void DonkLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                                        juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearBar)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, minPos, maxPos, style, slider);
        return;
    }
    const float glow = (float) slider.getProperties().getWithDefault ("glow", 0.0f);
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (0.5f);
    if ((bool) slider.getProperties().getWithDefault ("trim", false))
    {   // TRIM: not a sound setting but a level, so it looks like a meter: amber, a dB scale, fills from 0 dB
        const juce::Colour amber (0xffffb020);
        g.setColour (juce::Colour (0xff141819));
        g.fillRoundedRectangle (b, 3.0f);
        const auto in = b.reduced (2.0f);
        const float tx = in.getX() + 30.0f, tw = in.getRight() - 52.0f - tx;              // the scale sits between the words
        const auto scale = juce::Rectangle<float> (tx, in.getY() + 2.0f, tw, in.getHeight() - 4.0f);
        auto xOf = [&] (double db) { return scale.getX() + scale.getWidth() * (float) ((db + 24.0) / 48.0); };
        g.setColour (amber.withAlpha (0.25f));
        for (int db = -24; db <= 24; db += 6)                                                 // ticks every 6 dB
            g.fillRect (xOf (db) - 0.5f, scale.getBottom() - (db == 0 ? scale.getHeight() : 3.0f), 1.0f, db == 0 ? scale.getHeight() : 3.0f);
        const float x0 = xOf (0.0), xv = xOf (slider.getValue());
        if (std::abs (xv - x0) > 0.5f)
        {
            g.setColour (amber.withAlpha (0.35f + 0.25f * glow));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (x0, xv), scale.getY() + 3.0f, juce::jmax (x0, xv), scale.getBottom() - 3.0f));
        }
        g.setColour (amber);
        g.fillRect (xv - 1.0f, scale.getY(), 2.0f, scale.getHeight());                         // the needle
        g.setColour (glow > 0.01f ? amber.withAlpha (0.4f + 0.5f * glow) : amber.withAlpha (0.4f));
        g.drawRoundedRectangle (b, 3.0f, 1.0f);
        g.setFont (ui::font (9.5f, true));
        g.setColour (amber);
        g.drawText ("TRIM", in.withWidth (28.0f).toNearestInt(), juce::Justification::centred);
        g.setColour (ui::light);
        g.drawText (slider.getTextFromValue (slider.getValue()), in.withLeft (in.getRight() - 50.0f).toNearestInt(), juce::Justification::centred);
        return;
    }
    g.setColour (ui::panel);
    g.fillRoundedRectangle (b, 3.0f);

    auto inner = b.reduced (2.0f);
    const float fx = juce::jlimit (inner.getX(), inner.getRight(), pos);
    const bool bipolar = (bool) slider.getProperties().getWithDefault ("bipolar", false);
    const float origin = bipolar ? inner.getCentreX() : inner.getX();                // bipolar: fills from the middle
    if (bipolar)
    {
        g.setColour (ui::grid);
        g.fillRect (origin - 0.5f, inner.getY() + 2.0f, 1.0f, inner.getHeight() - 4.0f);
    }
    if (std::abs (fx - origin) > 0.5f)
    {
        auto f = juce::Rectangle<float>::leftTopRightBottom (juce::jmin (origin, fx), inner.getY(), juce::jmax (origin, fx), inner.getBottom());
        g.setGradientFill (juce::ColourGradient (ui::lime.withAlpha (0.42f + 0.2f * glow), 0.0f, f.getY(),
                                                 ui::lime.withAlpha (0.20f + 0.1f * glow), 0.0f, f.getBottom(), false));
        g.fillRoundedRectangle (f, 2.0f);
        g.setColour (ui::lime);
        g.fillRect (fx - 1.5f, inner.getY(), 2.0f, inner.getHeight());
    }
    if (auto* fry = dynamic_cast<FryerSlider*> (&slider))                 // DEEP FRYER: glow + bubbles, under the text
        fry->drawHeat (g, inner, fx);
    g.setColour (glow > 0.01f ? ui::charcoal.interpolatedWith (ui::lime, 0.6f * glow) : ui::charcoal);
    g.drawRoundedRectangle (b, 3.0f, 1.0f + 0.5f * glow);
    innerGlow (g, b, 3.0f, 0.5f * glow);

    const auto value = slider.getTextFromValue (slider.getValue());
    const auto name = slider.getName();
    const auto t = inner.reduced (5.0f, 0.0f).toNearestInt();
    g.setFont (ui::font (h <= 20 ? 9.5f : 10.5f, true));
    if (name.isNotEmpty() && (bool) slider.getProperties().getWithDefault ("centred", false))
    {
        const auto label = name + "  " + value;                    // e.g. "CHORNOBYL DEEP FRYER  60 %", centred
        if (dynamic_cast<FryerSlider*> (&slider) != nullptr && fx > inner.getX() + 0.5f)
        {   // DEEP FRYER: dark over the fill, light over the empty part; the colour flips right at the fill's edge
            {
                juce::Graphics::ScopedSaveState keepDark (g);
                g.reduceClipRegion (inner.withRight (fx).toNearestInt());
                g.setColour (juce::Colour (0xff15181a));
                g.drawText (label, t, juce::Justification::centred);
            }
            juce::Graphics::ScopedSaveState keepLight (g);
            g.reduceClipRegion (juce::Rectangle<float>::leftTopRightBottom (fx, b.getY(), b.getRight(), b.getBottom()).toNearestInt());
            g.setColour (ui::light);
            g.drawText (label, t, juce::Justification::centred);
        }
        else
        {
            g.setColour (ui::light);
            g.drawText (label, t, juce::Justification::centred);
        }
    }
    else if (name.isNotEmpty())
    {
        g.setColour (ui::light);
        g.drawText (name, t, juce::Justification::centredLeft);
        g.drawText (value, t, juce::Justification::centredRight);
    }
    else
    {
        g.setColour (ui::light);
        g.drawText (value, t, juce::Justification::centred);
    }
}

//==============================================================================
namespace
{
    // one clock for the DEEP FRYER and the NEW DONK charge glow, so they pulse together
    float fryerPulse() noexcept
    {
        const double sec = juce::Time::getMillisecondCounterHiRes() * 0.001;
        return 0.85f + 0.15f * (float) std::sin (std::fmod (sec, 1000.0 * juce::MathConstants<double>::twoPi) * 4.0);
    }
}

void FryerSlider::timerCallback()
{
    if (! isShowing()) return;                                            // window closed / minimised / other page: no work
    const float v = (float) valueToProportionOfLength (getValue()), heat = v * v;
    if (v < 0.02f && bubbles.empty()) return;                             // idle at 0 %
    t += 1.0f / 30.0f;
    for (auto& b : bubbles) { b.y -= b.vy; b.ph += 0.25f; }             // all of them move, hidden ones too
    bubbles.erase (std::remove_if (bubbles.begin(), bubbles.end(), [] (const Bubble& b) { return b.y < -0.1f; }), bubbles.end());
    if (v >= 0.02f)                                                       // spread over the whole bar: the fill uncovers them,
        for (float p = 0.05f + 3.0f * v; p > 0.0f && bubbles.size() < 80; p -= 1.0f)   // and the hotter it is the more there are
            if (rng.nextFloat() < p)
                bubbles.push_back ({ rng.nextFloat(), 1.05f, (0.6f + rng.nextFloat() * 1.1f) * (0.6f + heat),
                                     (0.012f + rng.nextFloat() * 0.03f) * (0.5f + heat), rng.nextFloat() * 6.0f });
    repaint();
}

void FryerSlider::drawHeat (juce::Graphics& g, juce::Rectangle<float> inner, float fillRight)
{
    const float v = (float) valueToProportionOfLength (getValue()), heat = v * v;
    const auto fill = inner.withRight (juce::jmax (inner.getX(), fillRight));
    if (v < 0.02f || fill.getWidth() < 2.0f) return;
    juce::Graphics::ScopedSaveState keepHeat (g);
    g.reduceClipRegion (fill.toNearestInt());
    const float pulse = fryerPulse();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffdcff50).withAlpha (0.14f * heat * pulse), 0.0f, fill.getBottom(),
                                             juce::Colour (0xffdcff50).withAlpha (0.0f), 0.0f, fill.getY(), false));   // heat from below, faint
    g.fillRect (fill);
    g.setColour (ui::lime.withAlpha (0.12f * heat * pulse));
    g.drawRoundedRectangle (fill.reduced (1.0f), 2.0f, 1.5f);
    for (const auto& b : bubbles)
    {
        const float x = inner.getX() + b.x * inner.getWidth() + std::sin (b.ph) * 0.6f, y = inner.getY() + b.y * inner.getHeight();
        if (x - b.r > fill.getRight()) continue;                         // still under the empty part of the bar
        g.setColour (juce::Colour (0xffe6ffa0).withAlpha (0.12f));
        g.fillEllipse (x - b.r, y - b.r, b.r * 2.0f, b.r * 2.0f);
        g.setColour (juce::Colour (0xffe6ffa0).withAlpha (0.45f + 0.25f * heat));
        g.drawEllipse (x - b.r, y - b.r, b.r * 2.0f, b.r * 2.0f, 0.7f);
    }
}

//==============================================================================
StepSelector::StepSelector (juce::StringArray itemNames, int arrowWidth, bool waveIcon)
    : names (std::move (itemNames)), arrowW (arrowWidth), icon (waveIcon) {}

void StepSelector::step (int delta)
{
    if (stepper)
    {
        const int next = stepper (index, delta);
        if (next >= 0 && onPick) onPick (next);
        return;
    }
    const int n = names.size();
    if (n == 0) return;
    const int next = index < 0 ? (delta > 0 ? 0 : n - 1) : (index + delta + n) % n;
    if (onPick) onPick (next);
}

void StepSelector::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (w.deltaY != 0.0f) step (w.deltaY > 0.0f ? -1 : 1);
}

void StepSelector::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() && onRightClick) { onRightClick(); return; }
    pressedZone = zoneAt (e.x);
    repaint();
    if (pressedZone == 0) { step (-1); return; }
    if (pressedZone == 2) { step (1);  return; }

    juce::PopupMenu m;
    if (buildMenu) m = buildMenu();
    else
    {
        if (names.isEmpty()) m.addItem (-1, "No presets yet", false, false);
        const int perCol = (names.size() + menuColumns - 1) / juce::jmax (1, menuColumns);
        for (int i = 0; i < names.size(); ++i)
        {
            if (columnStarts.isEmpty() ? (menuColumns > 1 && i > 0 && i % perCol == 0) : columnStarts.contains (i)) m.addColumnBreak();
            if (i < headers.size() && headers[i].isNotEmpty()) m.addSectionHeader (headers[i]);
            juce::PopupMenu::Item it (names[i]);
            it.itemID = i + 1;
            it.isTicked = i == index;
            if (icon)                                                   // a tiny picture of the wave
            {
                const auto& wb = donk::waveBank();
                juce::Image img (juce::Image::ARGB, 52, 28, true, juce::SoftwareImageType());
                {
                    juce::Graphics ig (img);
                    juce::Path wave;
                    for (int k = 0; k <= 52; ++k)
                    {
                        const float px = 2.0f + 48.0f * (float) k / 52.0f, py = 14.0f - wb.read (i, (float) k / 52.0f) * 11.0f;
                        if (k == 0) wave.startNewSubPath (px, py); else wave.lineTo (px, py);
                    }
                    ig.setColour (ui::lime);
                    ig.strokePath (wave, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                }
                auto di = std::make_unique<juce::DrawableImage>();
                di->setImage (img);
                it.image = std::move (di);
            }
            m.addItem (std::move (it));
        }
    }
    juce::Component::SafePointer<StepSelector> safe (this);
    m.setLookAndFeel (&getLookAndFeel());                     // menus are their own windows: hand them the plugin's look
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                     [safe] (int result)
                     {
                         if (safe == nullptr) return;
                         safe->pressedZone = -1;
                         if (result > 0 && safe->onPick) safe->onPick (result - 1);
                         safe->repaint();
                     });
}

void StepSelector::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (ui::panel);
    g.fillRoundedRectangle (b, 4.0f);
    g.setColour (ui::charcoal);
    g.drawRoundedRectangle (b, 4.0f, 1.0f);

    for (int z : { 0, 2 })                                    // the two arrow buttons
    {
        auto r = (z == 0 ? b.withWidth ((float) arrowW - 2.0f) : b.withLeft (b.getRight() - (float) arrowW + 2.0f)).reduced (2.0f, 2.0f);
        const bool over = hover == z, down = pressedZone == z;
        if (down) paintPressed (g, r, true, 1.0f);
        else      paintRaised (g, r, over);
        juce::Path tri;
        const float cx = r.getCentreX(), cy = r.getCentreY();
        if (z == 0) tri.addTriangle (cx + 2.5f, cy - 4.0f, cx + 2.5f, cy + 4.0f, cx - 3.0f, cy);
        else        tri.addTriangle (cx - 2.5f, cy - 4.0f, cx - 2.5f, cy + 4.0f, cx + 3.0f, cy);
        g.setColour (down || over ? ui::lime : ui::light);
        g.fillPath (tri);
    }

    auto mid = b.reduced ((float) arrowW, 0.0f);
    if (hover == 1 || pressedZone == 1) innerGlow (g, mid.reduced (0.0f, 2.0f), 3.0f, pressedZone == 1 ? 1.0f : 0.45f);

    auto textArea = mid.reduced (3.0f, 0.0f);
    if (icon && index >= 0)
    {
        const auto ic = juce::Rectangle<float> (mid.getX() + 4.0f, mid.getY() + 5.0f, 26.0f, mid.getHeight() - 10.0f);
        g.setColour (ui::grid);
        g.drawHorizontalLine ((int) ic.getCentreY(), ic.getX(), ic.getRight());
        juce::Path w;
        const auto& wb = donk::waveBank();
        for (int i = 0; i <= 52; ++i)
        {
            const float px = ic.getX() + ic.getWidth() * (float) i / 52.0f;
            const float py = ic.getCentreY() - wb.read (index, (float) i / 52.0f) * ic.getHeight() * 0.5f;
            if (i == 0) w.startNewSubPath (px, py); else w.lineTo (px, py);
        }
        g.setColour (ui::lime);
        g.strokePath (w, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        textArea = textArea.withTrimmedLeft (31.0f);
    }

    const juce::String text = textFor ? textFor (index) : (juce::isPositiveAndBelow (index, names.size()) ? names[index] : juce::String());
    g.setColour (hover == 1 ? ui::lime : ui::light);
    g.setFont (ui::font (10.5f, true));
    g.drawText (text, textArea.toNearestInt(), icon ? juce::Justification::centredLeft : juce::Justification::centred);
}

ParamStepSelector::ParamStepSelector (juce::RangedAudioParameter& p, juce::StringArray itemNames, int arrowWidth, bool waveIcon)
    : StepSelector (std::move (itemNames), arrowWidth, waveIcon),
      attachment (p, [this] (float v) { setIndex ((int) std::lround (v)); })
{
    onPick = [this] (int i) { attachment.setValueAsCompleteGesture ((float) i); };
    attachment.sendInitialUpdate();
}

//==============================================================================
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
    auto b = getLocalBounds().toFloat().reduced (1.0f);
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
    paintPressed (g, juce::Rectangle<float> (b.getX() + w * juce::jlimit (-0.1f, (float) n - 0.9f, pos), b.getY(), w, b.getHeight()).reduced (2.0f),
                  true, 0.5f);
    g.setFont (ui::font (11.0f, true));
    for (int i = 0; i < names.size(); ++i)
    {
        const auto seg = juce::Rectangle<float> (b.getX() + w * (float) i, b.getY(), w, b.getHeight()).reduced (2.0f);
        const float lit = juce::jlimit (0.0f, 1.0f, 1.0f - std::abs ((float) i - pos));   // lime as the box arrives, grey as it leaves
        const juce::Colour rest = i == hover ? ui::light : ui::dim;
        g.setColour (rest.interpolatedWith (ui::lime, lit));
        g.drawText (names[i], seg.toNearestInt(), juce::Justification::centred);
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
            0xffc98a55 };   // FREQ SHIFT  rust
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
    const auto area = b.withTrimmedLeft (18.0f).withTrimmedRight (hover ? 10.0f : 0.0f).withTrimmedBottom (2.0f);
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
        "echoes, synced", "stereo + haas", "space", "hard limit", "sweep", "jet", "lo-fi", "punch / tail", "detuned metal" };
    // knob rows per module (index 13 = COMP in OTT mode). The MIX-type knob (last, if any) sits alone on the right.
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
            { { "width", "haas", "haas_ms" }, {} },
            { { "rv_decay", "rv_size", "rv_damp", "rv_lowcut", "rv_pre", "rv_duck", "reverb" }, { { "ROOM", 3 }, { "TONE", 2 }, { "DUCK", 1 } } },
            { { "clip" }, {} },
            { { "ph_rate", "ph_depth", "ph_fb", "ph_mix" }, { { "SWEEP", 2 }, { "FEEDBACK", 1 } } },
            { { "fl_rate", "fl_depth", "fl_fb", "fl_mix" }, { { "SWEEP", 2 }, { "FEEDBACK", 1 } } },
            { { "bc_bits", "bc_rate", "bc_mix" }, {} },
            { { "tr_attack", "tr_sustain" }, {} },
            { { "fs_hz", "fs_mix" }, {} },
            { { "ott_depth", "ott_time", "ott_up", "ott_down", "ott_low", "ott_mid", "ott_high", "ott_out" },
              { { "AMOUNT", 2 }, { "UP / DOWN", 2 }, { "BANDS", 3 } } } };
        return rows;
    }
    inline bool isMixId (const juce::String& id) { return id.endsWith ("_mix") || id == "reverb" || id == "ott_out"; }
}

//---------------------------------------------------------------- "+" tiles
juce::Rectangle<float> FxAddMenu::tile (int i) const
{
    // 13 small tiles: 7 on top, 6 below (that row nudged half a tile in, like bricks), the whole grid centred
    constexpr int perRow = 7;
    const float tw = 80.0f, th = 64.0f, gap = 7.0f, top = 30.0f, bottom = 10.0f;
    // grouped by job, left to right: tone + dynamics, dirt, FREQ SHIFT | modulation, space
    static const int order[DonkBassProcessor::kNumFx] = { 0, 1, 11, 7, 2, 10, 12,     // EQ COMP TRANSIENT BRICKWALL DRIVE BITCRUSH FREQ SHIFT
                                                         3, 8, 9, 4, 6, 5 };         // CHORUS PHASER FLANGER DELAY REVERB WIDTH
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
        const float dd = itemPos (it).getDistanceFrom (m);
        if (dd <= bestDist) { bestDist = dd; best = it; }
    }
    if (best != None) return best;
    bestDist = 9.0f;
    for (Item it : { CurveA, CurveD, CurveR })
    {
        const float dd = itemPos (it).getDistanceFrom (m);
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
    g.setColour (ui::panel);
    g.fillRoundedRectangle (w, 3.0f);
    g.setColour (ui::charcoal);
    g.drawRoundedRectangle (w.reduced (0.5f), 3.0f, 1.2f);
    g.setColour (juce::Colour (0x22ffffff));
    g.drawHorizontalLine ((int) w.getBottom() - 1, w.getX() + 3, w.getRight() - 3);

    const auto p = plot();
    for (int i = 1; i < donk::kEnvCols; ++i)                  // square cells: 16 x 8
    {
        g.setColour (ui::grid.withAlpha ((i % 4 == 0) ? 1.0f : 0.6f));
        g.drawVerticalLine ((int) std::round (p.getX() + p.getWidth() * (float) i / (float) donk::kEnvCols), p.getY(), p.getBottom());
    }
    for (int j = 1; j < donk::kEnvRows; ++j)                  // 6 dB per row
    {
        g.setColour (ui::grid.withAlpha (j == donk::kEnvRows / 2 ? 1.0f : 0.6f));
        g.drawHorizontalLine ((int) std::round (p.getY() + p.getHeight() * (float) j / (float) donk::kEnvRows), p.getX(), p.getRight());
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

    juce::Path fill (env);
    fill.lineTo (Rn.x, p.getBottom());
    fill.closeSubPath();
    g.setColour (ui::lime.withAlpha (0.10f));
    g.fillPath (fill);
    g.setColour (ui::lime.withAlpha (0.05f));
    for (int k = 3; k >= 1; --k)
        g.strokePath (env, juce::PathStrokeType (2.0f + (float) k * 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (ui::lime);
    g.strokePath (env, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const Item active = drag != None ? drag : hover;
    for (Item it : { CurveA, CurveD, CurveR })                // curve rings
    {
        const auto c = itemPos (it);
        const bool on = it == active;
        if (on) { g.setColour (ui::lime.withAlpha (0.25f)); g.fillEllipse (c.x - 7.0f, c.y - 7.0f, 14.0f, 14.0f); }
        g.setColour (ui::charcoal);
        g.fillEllipse (c.x - 3.5f, c.y - 3.5f, 7.0f, 7.0f);
        g.setColour (on ? ui::lime : ui::dim);
        g.drawEllipse (c.x - 3.5f, c.y - 3.5f, 7.0f, 7.0f, 1.3f);
    }
    for (Item it : { NodeA, NodeD, NodeR })                   // points
    {
        const auto c = itemPos (it);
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


//==============================================================================
void PlayPad::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    if (playing >= 0) paintPressed (g, b, true, 1.0f);
    else              paintRaised (g, b, hover);
    if (b.getWidth() > b.getHeight() * 1.6f)                  // toolbar button:  PLAY  C4
    {
        g.setFont (ui::font (11.5f, true));
        g.setColour (playing >= 0 || hover ? ui::lime : ui::light);
        g.drawText ("PLAY", b.withTrimmedRight (b.getWidth() * 0.42f).toNearestInt(), juce::Justification::centredRight);
        g.setFont (ui::font (10.0f, true));
        g.setColour (ui::dim);
        g.drawText (juce::MidiMessage::getMidiNoteName (note, true, true, 5),
                    b.withTrimmedLeft (b.getWidth() * 0.62f).toNearestInt(), juce::Justification::centredLeft);
        return;
    }
    g.setFont (ui::font (11.0f, true));
    g.setColour (playing >= 0 || hover ? ui::lime : ui::light);
    g.drawText ("PLAY", b.withTrimmedBottom (b.getHeight() * 0.45f).toNearestInt(), juce::Justification::centredBottom);
    g.setFont (ui::font (9.0f, true));
    g.setColour (ui::dim);
    g.drawText (juce::MidiMessage::getMidiNoteName (note, true, true, 5),             // FL Studio octave numbers
                b.withTrimmedTop (b.getHeight() * 0.58f).toNearestInt(), juce::Justification::centredTop);
}

void PlayPad::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    playing = note;
    proc.uiNoteOn.store (note);
    repaint();
}

void PlayPad::mouseUp (const juce::MouseEvent&)
{
    if (playing >= 0) proc.uiNoteOff.store (playing);
    playing = -1;
    repaint();
}

//==============================================================================
// The clip icon: a rounded box with a lime border and a decaying lime wave. cycles = how many waves fit in.
void ExportButton::drawClip (juce::Graphics& g, juce::Rectangle<float> clip, int cycles, float stroke)
{
    const float r = juce::jmin (4.0f, clip.getHeight() * 0.18f);
    g.setColour (ui::panel.withAlpha (0.85f));
    g.fillRoundedRectangle (clip, r);
    g.setColour (ui::lime.withAlpha (0.18f));
    g.fillRoundedRectangle (clip, r);
    g.setColour (ui::lime.withAlpha (0.7f));
    g.drawRoundedRectangle (clip.reduced (stroke * 0.4f), r, juce::jmax (1.0f, stroke * 0.8f));
    juce::Path wave;
    const int n = 12 * cycles;
    const float amp = clip.getHeight() * 0.34f;
    for (int i = 0; i <= n; ++i)
    {
        const float t = (float) i / (float) n;
        const float x = clip.getX() + clip.getHeight() * 0.12f + t * (clip.getWidth() - clip.getHeight() * 0.24f);
        const float y = clip.getCentreY() - std::sin (t * (float) cycles * juce::MathConstants<float>::twoPi) * amp * (1.0f - t);
        if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
    }
    g.setColour (ui::lime);
    g.strokePath (wave, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void ExportButton::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    const bool held = pressed || dragging;
    if (held) paintPressed (g, b, true, 0.6f);
    else      paintRaised (g, b, hover);
    const bool lit = held || hover || (blink > 0 && (blink / 3) % 2 == 0);
    const juce::Colour red (0xffff3b30);
    const float dy = held ? 1.0f : 0.0f;                                  // pushed in: the content sits 1 px lower
    if (held)    // holding it: a little audio clip, like the sample you're dragging into the playlist
        drawClip (g, juce::Rectangle<float> (b.getX() + 5.0f, b.getCentreY() - 6.0f + dy, 14.0f, 12.0f), 4, 1.3f);
    else
    {   // a small open hand: you can grab this
        const float hx = b.getX() + 8.0f, hy = b.getCentreY() - 7.0f;
        juce::Path hand;
        for (int f = 0; f < 4; ++f)                                       // fingers
            hand.addRoundedRectangle (hx + 2.2f * (float) f + 1.0f, hy + (f == 0 || f == 3 ? 2.0f : 0.0f), 1.9f, 8.0f, 0.9f);
        hand.addRoundedRectangle (hx + 0.6f, hy + 6.0f, 9.6f, 7.8f, 3.2f);  // palm, rounder at the bottom
        juce::Path thumb;                                                 // short, angled up and out from the palm's lower left
        thumb.addRoundedRectangle (-1.0f, -5.0f, 2.1f, 5.6f, 1.0f);
        thumb.applyTransform (juce::AffineTransform::rotation (-0.6f).translated (hx + 2.0f, hy + 11.0f));
        hand.addPath (thumb);
        g.setColour (lit ? ui::light : ui::dim);
        g.fillPath (hand);
    }
    {   // the red light, small, top right
        const float lx = b.getRight() - 7.0f, ly = b.getY() + 7.0f;
        if (lit) { g.setColour (red.withAlpha (0.3f)); g.fillEllipse (lx - 4.5f, ly - 4.5f, 9.0f, 9.0f); }
        g.setColour (lit ? red : red.darker (1.6f));
        g.fillEllipse (lx - 2.5f, ly - 2.5f, 5.0f, 5.0f);
    }
    g.setFont (ui::font (11.0f, true));
    g.setColour (lit ? ui::light : ui::dim);
    g.drawFittedText ("DRAG.wav", b.withTrimmedLeft (16.0f).withTrimmedRight (6.0f).translated (0.0f, dy).toNearestInt(),
                      juce::Justification::centred, 1, 0.85f);          // shrinks a touch rather than cut off
}

void ExportButton::mouseDown (const juce::MouseEvent& e)
{
    started = false;
    if (e.mods.isPopupMenu()) { exportMenu(); return; }
    pressed = true;                                                       // pushed in + the clip icon while held
    repaint();
}

void ExportButton::mouseDrag (const juce::MouseEvent& e)
{
    if (started || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 6) return;
    started = true;
    dragging = true;
    repaint();
    const auto f = proc.renderDonkWav();                              // C5, one beat at the song tempo, as you hear it
    if (f.existsAsFile())
    {
        juce::Component::SafePointer<ExportButton> safe (this);
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this,
            [safe] { if (safe != nullptr) { safe->dragging = safe->pressed = false; safe->blink = 18; safe->startTimerHz (30); safe->repaint(); } });
    }
}

void ExportButton::timerCallback()
{
    if (--blink <= 0) { blink = 0; stopTimer(); }
    repaint();
}

void ExportButton::exportMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "EXPORT WAV... (C5, one beat)");
    m.addItem (2, "OPEN RENDERS FOLDER");
    juce::Component::SafePointer<ExportButton> safe (this);
    m.setLookAndFeel (&getLookAndFeel());                     // menus are their own windows: hand them the plugin's look
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
    {
        if (safe == nullptr) return;
        if (r == 2) DonkBassProcessor::renderFolder().startAsProcess();
        if (r != 1) return;
        const auto name = juce::File::createLegalFileName (safe->proc.currentPresetName) + " C5.wav";
        safe->chooser = std::make_unique<juce::FileChooser> ("Export donk", DonkBassProcessor::renderFolder().getChildFile (name), "*.wav");
        safe->chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                    | juce::FileBrowserComponent::warnAboutOverwriting,
                                    [safe] (const juce::FileChooser& fc)
                                    {
                                        if (safe == nullptr) return;
                                        auto f = fc.getResult();
                                        if (f == juce::File()) return;
                                        if (! f.hasFileExtension ("wav")) f = f.withFileExtension ("wav");
                                        if (safe->proc.renderDonkWav (f).existsAsFile()) { safe->blink = 18; safe->startTimerHz (30); }
                                    });
    });
}

void PlayPad::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (playing >= 0 || w.deltaY == 0.0f) return;
    note = juce::jlimit (24, 96, note + (w.deltaY > 0.0f ? 1 : -1));
    repaint();
}

//==============================================================================
void DonkItButton::paint (juce::Graphics& g)
{
    if (allLocked) g.beginTransparencyLayer (0.35f);                        // everything locked: greyed out
    const float a = buttonFx ? anim : 0.0f;
    auto b = getLocalBounds().toFloat().reduced (6.0f, 4.0f);
    // charged by the DEEP FRYER: a faint lime edge glow, pulsing with the fryer (nothing when it's all locked)
    const float fryV = (! allLocked && getCharge) ? juce::jlimit (0.0f, 1.0f, getCharge()) : 0.0f;
    const float charge = fryV * fryV * fryerPulse();
    if (charge > 0.002f)
        for (int k = 1; k <= 3; ++k)
        {
            g.setColour (ui::lime.withAlpha (0.07f * charge / (float) k));
            g.drawRoundedRectangle (b.expanded ((float) k * 1.3f), 5.0f + (float) k, 1.6f);
        }
    if (a > 0.0f)                                                           // shock rings flying out
    {
        for (int k = 0; k < 3; ++k)
        {
            const float t = juce::jlimit (0.0f, 1.0f, (1.0f - a) * 1.6f - (float) k * 0.22f);
            if (t <= 0.0f || t >= 1.0f) continue;
            g.setColour (ui::lime.withAlpha ((1.0f - t) * 0.55f));
            g.drawRoundedRectangle (b.expanded (t * 6.0f, t * 4.0f), 6.0f, 2.0f * (1.0f - t) + 0.5f);
        }
    }
    // squash & stretch: pressed = squashed flat and a bit wider; released = springs past full height and wobbles out
    float sx = 1.0f, sy = 1.0f;
    if (down) { sx = 1.04f; sy = 0.86f; }
    else if (a > 0.0f)
    {
        const float el = (1.0f - a) * 0.7f;                                 // seconds since release
        const float sp = std::exp (-el * 7.0f) * std::cos (el * 30.0f);
        sy = 1.0f - 0.14f * sp;
        sx = 1.0f + 0.04f * sp;
    }
    {   // the button itself (its own saved state ends here, BEFORE the dim layer closes)
    juce::Graphics::ScopedSaveState squash (g);
    g.addTransform (juce::AffineTransform::scale (sx, sy, b.getCentreX(), b.getCentreY()));
    if (down || a > 0.6f) paintPressed (g, b, true, 1.0f);
    else                  paintRaised (g, b, hover);
    if (a > 0.0f)                                                           // lime flash inside
    {
        g.setColour (ui::lime.interpolatedWith (juce::Colour (0xffffe060), 0.6f * fryV).withAlpha (0.35f * a * a));   // hotter when charged
        g.fillRoundedRectangle (b.reduced (2.0f), 4.0f);
    }
    {   // radiation symbol behind the text: faint and dark, a little lime on hover; spins a quarter turn on click
        float ang = restAngle;
        if (a > 0.0f)
        {
            const float t = juce::jlimit (0.0f, 1.0f, (1.0f - a) / 0.5f);
            ang = spinFrom + spinDir * juce::MathConstants<float>::halfPi * (1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t));
        }
        const auto cc = b.getCentre();
        const float R = juce::jmin (b.getHeight() * 0.46f, 20.0f);
        juce::Path tre;
        for (int k = 0; k < 3; ++k)
        {
            const float c0 = juce::MathConstants<float>::pi + (float) k * juce::MathConstants<float>::twoPi / 3.0f;
            tre.addPieSegment (cc.x - R, cc.y - R, 2.0f * R, 2.0f * R, c0 - juce::MathConstants<float>::pi / 6.0f,
                               c0 + juce::MathConstants<float>::pi / 6.0f, 0.32f);
        }
        tre.addEllipse (cc.x - R * 0.2f, cc.y - R * 0.2f, R * 0.4f, R * 0.4f);
        tre.applyTransform (juce::AffineTransform::rotation (ang, cc.x, cc.y));
        const float lit = (hover || down) ? 1.0f : 0.0f;
        g.setColour (juce::Colour (0xff353e43).withAlpha (0.55f).interpolatedWith (ui::lime.withAlpha (0.28f),
                     juce::jmin (1.0f, 0.6f * lit + 0.4f * a + 0.35f * charge)));
        g.fillPath (tre);
    }
    g.setFont (ui::font (21.0f, true));
    g.setColour (ui::charcoal.withAlpha (0.9f));
    g.drawText ("NEW DONK", b.translated (1.0f, 2.0f).toNearestInt(), juce::Justification::centred);
    g.setColour (hover || a > 0.0f || down ? ui::lime : ui::light);
    g.drawText ("NEW DONK", b.toNearestInt(), juce::Justification::centred);
    }
    if (allLocked)
    {
        g.endTransparencyLayer();
        // everything locked: a crooked strip of masking tape across it, "OUT OF ORDER" in marker
        const auto c = getLocalBounds().toFloat().getCentre();
        const float w = (float) getWidth() * 0.86f, h = 22.0f;
        juce::Path tape;                                                  // torn ends: a few zig-zags
        tape.startNewSubPath (-w * 0.5f, -h * 0.5f);
        tape.lineTo (w * 0.5f, -h * 0.5f + 1.0f);
        const float zr[5] = { 3.0f, -2.0f, 4.0f, -1.0f, 2.5f };
        for (int i = 1; i <= 5; ++i) tape.lineTo (w * 0.5f + zr[i - 1], -h * 0.5f + h * (float) i / 5.0f);
        tape.lineTo (-w * 0.5f, h * 0.5f - 1.0f);
        for (int i = 4; i >= 0; --i) tape.lineTo (-w * 0.5f - zr[i] * 0.8f, -h * 0.5f + h * (float) i / 5.0f);
        tape.closeSubPath();
        const auto tf = juce::AffineTransform::rotation (-0.07f).translated (c.x, c.y);
        tape.applyTransform (tf);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillPath (tape, juce::AffineTransform::translation (0.0f, 2.0f));
        g.setColour (juce::Colour (0xffe6dcbd));
        g.fillPath (tape);
        juce::Graphics::ScopedSaveState keep (g);
        g.addTransform (tf);
        g.setColour (juce::Colour (0x22000000));                          // a few creases
        for (float x : { -0.28f, 0.05f, 0.31f })
            g.drawLine (w * x, -h * 0.5f, w * x + 3.0f, h * 0.5f, 1.0f);
        g.setColour (juce::Colour (0xff1b1f21));
        g.setFont (ui::font (16.0f, true).italicised());
        g.drawText ("OUT OF ORDER", juce::Rectangle<float> (-w * 0.5f, -h * 0.5f, w, h).toNearestInt(), juce::Justification::centred);
    }
}

void DonkItButton::mouseDown (const juce::MouseEvent&)
{
    down = true;
    repaint();
}

void DonkItButton::mouseUp (const juce::MouseEvent& e)
{
    down = false;
    if (! allLocked && getLocalBounds().contains (e.getPosition()))
    {
        if (onClick) onClick();
        play();
    }
    repaint();
}

void DonkItButton::timerCallback()
{
    if (! isShowing()) return;                                            // window closed / minimised / other page: no work
    const float dt = fast ? 1.0f / 60.0f : 1.0f / 15.0f;
    if (! allLocked)                                                      // slow drift: ~1 turn a minute, the way it last spun
    {
        const float drift = spinDir * juce::MathConstants<float>::twoPi / 60.0f * dt;
        restAngle += drift; spinFrom += drift;
        if (std::abs (restAngle) > 1000.0f) { const float w = std::fmod (restAngle, juce::MathConstants<float>::twoPi); spinFrom += w - restAngle; restAngle = w; }
    }
    if (fast)
    {
        anim = juce::jmax (0.0f, anim - dt / 0.7f);
        if (onAnim) onAnim (anim);
        if (anim <= 0.0f) { fast = false; startTimerHz (15); }
    }
    if (! allLocked || fast) repaint();
}

//==============================================================================
void MeterView::timerCallback()
{
    if (! isShowing()) return;                                            // window closed / minimised / other page: no work
    bool changed = false;
    for (int ch = 0; ch < 2; ++ch)
    {
        const float pk = (ch == 0 ? proc.meterL : proc.meterR).exchange (0.0f);
        const float ns = juce::jmax (pk, shown[ch] * 0.82f);
        if (pk >= hold[ch]) { hold[ch] = pk; holdTime[ch] = 30; }
        else if (--holdTime[ch] <= 0) hold[ch] *= 0.9f;
        if (std::abs (ns - shown[ch]) > 1.0e-4f || hold[ch] > 1.0e-4f) changed = true;
        shown[ch] = ns;
    }
    // Geiger tick: random clicks, more often the louder it is
    const float level = juce::jmax (shown[0], shown[1]);
    if (tick > 0.0f) { tick = juce::jmax (0.0f, tick - 0.34f); changed = true; }
    if (level > 0.003f && rng.nextFloat() < juce::jmin (0.9f, 0.08f + level * 0.9f)) { tick = 1.0f; changed = true; }
    if (changed) repaint();
}

void MeterView::paint (juce::Graphics& g)
{
    // a dosimeter: dark green LCD, Geiger tick LED (left), segmented L / R bars, a small uSv/h label (right)
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff0d1709));
    g.fillRoundedRectangle (b, 2.0f);
    const auto led = juce::Rectangle<float> (b.getX() + 5.0f, b.getCentreY() - 2.5f, 5.0f, 5.0f);   // well inside the LCD
    g.setColour (juce::Colour (0xff2a3a14));
    g.fillEllipse (led);
    if (tick > 0.0f)
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path lcd;
        lcd.addRoundedRectangle (b.reduced (1.0f), 2.0f);
        g.reduceClipRegion (lcd);                                       // the glow never leaves the LCD
        g.setColour (ui::lime.withAlpha (0.35f * tick));
        g.fillEllipse (led.expanded (1.5f));
        g.setColour (ui::lime.withAlpha (tick));
        g.fillEllipse (led);
    }
    const auto bars = juce::Rectangle<float> (b.getX() + 14.0f, b.getY() + 3.0f, b.getWidth() - 14.0f - 24.0f, b.getHeight() - 6.0f);
    auto toX = [&] (float lin)
    {
        const float db = juce::Decibels::gainToDecibels (lin, -48.0f);
        return bars.getX() + bars.getWidth() * juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
    };
    const float h = (bars.getHeight() - 2.0f) * 0.5f;
    for (int ch = 0; ch < 2; ++ch)                           // L on top, R below, -48..0 dB, LCD segments
    {
        const auto row = juce::Rectangle<float> (bars.getX(), bars.getY() + (float) ch * (h + 2.0f), bars.getWidth(), h);
        const float lit = toX (shown[ch]);
        for (float x = row.getX(); x < row.getRight() - 1.0f; x += 3.0f)
        {
            const bool on = x < lit;
            const bool hot = x > row.getX() + row.getWidth() * 0.88f;
            g.setColour (on ? (hot ? juce::Colour (0xffffd23a) : ui::lime) : juce::Colour (0xff1d2a12));
            g.fillRect (x, row.getY(), 2.0f, row.getHeight());
        }
        const bool over = hold[ch] > 0.966f;                     // hit the -0.3 dB ceiling
        g.setColour (over ? juce::Colours::white : ui::lime.withAlpha (0.8f));
        g.fillRect (toX (hold[ch]) - 1.0f, row.getY(), 1.5f, row.getHeight());
    }
    g.setColour (ui::lime.withAlpha (0.55f));
    g.setFont (ui::font (8.0f, false));
    g.drawText (juce::String (juce::CharPointer_UTF8 ("\xc2\xb5Sv/h")), juce::Rectangle<float> (b.getRight() - 24.0f, b.getY(), 22.0f, b.getHeight()),
                juce::Justification::centred);
    g.setColour (ui::charcoal);
    g.drawRoundedRectangle (b.reduced (0.5f), 2.0f, 1.0f);
}

//==============================================================================
ScopeView::ScopeView (DonkBassProcessor& p) : proc (p)
{
    for (int i = 0; i < kN; ++i) window[i] = 0.5f - 0.5f * std::cos (donk::kTwoPi * (float) i / (float) (kN - 1));
    setTooltip ("LIVE VIEW: watch your donk misbehave.");
}

void ScopeView::timerCallback()
{
    if (! isShowing()) return;                                            // window closed / minimised / other page: no work
    const int w = proc.scopeWrite.load (std::memory_order_acquire);
    constexpr int S = DonkBassProcessor::kScopeSize;
    float energy = 0.0f;
    for (int i = 0; i < S; ++i)                                   // oldest .. newest
    {
        buf[i] = proc.scope[(w + i) & (S - 1)];
        energy += buf[i] * buf[i];
    }
    const float hz = proc.scopeHz.load (std::memory_order_relaxed);
    const double sr = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 48000.0;
    const bool nowLive = energy > 1.0e-7f;

    // waveform: 4 cycles of the key, started on a rising zero crossing so it stands still. Silent: the last line fades.
    if (! nowLive) waveAlpha = juce::jmax (0.0f, waveAlpha - 1.0f / (30.0f * 0.4f));
    if (waveAlpha <= 0.0f) wave.clear();
    if (nowLive)
    {
        waveAlpha = 1.0f;
        wave.clear();
        const int len = juce::jlimit (64, 2048, hz > 0.0f ? (int) (sr / hz * 4.0) : 1024);
        int start = S - len - 1;
        const int searchFrom = start;
        for (int i = searchFrom; i > juce::jmax (1, searchFrom - len); --i)
            if (buf[i - 1] < 0.0f && buf[i] >= 0.0f) { start = i; break; }
        const auto r = waveArea();                                    // between the WAVE label and the divider
        float pk = 0.05f;
        for (int i = 0; i < len; ++i) pk = juce::jmax (pk, std::abs (buf[start + i]));
        for (int i = 0; i < len; ++i)
        {
            const float x = r.getX() + r.getWidth() * (float) i / (float) (len - 1);
            const float y = r.getCentreY() - buf[start + i] / pk * r.getHeight() * 0.45f;
            if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
        }
    }

    // spectrum: in-place radix-2 FFT of the newest kN samples (Hann window), then the loudest bin per log band
    for (int i = 0; i < kN; ++i) { re[i] = nowLive ? buf[S - kN + i] * window[i] : 0.0f; im[i] = 0.0f; }
    if (nowLive)
    {
        for (int i = 1, j = 0; i < kN; ++i)                            // bit reversal
        {
            int bit = kN >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); }
        }
        for (int len = 2; len <= kN; len <<= 1)
        {
            const float ang = -donk::kTwoPi / (float) len;
            const float wr = std::cos (ang), wi = std::sin (ang);
            for (int i = 0; i < kN; i += len)
            {
                float cr = 1.0f, ci = 0.0f;
                for (int k = 0; k < len / 2; ++k)
                {
                    const int a0 = i + k, a1 = a0 + len / 2;
                    const float tr = re[a1] * cr - im[a1] * ci, ti = re[a1] * ci + im[a1] * cr;
                    re[a1] = re[a0] - tr; im[a1] = im[a0] - ti;
                    re[a0] += tr;         im[a0] += ti;
                    const float nr = cr * wr - ci * wi;
                    ci = cr * wi + ci * wr; cr = nr;
                }
            }
        }
    }
    const float norm = 4.0f / (float) kN;                              // Hann: a full-scale sine reads ~0 dB
    const float binHz = (float) sr / (float) kN;
    for (int k = 0; k < kBands; ++k)
    {
        float v = 0.0f;
        if (nowLive)
        {
            const float f0 = 30.0f * std::pow (20000.0f / 30.0f, (float) k / (float) kBands);       // 30 Hz .. 20 kHz
            const float f1 = 30.0f * std::pow (20000.0f / 30.0f, (float) (k + 1) / (float) kBands);
            const int b0 = juce::jlimit (1, kN / 2 - 1, (int) std::floor (f0 / binHz));
            const int b1 = juce::jlimit (b0, kN / 2 - 1, (int) std::ceil (f1 / binHz));
            float mag = 0.0f;
            for (int bin = b0; bin <= b1; ++bin) mag = juce::jmax (mag, std::sqrt (re[bin] * re[bin] + im[bin] * im[bin]));
            const float tilt = 3.0f * std::log2 (std::sqrt (f0 * f1) / 1000.0f);   // +3 dB / octave, so the top end is readable
            const float db = juce::Decibels::gainToDecibels (mag * norm, -90.0f) + tilt;
            v = juce::jlimit (0.0f, 1.0f, (db + 66.0f) / 66.0f);
        }
        bands[k] = v > bands[k] ? v : bands[k] * 0.78f + v * 0.22f;
        if (bands[k] < 0.004f) bands[k] = 0.0f;                     // no leftovers: tiny values are zero
        if (bands[k] >= peaks[k]) { peaks[k] = bands[k]; peakHold[k] = 12.0f; }   // caps hang ~0.4 s, then fall
        else if (peakHold[k] > 0.0f) peakHold[k] -= 1.0f;
        else peaks[k] = juce::jmax (bands[k], peaks[k] - 0.025f);
        if (peaks[k] < 0.012f) peaks[k] = 0.0f;
    }
    bool moving = waveAlpha > 0.0f;
    for (int k = 0; k < kBands; ++k) moving = moving || peaks[k] > 0.0f || bands[k] > 0.0f;
    if (! nowLive)
    {
        if (moving || live) repaint();                               // keeps drawing until everything has gone, then one empty frame
        live = moving;
        return;
    }
    if (nowLive || live) repaint();
    live = nowLive;
}

void ScopeView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (ui::panel);
    g.fillRoundedRectangle (b, 3.0f);
    g.setColour (ui::charcoal);
    g.drawRoundedRectangle (b.reduced (0.5f), 3.0f, 1.2f);

    const float mid = b.getHeight() * 0.5f;
    g.setColour (ui::grid);
    g.drawHorizontalLine ((int) mid, b.getX() + 4.0f, b.getRight() - 4.0f);
    g.setFont (ui::font (8.5f, true));
    g.setColour (ui::dim.withAlpha (0.8f));
    g.drawText ("WAVE", (int) b.getX() + 8, 4, 60, 10, juce::Justification::centredLeft);
    g.drawText ("SPECTRUM", (int) b.getX() + 8, (int) mid + 4, 80, 10, juce::Justification::centredLeft);

    if (! wave.isEmpty() && waveAlpha > 0.0f)
    {
        g.setColour (ui::lime.withAlpha (0.08f * waveAlpha));
        g.strokePath (wave, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (ui::lime.withAlpha (waveAlpha));
        g.strokePath (wave, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const auto area = juce::Rectangle<float> (b.getX() + 8.0f, mid + 16.0f, b.getWidth() - 16.0f, b.getHeight() - mid - 22.0f);
    const float bw = area.getWidth() / (float) kBands;
    const juce::ColourGradient fill (ui::lime, 0.0f, area.getY(), ui::lime.withAlpha (0.3f), 0.0f, area.getBottom(), false);
    for (int k = 0; k < kBands; ++k)
    {
        const float x = area.getX() + (float) k * bw + 1.0f, w = bw - 2.0f;
        const float h = area.getHeight() * bands[k];
        if (h > 0.5f)
        {
            g.setGradientFill (fill);
            g.fillRect (juce::Rectangle<float> (x, area.getBottom() - h, w, h));
        }
        if (peaks[k] > 0.01f)                                         // peak cap
        {
            g.setColour (ui::lime.withAlpha (0.9f));
            g.fillRect (juce::Rectangle<float> (x, area.getBottom() - area.getHeight() * peaks[k] - 1.5f, w, 1.5f));
        }
    }
}

//==============================================================================
namespace
{
    // BASE is the carrier (what you hear). MOD 1 bends BASE, MOD 2 bends MOD 1, MOD 3 (CLICK) goes where you route it.
    const char* const kTabTop[donk::kOps]    = { "OP BASE", "MOD 1", "MOD 2", "MOD 3" };
    const char* const kTabBottom[donk::kOps] = { "CARRIER", "BODY", "TONE", "CLICK" };
    const char* const kOpLong[donk::kOps]    = { "BASE", "BODY", "TONE", "CLICK" };
    constexpr int kChainX = 46, kChainEnd = 620;               // FX chain strip: power switch, modules, then +, then OUT
    inline int chainStep (int n) { return juce::jmin (84, (kChainEnd - kChainX) / juce::jmax (1, n)); }
    const char* const kCompModes[2] = { "NORMAL", "OTT" };
    const char* const kLfoDivs[9]   = { "1/1", "1/2", "1/4", "1/8", "1/16", "1/4T", "1/8T", "1/4.", "1/8." };
    const char* const kFsModes[3]   = { "SHIFT UP", "SHIFT DOWN", "RING" };
    const char* const kNewDonkTip = "NEW DONK: roll the dice. donk guaranteed.";

    juce::String baseInterval (float r)                       // what a BASE ratio does to the pitch
    {
        if (std::abs (r - 0.5f) < 0.01f) return "1 octave down";
        const int n = juce::roundToInt (r);
        if (std::abs (r - (float) n) > 0.01f) return "off-key (metallic)";
        switch (n)
        {
            case 1: return "the key you play";
            case 2: return "+1 octave";
            case 3: return "+1 octave + 5th";
            case 4: return "+2 octaves";
            case 5: return "+2 oct + major 3rd";
            case 6: return "+2 oct + 5th";
            case 7: return "+2 oct + minor 7th";
            case 8: return "+3 octaves";
            default: return "harmonic " + juce::String (n);
        }
    }
    bool baseInTune (float r) { return std::abs (r - 0.5f) < 0.01f || std::abs (r - (float) juce::roundToInt (r)) < 0.01f; }

    juce::String modCharacter (float m, float c)              // what a modulator ratio sounds like against its target
    {
        const float r = m / c;
        for (int q = 1; q <= 4; ++q)
        {
            const float pq = r * (float) q;
            const int p = juce::roundToInt (pq);
            if (p >= 1 && std::abs (pq - (float) p) < 0.02f * (float) q)
            {
                if (q > 1) return "thick, a lower pitch appears";
                if (p == 1) return "saw-like, all harmonics";
                if (p == 2) return "hollow, odd harmonics (the classic donk)";
                if (p == 3) return "nasal, every 3rd harmonic gone";
                return "bright, spread-out harmonics";
            }
        }
        return "metallic / bell";
    }
    bool modInTune (float m, float c) { return ! modCharacter (m, c).startsWith ("metallic"); }
}

DonkBassEditor::DonkBassEditor (DonkBassProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      presetSelector (juce::StringArray(), 22, false)
{
    setLookAndFeel (&laf);

    // ================= always visible: toolbar
    // presets: files in AppData\Roaming\Donk\Donk Bass\Presets, subfolders = sections in the list
    presetSelector.textFor = [this] (int) { return proc.currentPresetName; };
    presetSelector.buildMenu = [this]
    {
        refreshPresets();
        juce::PopupMenu m;
        const auto root = DonkBassProcessor::presetFolder();
        // FACTORY and USER open as sub-menus; every folder inside Presets is its own sub-menu (folders nest).
        // The folders on the way to the current preset light their LED.
        const auto factoryDir = root.getChildFile ("Factory");
        std::function<juce::PopupMenu (const juce::File&, bool&)> folderMenu = [&] (const juce::File& dir, bool& holdsCurrent)
        {
            juce::PopupMenu sub;
            juce::Array<juce::File> subDirs;
            for (auto& f : presetFileList)                                 // the folders directly inside dir that hold presets
            {
                if (! f.isAChildOf (dir) || f.getParentDirectory() == dir) continue;
                auto d = f.getParentDirectory();
                while (d.getParentDirectory() != dir) d = d.getParentDirectory();
                if (dir == root && d == factoryDir) continue;              // FACTORY is its own entry
                subDirs.addIfNotAlreadyThere (d);
            }
            std::sort (subDirs.begin(), subDirs.end(), [] (const juce::File& a, const juce::File& b)
                       { return a.getFileName().compareNatural (b.getFileName()) < 0; });
            for (auto& d : subDirs)
            {
                bool inside = false;
                auto child = folderMenu (d, inside);
                sub.addSubMenu (d.getFileName().toUpperCase(), child, true, nullptr, inside);
                holdsCurrent = holdsCurrent || inside;
            }
            for (int i = 0; i < presetFileList.size(); ++i)                 // then the presets in dir itself
            {
                const auto& f = presetFileList.getReference (i);
                if (f.getParentDirectory() != dir) continue;
                const bool cur = f == proc.currentPresetFile;
                holdsCurrent = holdsCurrent || cur;
                sub.addItem (i + 1, DonkBassProcessor::presetDisplayName (f), true, cur);
            }
            return sub;
        };
        bool inFactory = false, inUser = false;
        auto factoryMenu = folderMenu (factoryDir, inFactory);
        auto userMenu = folderMenu (root, inUser);
        if (factoryMenu.getNumItems() > 0) m.addSubMenu ("FACTORY", factoryMenu, true, nullptr, inFactory);
        if (userMenu.getNumItems() > 0)    m.addSubMenu ("USER", userMenu, true, nullptr, inUser);
        else                               m.addItem (-1, "USER: nothing yet, SAVE one", false, false);
        m.addSeparator();
        m.addItem (kMenuSave + 1, "SAVE PRESET...");
        const bool hasFile = proc.currentPresetFile.existsAsFile();
        m.addItem (kMenuRename + 1, "RENAME \"" + proc.currentPresetName + "\"...", hasFile);
        m.addItem (kMenuDelete + 1, "DELETE \"" + proc.currentPresetName + "\"...", hasFile);
        m.addItem (kMenuShow + 1, "SHOW IN FOLDER", hasFile);
        m.addItem (kMenuOpenFolder + 1, "OPEN PRESETS FOLDER");
        m.addItem (kMenuRestore + 1, "RESTORE FACTORY PRESETS", ! DonkBassProcessor::factoryPresets().empty());
        return m;
    };
    presetSelector.onPick = [this] (int i)
    {
        if (i == kMenuSave)       { savePresetDialog(); return; }
        if (i == kMenuOpenFolder) { DonkBassProcessor::presetFolder().startAsProcess(); return; }
        if (i == kMenuDelete)     { deletePresetDialog(); return; }
        if (i == kMenuRename)     { renamePresetDialog(); return; }
        if (i == kMenuShow)       { proc.currentPresetFile.revealToUser(); return; }
        if (i == kMenuRestore)    { proc.installFactoryPresets (true); refreshPresets(); return; }   // only the missing ones
        if (! juce::isPositiveAndBelow (i, presetFileList.size())) return;
        proc.loadPreset (presetFileList[i]);
        presetSelector.setIndex (i);
        presetSelector.repaint();
    };
    presetSelector.stepper = [this] (int, int delta)
    {   // wheel / arrows: only through the folder the current preset came from (FACTORY, USER or a sub-folder)
        refreshPresets();
        const auto cur = proc.currentPresetFile;
        juce::Array<int> scope;
        for (int i = 0; i < presetFileList.size(); ++i)
            if (! cur.existsAsFile() || presetFileList.getReference (i).getParentDirectory() == cur.getParentDirectory())
                scope.add (i);
        if (scope.isEmpty()) return -1;
        const int at = scope.indexOf (presetFileList.indexOf (cur));
        if (at < 0) return delta > 0 ? scope.getFirst() : scope.getLast();
        return scope[(at + delta + scope.size()) % scope.size()];
    };
    presetSelector.onRightClick = [this] { presetActionsMenu(); };
    presetSelector.setTooltip ("PRESETS: wheel to flip through. right-click: rename / bin it.");
    place (presetSelector, Always);
    refreshPresets();
    addButton ("SAVE", "SAVE: banger? keep it.",
               Always, [this] { savePresetDialog(); });

    abButtons[0] = &addButton ("A", "A / B: two donks enter, one leaves.", Always, [this] { proc.switchAB (0); updateABButtons(); });
    abButtons[1] = &addButton ("B", "A / B: two donks enter, one leaves.", Always, [this] { proc.switchAB (1); updateABButtons(); });
    abButtons[2] = &addButton ("A>B", "COPY: clone this donk to the other slot.", Always, [this] { proc.copyToOtherSlot(); });
    addButton ("UNDO", "UNDO: never happened. nobody saw.", Always, [this] { proc.undo.undo(); });
    addButton ("REDO", "REDO: ok, it happened.", Always, [this] { proc.undo.redo(); });
    const char* pageNames[kNumPages] = { "DONK BASS", "ADVANCED", "MORE", "FX" };
    const char* pageTips[kNumPages] = {
        "DONK BASS: fast donks, zero thinking. right-click: lock.",
        "ADVANCED: under the hood. right-click: lock.",
        "MORE: pitch, filter, noise, extra spice. right-click: lock.",
        "FX: + to add, drag to reorder. double-click: off / on. right-click: lock." };
    for (int i = 0; i < kNumPages; ++i)
    {
        pageTabs[i] = &addButton (pageNames[i], pageTips[i], Always, [this, i] { setPage (i); });
        pageTabs[i]->getProperties().set ("tab", true);                  // big page tab: larger text, lime text when active
    }
    addButton ("RESET", "RESET: back to square one. unlocks everything.",
               Always, [this]
               {
                   proc.applyPatch (-1); presetSelector.setIndex (-1); presetSelector.repaint();
                   proc.lockEasy = proc.lockAdv = proc.lockMore = proc.lockFx = false;   // a real fresh start: no locks
                   refreshLocks();
               });

    // ================= header: SUB.  PLAY sits in the toolbar
    {
        auto pad = std::make_unique<PlayPad> (proc);
        pad->setTooltip ("PLAY: hold for C5, no DAW needed. wheel: note.");
        place (*pad, Always);
        byId["play"] = pad.get();
        owned.push_back (std::move (pad));
        auto ex = std::make_unique<ExportButton> (proc);
        ex->setTooltip ("DRAG: straight into FL as a WAV. right-click: more.");
        place (*ex, Always);
        byId["export"] = ex.get();
        owned.push_back (std::move (ex));
    }
    addToggle ("sub_on", "SUB", "SUB: sine an octave down. rattles the tracksuit.", Always).getProperties().set ("icon", "sub");
    addBar ("sub_level", "LEVEL", "SUB LEVEL: how much floor shake.", Always);

    // ================= footer: size + hint + OUTPUT + meter
    {
        auto grip = std::make_unique<ZoomGrip> (*this);
        place (*grip, Always); byId["zoomgrip"] = grip.get(); owned.push_back (std::move (grip));
        menuAnchor.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (menuAnchor);
        logoLink.setTooltip ("UAMEE: more donks on YouTube. click.");
        if (const auto logo = loadAsset (BinaryData::uamee_logo_png, (size_t) BinaryData::uamee_logo_pngSize); logo.isValid())
            logoAspect = (float) logo.getWidth() / (float) logo.getHeight();
        addAndMakeVisible (logoLink);
    }
    place (hint, Always);
    addBar ("output", "OUTPUT", "OUTPUT: master volume. don't clip, comrade.", Always, true);
    {
        auto m = std::make_unique<MeterView> (proc);
        place (*m, Always);
        byId["meter"] = m.get();
        owned.push_back (std::move (m));
    }

    // ================= EASY page: style + NEW DONK + octave, seven knobs, live view
    {
        const char* styleTips[3] = {
            "CLASSIC: old-school rack donk. pure 80s.",
            "MODERN: that signature uamee sound.",
            "HEAVY: dirty, loud, neighbours calling." };
        auto st = std::make_unique<StyleStrip>();
        for (int i = 0; i < 3; ++i) { st->names.add (DonkBassProcessor::kStyleNames[i]); st->tips.add (styleTips[i]); }
        st->setTooltip (styleTips[0]);
        st->onPick = [this] (int i) { proc.easyStyle = i; updateStyleButtons(); };   // pick only: NEW DONK makes the sound
        styleStrip = st.get();
        place (*st, Easy);
        byId["styles"] = st.get();
        owned.push_back (std::move (st));
        auto d = std::make_unique<DonkItButton>();
        d->onClick = [this] { captureKnobs(); proc.generateDonk (proc.easyStyle); afterNewSound(); };
        d->setTooltip (kNewDonkTip);
        d->onHover = [this]
        {
            juce::StringArray locked;
            if (proc.lockEasy) locked.add ("DONK BASS");
            if (proc.lockAdv)  locked.add ("ADVANCED");
            if (proc.lockMore) locked.add ("MORE");
            if (proc.lockFx)   locked.add ("FX");
            juce::String tip = kNewDonkTip;
            if (proc.allLocked())
                tip = "NEW DONK: everything's locked. right-click a tab to free it.";
            else if (! locked.isEmpty())
            {
                juce::String list;
                for (int i = 0; i < locked.size(); ++i)
                    list << (i == 0 ? "" : (i == locked.size() - 1 ? " and " : ", ")) << locked[i];
                tip = "NEW DONK: " + list + " locked. the rest gets rolled.";
            }
            donkIt->setTooltip (tip);
            shakeTapes();
        };
        d->onAnim = [this] (float a)                                      // the knobs swing to their new values, a faint flash
        {
            const float t = juce::jlimit (0.0f, 1.0f, (1.0f - a) / 0.3f);   // swing: ~0.2 s
            const float glow = 0.33f * juce::jlimit (0.0f, 1.0f, (a - 0.57f) / 0.43f);   // a third as bright, gone after ~0.3 s
            for (auto* k : { "easy_donk", "easy_tone", "easy_click", "easy_m1d", "easy_card", "easy_pitch", "easy_grit", "easy_wide" })
            {
                bool moved = true;                                        // only the knobs that actually turned light up
                if (auto* sl = dynamic_cast<juce::Slider*> (&c (k)))
                    moved = std::abs ((float) sl->getProperties().getWithDefault ("animFrom", 0.0f)
                                      - (float) sl->valueToProportionOfLength (sl->getValue())) > 0.004f;
                c (k).getProperties().set ("glow", moved ? glow : 0.0f);
                c (k).getProperties().set ("animT", t);
                c (k).repaint();
            }
        };
        d->getCharge = [this] { return proc.apvts.getRawParameterValue ("weirdness")->load() * 0.01f; };
        donkIt = d.get();
        place (*d, Easy);
        byId["donkit"] = d.get();
        owned.push_back (std::move (d));

        addButton ("<", "BACK: the one before. it was fine actually.", Easy,
                   [this] { captureKnobs(); proc.stepHistory (-1); afterNewSound(); });
        addButton (">", "FORWARD: back to the newer one.", Easy, [this] { captureKnobs(); proc.stepHistory (1); afterNewSound(); });
        addButton ("MORPH", "MORPH DONK: same donk, new haircut.", Easy,
                   [this] { if (proc.allLocked()) return; captureKnobs(); proc.varyDonk(); afterNewSound (true, false); });   // knobs swing, NEW DONK stays still
        // hover text says what the lock does; clicking it (or right-clicking the tab) confirms in the hint bar for ~2 s
        auto lockMessage = [this] (int pg, bool on)
        {
            static const char* const name[4] = { "DONK BASS", "ADVANCED", "MORE", "FX" };
            static const char* const what[4] = { "knobs", "operators", "MORE", "FX" };
            if (on && proc.allLocked()) return juce::String ("All locked: nothing left to roll. bold.");
            return juce::String (name[pg]) + (on ? " locked: " : " unlocked: ") + what[pg]
                   + (on ? (pg >= 2 ? " stays put." : " stay put.") : (pg >= 2 ? " gets rolled again." : " get rolled again."));
        };
        c ("btn_MORPH").getProperties().set ("label", "MORPH DONK");
        auto lockTab = [this, lockMessage] (int pg, bool& flag)            // RIGHT-CLICK a page tab = lock / unlock that page
        {
            if (auto* rb = dynamic_cast<RClickButton*> (pageTabs[pg]))
                rb->onRight = [this, lockMessage, &flag, pg] { flag = ! flag; refreshLocks(); flashHint (lockMessage (pg, flag)); };
        };
        lockTab (Easy, proc.lockEasy);
        lockTab (Adv, proc.lockAdv);
        lockTab (More, proc.lockMore);
        lockTab (FxPage, proc.lockFx);
        if (auto* rb = dynamic_cast<RClickButton*> (pageTabs[FxPage]))   // DOUBLE-CLICK the FX tab = all FX off / on
            rb->onDouble = [this]
            {
                auto* prm = proc.apvts.getParameter ("fx_on");
                const bool on = prm->getValue() > 0.5f;
                proc.undo.beginNewTransaction ("FX on/off");
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (on ? 0.0f : 1.0f);
                prm->endChangeGesture();
                flashHint (on ? "FX off." : "FX on.");
            };
    }
    {   // WEIRDNESS: how far NEW DONK may stray (saved in presets, automatable)
        auto w = std::make_unique<FryerSlider> ("CHORNOBYL DEEP FRYER");      // like addBar, but it glows and bubbles
        w->setSliderStyle (juce::Slider::LinearBar);
        w->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        w->setDoubleClickReturnValue (true, 0.0);
        w->setTooltip ("DEEP FRYER: wilder rolls. past 50 %: radioactive.");
        w->getProperties().set ("centred", true);
        sliderAtts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "weirdness", *w));
        glows.push_back (std::make_unique<GlowOnMouse> (*w));
        place (*w, Easy);
        byId["weirdness"] = w.get();
        sliders.push_back (std::move (w));
    }
    {
        // OCT shows YOUR octave. NEW DONK may shift the real octave to keep BASE 1.00 / 2.00 in tune; that shift is hidden.
        auto o = std::make_unique<StepSelector> (juce::StringArray { "-4", "-3", "-2", "-1", "0", "+1", "+2" }, 20, false);
        o->textFor = [] (int i) { const int v = i - 4; return "OCT " + juce::String (v > 0 ? "+" : "") + juce::String (v); };
        o->onPick = [this] (int i) { proc.setUserOctave (i); updateOctave(); };
        o->dynamicTip = [this]
        {
            const int comp = (int) proc.apvts.state.getProperty ("octComp", 0);
            juce::String t = "OCTAVE: up or down. bass lives low.";
            if (comp != 0) t << " (" << (comp > 0 ? "+" : "") << comp << " inside, keeps it in tune)";
            return t;
        };
        octSel = o.get();
        place (*o, Easy); byId["octave"] = o.get(); owned.push_back (std::move (o));
        watchers.push_back (std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter ("octave"), [this] (float) { updateOctave(); }));
    }
    addKnob ("donk",      "DONK",   "DONK: more donk. obviously.", Easy, false, "easy_donk");
    addKnob ("tone",      "TONE",   "TONE: how hard it bites.", Easy, false, "easy_tone");
    addKnob ("click",     "CLICK",  "CLICK: snap on the hit. cuts through the mix.", Easy, false, "easy_click");
    addKnob ("m1_d",      "DECAY",  "DECAY: tight pluck to long boing.", Easy, false, "easy_m1d");
    addKnob ("car_d",     "LENGTH", "LENGTH: how long it rings out.", Easy, false, "easy_card");
    addKnob ("pitch_amt", "BOING",  "BOING: pitch swoop. the classic donk drop.", Easy, true, "easy_pitch");
    {   // GRIT: a macro, not a parameter. It moves MOD 1 feedback (0-60 %) and the DRIVE (switched on, 0-70 %) so you can see what it did.
        auto s = std::make_unique<juce::Slider>();
        s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s->setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);       // the value is drawn inside the knob
        s->setColour (juce::Slider::textBoxOutlineColourId, ui::charcoal);
        s->setColour (juce::Slider::textBoxBackgroundColourId, ui::panel);
        s->setMouseDragSensitivity (200);
        s->setRange (0.0, 100.0, 1.0);
        s->setTextValueSuffix (" %");
        s->setDoubleClickReturnValue (true, 0.0);
        s->setTooltip ("GRIT: filth. squat-approved.");
        s->onValueChange = [this]
        {
            if (gritMoving) return;
            const float gv = (float) gritKnob->getValue() * 0.01f;
            gritMoving = true;
            if (gv > 0.005f && ! proc.isInChain (2)) proc.addFx (2);    // GRIT needs DRIVE in the FX chain
            setParamValue ("m1_fb", 60.0f * gv);
            setParamValue ("drv_amt", 70.0f * gv);
            setParamValue ("drv_on", gv > 0.005f ? 1.0f : 0.0f);
            gritMoving = false;
        };
        glows.push_back (std::make_unique<GlowOnMouse> (*s));
        gritKnob = s.get();
        place (*s, Easy);
        byId["easy_grit"] = s.get();
        knobLabels.push_back ({ s.get(), "GRIT", Easy });
        sliders.push_back (std::move (s));
    }
    for (auto* id : { "m1_fb", "drv_amt", "drv_on" })                  // GRIT follows the real controls
        watchers.push_back (std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter (id), [this] (float) { syncGrit(); }));
    {   // WIDE: a macro, not a parameter. One sweep: 0 = UNISON off, then on with more detune + spread.
        auto s = std::make_unique<juce::Slider>();
        s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s->setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);       // the value is drawn inside the knob
        s->setColour (juce::Slider::textBoxOutlineColourId, ui::charcoal);
        s->setColour (juce::Slider::textBoxBackgroundColourId, ui::panel);
        s->setMouseDragSensitivity (200);
        s->setRange (0.0, 100.0, 1.0);
        s->setTextValueSuffix (" %");
        s->setDoubleClickReturnValue (true, 0.0);
        s->setTooltip ("WIDE: unison spread. low end stays mono, relax.");
        s->onValueChange = [this]
        {
            if (wideMoving) return;
            const float wv = (float) wideKnob->getValue() * 0.01f;
            wideMoving = true;
            if (wv < 0.005f) setParamValue ("uni_on", 0.0f);
            else                                                         // UNISON on (2 voices), more detune + spread
            {
                const float cv = std::pow (wv, 1.5f);                      // gentle start: 1 % = almost nothing
                setParamValue ("uni_on", 1.0f);
                setParamValue ("uni_detune", 50.0f * cv);
                setParamValue ("uni_spread", 85.0f * cv);
            }
            wideMoving = false;
        };
        glows.push_back (std::make_unique<GlowOnMouse> (*s));
        wideKnob = s.get();
        place (*s, Easy);
        byId["easy_wide"] = s.get();
        knobLabels.push_back ({ s.get(), "WIDE", Easy });
        sliders.push_back (std::move (s));
    }
    for (auto* id : { "uni_on", "uni_spread" })                    // WIDE follows the real controls
        watchers.push_back (std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter (id), [this] (float) { syncWide(); }));
    {
        auto sc = std::make_unique<ScopeView> (proc);
        scopeView = sc.get();
        place (*sc, Easy);
        owned.push_back (std::move (sc));
    }

    // ================= ADV page: four operators
    juce::StringArray waveNames, ratioNames, waveHeaders;
    for (int i = 0; i < donk::kNumWaves; ++i)
    {
        waveNames.add (donk::kWaveNames[i]);
        juce::String hdr;
        for (int gI = 0; gI < 9; ++gI) if (donk::kWaveGroupStart[gI] == i) hdr = donk::kWaveGroupName[gI];
        waveHeaders.add (hdr);
    }
    for (int i = 0; i < donk::kNumRatios; ++i) ratioNames.add (juce::String (donk::kRatios[i], 2));
    const char* fbTips[kOps] = {
        "FEEDBACK: clean sine to gritty.",
        "FEEDBACK: sine, then grit, then pure noise.",
        "FEEDBACK: it modulates itself. spicy.",
        "FEEDBACK: crank it for a noisy click." };
    for (int op = 0; op < kOps; ++op)
    {
        const auto pre = DonkBassProcessor::opPrefix (op);
        auto w = std::make_unique<ParamStepSelector> (*proc.apvts.getParameter (pre + "wave"), waveNames, 18, true);
        w->headers = waveHeaders;
        w->columnStarts = { 15, 24 };                                   // 3 columns: classic / other chips + harmonic / character
        w->setTooltip (juce::String (kOpLong[op]) + " WAVE: click for the full list.");
        waves[op] = w.get(); place (*w, Adv); owned.push_back (std::move (w));

        auto r = std::make_unique<ParamStepSelector> (*proc.apvts.getParameter (pre + "ratio"), ratioNames, 16, false);
        r->buildMenu = [this, op] { return ratioMenu (op); };
        r->dynamicTip = [this, op] { return ratioHint (op); };
        ratios[op] = r.get(); place (*r, Adv); owned.push_back (std::move (r));

        auto t = std::make_unique<OpTab> (kTabTop[op], kTabBottom[op]);
        t->setTooltip (juce::String (kOpLong[op]) + ": show its envelope.");
        t->onClick = [this, op] { selectOp (op); };
        tabs[op] = t.get(); place (*t, Adv); owned.push_back (std::move (t));

        auto e = std::make_unique<EnvelopeView> (proc, op);
        envs[op] = e.get(); place (*e, Adv); owned.push_back (std::move (e));

        addBar (pre + "fb", "", fbTips[op], Adv);
    }
    addBar ("donk",  "DONK   MOD 1 > BASE", "DONK: BODY smacks BASE. the donk itself.", Adv);
    addBar ("tone",  "TONE   MOD 2 > MOD 1", "TONE: TONE into BODY. more bite.", Adv);
    addBar ("click", "CLICK   MOD 3",       "CLICK: how much click on top.", Adv);
    {
        auto r = std::make_unique<ParamStepSelector> (*proc.apvts.getParameter ("click_route"),
                                                      juce::StringArray { "BOTH", "BASE", "MOD 1", "MOD 2" }, 14, false);
        r->textFor = [] (int i) { const char* t[4] = { "TO BOTH", "TO BASE", "TO MOD 1", "TO MOD 2" }; return juce::String (t[juce::jlimit (0, 3, i)]); };
        r->setTooltip ("CLICK ROUTE: where the click lands.");
        place (*r, Adv); byId["click_route"] = r.get(); owned.push_back (std::move (r));
    }
    {   // TONE ROUTE: where MOD 2 goes
        auto r = std::make_unique<ParamStepSelector> (*proc.apvts.getParameter ("tone_route"),
                                                      juce::StringArray { "BODY", "BASE", "BOTH" }, 14, false);
        r->textFor = [] (int i) { const char* t[3] = { "TO MOD 1", "TO BASE", "TO BOTH" }; return juce::String (t[juce::jlimit (0, 2, i)]); };
        r->setTooltip ("TONE ROUTE: where TONE lands.");
        place (*r, Adv); byId["tone_route"] = r.get(); owned.push_back (std::move (r));
    }
    addToggle ("tame", "TAME", "TAME: keeps it from turning into harsh noise.", Adv);
    addToggle ("click_fixed", "FIXED", "CLICK FIXED: same click on every note, low or high.", Adv);
    // per operator, under its envelope: SOFT (modulators) + START PHASE
    for (int op = 0; op < kOps; ++op)
    {
        const auto pre = DonkBassProcessor::opPrefix (op);
        if (op > 0)
        {
            auto& sb = addBar (pre + "soft", "SOFT", juce::String (kOpLong[op]) + " SOFT: smoother wave.", Adv);
            opExtraOf[&sb] = op;
        }
        else
        {   // OP BASE has no SOFT: TRIM lives there (the level NEW DONK set, yours to change)
            auto tb = std::make_unique<TrimBar> (proc);
            tb->setTooltip ("TRIM: the level NEW DONK picked. drag it. double-click: 0 dB.");
            glows.push_back (std::make_unique<GlowOnMouse> (*tb));
            place (*tb, Adv);
            opExtraOf[tb.get()] = 0;
            byId["trim"] = tb.get();
            owned.push_back (std::move (tb));
        }
        auto ph = std::make_unique<ParamStepSelector> (*proc.apvts.getParameter (pre + "phase"),
                                                       juce::StringArray { "0", "90", "180", "270" }, 14, false);
        ph->textFor = [] (int i) { const char* t[4] = { "PHASE 0", "PHASE 90", "PHASE 180", "PHASE 270" }; return juce::String (t[juce::jlimit (0, 3, i)]); };
        ph->setTooltip (juce::String (kOpLong[op]) + " START PHASE: soft to punchy attack.");
        place (*ph, Adv);
        opExtraOf[ph.get()] = op;
        byId[pre + "phase"] = ph.get();
        owned.push_back (std::move (ph));
    }
    addToggle ("env_sync", "SYNC", "SYNC: envelopes locked to tempo. on the beat, always.", Adv);
    const char* shapeNames[4] = { "PLUCK", "BOUNCE", "GATE", "SWELL" };
    const char* shapeTips[4] = {
        "PLUCK: short and snappy.",
        "BOUNCE: the off-beat bounce.",
        "GATE: on, off. no mercy.",
        "SWELL: fades in slow." };
    for (int sh = 0; sh < 4; ++sh)
        byId[juce::String ("shape") + juce::String (sh)] = &addButton (shapeNames[sh], shapeTips[sh], Adv, [this, sh] { applyEnvShape (sh); });
    byId["copy"]  = &addButton ("COPY",  "COPY: grab this envelope.", Adv, [this] { copyEnv(); });
    byId["paste"] = &addButton ("PASTE", "PASTE: slap it on this one.", Adv, [this] { pasteEnv(); });

    // ================= MORE page
    addBar ("pitch_amt",  "AMOUNT", "PITCH AMOUNT: how big the swoop.", More, true);
    addBar ("pitch_time", "TIME",   "PITCH TIME: how long the swoop.", More);
    addBar ("glide",      "GLIDE",  "GLIDE: slide between notes. wheee.", More);
    addToggle ("legato",  "LEGATO", "LEGATO: overlapping notes don't retrigger.", More);
    addBar ("flt_cut",    "CUTOFF",     "FILTER CUTOFF: lower = darker. rave next door.", More);
    addBar ("flt_res",    "RESONANCE",  "FILTER RESONANCE: squelch. acid optional.", More);
    addBar ("flt_env",    "ENV AMOUNT", "FILTER ENV AMOUNT: how far it sweeps.", More, true);
    addBar ("flt_dec",    "ENV DECAY",  "FILTER ENV DECAY: how long it sweeps.", More);
    {   // LFO: tempo-synced, restarts on every note
        auto r = std::make_unique<ParamStepSelector> (*proc.apvts.getParameter ("lfo_div"), juce::StringArray (kLfoDivs, 9), 14, false);
        r->textFor = [] (int i) { return "LFO RATE  " + juce::String (kLfoDivs[juce::jlimit (0, 8, i)]); };
        r->setTooltip ("LFO RATE: wobble speed, in notes.");
        place (*r, More); byId["lfo_div"] = r.get(); owned.push_back (std::move (r));
    }
    addBar ("noise_level",  "LEVEL",  "NOISE LEVEL: a bit of hiss. or a lot.", More);
    addBar ("noise_colour", "COLOUR", "NOISE COLOUR: dark rumble to bright hiss.", More, true);
    {
        auto r = std::make_unique<ParamStepSelector> (*proc.apvts.getParameter ("noise_follow"), juce::StringArray { "BASE", "CLICK" }, 12, false);
        r->textFor = [] (int i) { return i == 1 ? juce::String ("FOLLOWS CLICK") : juce::String ("FOLLOWS BASE"); };
        r->setTooltip ("NOISE FOLLOWS: the whole note, or just the hit.");
        place (*r, More); byId["noise_follow"] = r.get(); owned.push_back (std::move (r));
    }
    addBar ("lfo_tone", "LFO > TONE",   "LFO > TONE: wobble the bite.", More);
    addBar ("lfo_vib",  "LFO > PITCH",  "LFO > PITCH: vibrato. seasick optional.", More);
    addBar ("lfo_cut",  "LFO > FILTER", "LFO > FILTER: filter wobble.", More);
    addBar ("vel_bright", "VEL > BRIGHT", "VELOCITY > BRIGHT: hit harder, it shouts louder.", More);
    addBar ("key_scale",  "KEY SCALING",  "KEY SCALING: keeps it even up and down the keys.", More);
    addBar ("car_fine",   "BASE",  "BASE FINE: detune, in cents.", More, true);
    addBar ("m1_fine",    "BODY",  "BODY FINE: detune. a few cents = movement.", More, true);
    addBar ("m2_fine",    "TONE",  "TONE FINE: detune, in cents.", More, true);
    addBar ("m3_fine",    "CLICK", "CLICK FINE: detune, in cents.", More, true);
    addToggle ("uni_on",  "ON",     "UNISON: a second voice. low end stays mono.", More);
    addBar ("uni_detune", "DETUNE", "UNISON DETUNE: how far apart. fat.", More);
    addBar ("uni_spread", "SPREAD", "UNISON SPREAD: how wide.", More);

    // ================= FX page: the chain (only the effects you use, in signal order, + to add) + one big editor
    for (int i = 0; i < DonkBassProcessor::kNumFx; ++i)
    {
        const juce::String nm = DonkBassProcessor::kFxNames[i];
        auto t = std::make_unique<FxChainButton> (nm, i, *proc.apvts.getParameter (DonkBassProcessor::fxOnId (i)), &proc.undo);
        t->setTooltip (nm + ": LED = on / off. drag to move. x = gone.");
        t->onSelect = [this, i] { selectFx (i); };
        t->onRemove = [this, i] { proc.undo.beginNewTransaction ("Remove FX"); proc.removeFx (i); chainChanged(); };
        t->onDrag = [this, i] (int leftX)
        {
            const auto chain = proc.getFxChain();
            const int n = (int) chain.size();
            if (n < 2) return;
            draggingFx = i;
            const int step = chainStep (n);
            fxTabs[i]->setTopLeftPosition (juce::jlimit (kChainX, kChainX + (n - 1) * step, leftX), 124);
            fxTabs[i]->toFront (false);
            const int slot = juce::jlimit (0, n - 1, (leftX + step / 2 - kChainX) / step);
            int cur = 0;
            for (int k = 0; k < n; ++k) if (chain[(size_t) k] == i) cur = k;
            if (slot != cur) { proc.moveFx (i, slot); layoutFxTabs(); }
        };
        t->onDragEnd = [this] { draggingFx = -1; layoutFxTabs(); renderBackground(); repaint(); };
        fxTabs[i] = t.get();
        place (*t, FxPage);
        fxTabOf[t.get()] = i;
        owned.push_back (std::move (t));
        {   // the module's own on / off: an LED in the editor header (the same switch as the LED on its chain unit)
            auto led = std::make_unique<FxLed> (*proc.apvts.getParameter (DonkBassProcessor::fxOnId (i)),
                                                nm + ": on. click = bypass.", nm + ": bypassed. click = on.");
            place (*led, FxPage);
            fxModuleOf[led.get()] = i;
            byId[DonkBassProcessor::fxOnId (i)] = led.get();
            owned.push_back (std::move (led));
        }
    }
    addButton ("+", "ADD FX: pick your poison.", FxPage, [this] { openAddMenu(); });
    addButton ("+  ADD FX", "ADD FX: pick your poison.", FxPage, [this] { openAddMenu(); });   // empty chain: big, centred
    addMenu = std::make_unique<FxAddMenu>();
    addMenu->inChain = [this] (int m) { return proc.isInChain (m); };
    addMenu->onPick = [this] (int m)
    {
        addMenu->setVisible (false);
        proc.undo.beginNewTransaction ("Add FX");
        proc.addFx (m);
        shownFx = m;
        chainChanged();
    };
    addChildComponent (*addMenu);
    {   // FX power: the whole FX section on / off (crossfaded). (RIGHT-CLICK on the FX tab now = FX lock.)
        addToggle ("fx_on", "FX", "FX ON / OFF: every effect at once.", FxPage);
        auto led = std::make_unique<FxLed> (*proc.apvts.getParameter ("fx_on"));   // the same switch, on the FX tab: any page
        place (*led, Always); byId["fxled"] = led.get(); owned.push_back (std::move (led));
        watchers.push_back (std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter ("fx_on"), [this] (float v)
        {
            pageTabs[FxPage]->getProperties().set ("off", v < 0.5f);   // FX tab dims + strike-through when the FX are off
            pageTabs[FxPage]->repaint();
        }));
        watchers.back()->sendInitialUpdate();
    }
    auto fxKnob = [this] (const char* id, const char* label, const juce::String& tip, int module, bool bipolar = false)
    {
        auto& k = addKnob (id, label, tip, FxPage, bipolar);
        fxModuleOf[&k] = module;
    };
    auto fxSelector = [this] (const char* id, const char* const* names, int count, const juce::String& prefix, const juce::String& tip, int module)
    {
        auto t = std::make_unique<ParamStepSelector> (*proc.apvts.getParameter (id), juce::StringArray (names, count), 18, false);
        t->textFor = [names, count, prefix] (int i) { return prefix + "  " + juce::String (names[juce::jlimit (0, count - 1, i)]); };
        t->setTooltip (tip);
        place (*t, FxPage);
        byId[id] = t.get();
        fxModuleOf[t.get()] = module;
        owned.push_back (std::move (t));
    };
    // EQ
    fxKnob ("eq_lowcut", "LOW CUT",  "EQ LOW CUT: kill the mud.", 0);
    fxKnob ("eq_low",    "LOW",      "EQ LOW: boost or cut the lows.", 0, true);
    fxKnob ("eq_midhz",  "MID FREQ", "EQ MID FREQ: where MID does its thing.", 0);
    fxKnob ("eq_mid",    "MID",      "EQ MID: boost or cut the mids.", 0, true);
    fxKnob ("eq_high",   "HIGH",     "EQ HIGH: boost or cut the highs.", 0, true);
    // COMP
    fxKnob ("comp_thr",   "THRESH",  "COMP THRESHOLD: lower it, squash it.", 1);
    fxKnob ("comp_ratio", "RATIO",   "COMP RATIO: how hard it squeezes.", 1);
    fxKnob ("comp_atk",   "ATTACK",  "COMP ATTACK: slower = punchier.", 1);
    fxKnob ("comp_rel",   "RELEASE", "COMP RELEASE: how fast it lets go.", 1);
    fxKnob ("comp_mix",   "MIX",     "COMP MIX: parallel squash. best of both.", 1);
    fxSelector ("comp_mode", kCompModes, 2, "MODE",
                "COMP MODE: normal, or OTT for the full crush.", 1);
    // OTT (shown instead of the NORMAL knobs when COMP MODE = OTT)
    fxKnob ("ott_depth", "DEPTH",    "OTT DEPTH: how much OTT. yes, more.", 1);
    fxKnob ("ott_time",  "TIME",     "OTT TIME: snappy to smooth.", 1);
    fxKnob ("ott_up",    "UPWARD",   "OTT UPWARD: lift the quiet bits.", 1);
    fxKnob ("ott_down",  "DOWNWARD", "OTT DOWNWARD: crush the loud bits.", 1);
    fxKnob ("ott_low",   "LOW",      "OTT LOW: low band level.", 1, true);
    fxKnob ("ott_mid",   "MID",      "OTT MID: mid band level.", 1, true);
    fxKnob ("ott_high",  "HIGH",     "OTT HIGH: high band level.", 1, true);
    fxKnob ("ott_out",   "OUT",      "OTT OUT: level after the crush.", 1, true);
    for (auto* id : { "comp_thr", "comp_ratio", "comp_atk", "comp_rel", "comp_mix" }) compModeOf[&c (id)] = 0;
    for (auto* id : { "ott_depth", "ott_time", "ott_up", "ott_down", "ott_low", "ott_mid", "ott_high", "ott_out" }) compModeOf[&c (id)] = 1;
    watchers.push_back (std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter ("comp_mode"), [this] (float)
    {
        refreshVisibility(); requestBackground();
    }));
    // DRIVE
    fxSelector ("drv_type", DonkBassProcessor::kDriveTypeNames, 7, "TYPE",
                "DRIVE TYPE: pick the flavour. DESTROY = carnage.", 2);
    fxKnob ("drv_amt",  "AMOUNT", "DRIVE AMOUNT: how dirty.", 2);
    fxKnob ("drv_tone", "TONE",   "DRIVE TONE: tame the fizz.", 2);
    fxKnob ("drv_mix",  "MIX",    "DRIVE MIX: dirt blended with clean.", 2);
    // CHORUS
    fxKnob ("ch_rate",  "RATE",  "CHORUS RATE: wobble speed.", 3);
    fxKnob ("ch_depth", "DEPTH", "CHORUS DEPTH: how much wobble.", 3);
    fxKnob ("ch_mix",   "MIX",   "CHORUS MIX: dry to wet.", 3);
    // DELAY
    fxSelector ("dly_mode", DonkBassProcessor::kDelayModeNames, 3, "MODE",
                "DELAY MODE: stereo, ping pong, mono.", 4);
    fxSelector ("dly_div", DonkBassProcessor::kDelayDivNames, 10, "TIME",
                "DELAY TIME: in notes. always on beat.", 4);
    fxKnob ("dly_fb",   "FEEDBACK", "DELAY FEEDBACK: how many echoes.", 4);
    fxKnob ("dly_tone", "TONE",     "DELAY TONE: dark echoes to bright ones.", 4);
    fxKnob ("dly_duck", "DUCK",     "DELAY DUCK: echoes in the gaps.", 4);
    fxKnob ("dly_mix",  "MIX",      "DELAY MIX: dry to wet.", 4);
    // WIDTH
    fxKnob ("width",   "WIDTH",     "WIDTH: wider. bass stays mono, the club thanks you.", 5);
    fxKnob ("haas",    "HAAS",      "HAAS: cheap trick, super wide. check mono.", 5);
    fxKnob ("haas_ms", "HAAS TIME", "HAAS TIME: the left / right offset.", 5);
    // REVERB
    fxSelector ("rv_mode", DonkBassProcessor::kVerbModeNames, 3, "MODE",
                "REVERB MODE: room, plate, hall.", 6);
    fxKnob ("rv_decay",  "DECAY",     "REVERB DECAY: how long the tail.", 6);
    fxKnob ("rv_size",   "SIZE",      "REVERB SIZE: closet to warehouse.", 6);
    fxKnob ("rv_damp",   "DAMP",      "REVERB DAMP: darker tail.", 6);
    fxKnob ("rv_lowcut", "LOW CUT",   "REVERB LOW CUT: keep the bass dry.", 6);
    fxKnob ("rv_pre",    "PRE-DELAY", "REVERB PRE-DELAY: a gap before the space kicks in.", 6);
    fxKnob ("rv_duck",   "DUCK",      "REVERB DUCK: blooms in the gaps.", 6);
    fxKnob ("reverb",    "MIX",       "REVERB MIX: dry to wet.", 6);
    // BRICKWALL
    fxKnob ("clip", "AMOUNT", "BRICKWALL: louder, harder. nothing gets past.", 7);
    // PHASER
    fxKnob ("ph_rate",  "RATE",     "PHASER RATE: sweep speed.", 8);
    fxKnob ("ph_depth", "DEPTH",    "PHASER DEPTH: how far it sweeps.", 8);
    fxKnob ("ph_fb",    "FEEDBACK", "PHASER FEEDBACK: more resonance, more whoosh.", 8);
    fxKnob ("ph_mix",   "MIX",      "PHASER MIX: dry to wet.", 8);
    // FLANGER
    fxKnob ("fl_rate",  "RATE",     "FLANGER RATE: sweep speed.", 9);
    fxKnob ("fl_depth", "DEPTH",    "FLANGER DEPTH: how far it sweeps.", 9);
    fxKnob ("fl_fb",    "FEEDBACK", "FLANGER FEEDBACK: more jet engine.", 9);
    fxKnob ("fl_mix",   "MIX",      "FLANGER MIX: dry to wet.", 9);
    // BITCRUSH
    fxKnob ("bc_bits", "BITS", "BITCRUSH BITS: fewer bits, more 8-bit console.", 10);
    fxKnob ("bc_rate", "RATE", "BITCRUSH RATE: lower = crunchier, cheaper.", 10);
    fxKnob ("bc_mix",  "MIX",  "BITCRUSH MIX: dry to wet.", 10);
    // TRANSIENT
    fxKnob ("tr_attack",  "ATTACK",  "TRANSIENT ATTACK: more or less punch.", 11, true);
    fxKnob ("tr_sustain", "SUSTAIN", "TRANSIENT SUSTAIN: more or less body.", 11, true);
    // FREQ SHIFT
    fxSelector ("fs_mode", kFsModes, 3, "MODE", "FREQ SHIFT MODE: up, down, ring.", 12);
    fxKnob ("fs_hz",  "HZ",  "FREQ SHIFT HZ: how far. out of tune on purpose.", 12);
    fxKnob ("fs_mix", "MIX", "FREQ SHIFT MIX: dry to wet.", 12);
    shownFx = juce::jlimit (-1, DonkBassProcessor::kNumFx - 1, proc.lastFx);

    bgUpdater.fn = [this] { renderBackground(); repaint(); };
    hint.setText ({});                                 // nothing under the mouse: no tip
    addMouseListener (this, true);                     // every child reports to the hint bar + starts undo steps
    selectOp (donk::Mod1);                             // the MOD 1 BODY (donk) envelope is the one you reach for first
    updateABButtons();
    updateStyleButtons();
    updateHistoryButtons();
    updateOctave();
    syncGrit();
    syncWide();
    proc.apvts.state.addListener (this);               // FX order changes (drag, undo, presets) move the chain buttons
    doctor.setTooltip ("ABOUT: who made this. click.");
    doctor.onClick = [this]
    {
        about.setBounds (getLocalBounds());
        about.setVisible (true);
        about.toFront (false);                                                          // click to close (no keyboard grab)
    };
    addAndMakeVisible (doctor);
    addChildComponent (about);                         // ABOUT (click the plague doctor), hidden until then
    setSize (700, 428);                                // same window size as every DONK plugin
    // SIZE: this project's, else the last one you used (settings.xml)
    userZoom = proc.apvts.state.hasProperty ("uiZoom") ? juce::jlimit (0.7f, 2.0f, (float) proc.apvts.state.getProperty ("uiZoom"))
                                                       : loadZoom();
    applyZoom (userZoom);
    for (int i = 0; i < DonkBassProcessor::kNumFx; ++i) fxTabs[i]->setSelected (i == shownFx);
    setPage (proc.lastPage);
    refreshLocks();                                    // NO REROLL tape + NEW DONK greyed out if every page is locked
    chainChanged();
    // FL Studio: clicking a knob must not steal the keyboard, or typing-keyboard-to-MIDI stops until you refocus.
    // Nothing in the window takes keyboard focus (typing a value into a box still works while you type).
    std::function<void (juce::Component&)> noKeyFocus = [&noKeyFocus] (juce::Component& comp)
    {
        if (dynamic_cast<juce::TextEditor*> (&comp) == nullptr)
        {
            comp.setWantsKeyboardFocus (false);
            comp.setMouseClickGrabsKeyboardFocus (false);
        }
        for (auto* child : comp.getChildren()) noKeyFocus (*child);
    };
    noKeyFocus (*this);
    startTimerHz (10);
}

DonkBassEditor::~DonkBassEditor()
{
    proc.apvts.state.removeListener (this);
    cancelPendingUpdate();
    bgUpdater.cancelPendingUpdate();
    removeMouseListener (this);
    stopTimer();
    tapeShaker.stopTimer();
    if (openDialog != nullptr) openDialog->setLookAndFeel (nullptr);   // a dialog still open must let go of our look
    setLookAndFeel (nullptr);
}

//---------------------------------------------------------------- building blocks
void DonkBassEditor::place (juce::Component& comp, int pg)
{
    addChildComponent (comp);
    pageOf.push_back ({ &comp, pg });
}

juce::Slider& DonkBassEditor::addBar (const juce::String& id, const juce::String& name, const juce::String& tip, int pg, bool bipolar,
                                      const juce::String& key)
{
    auto s = std::make_unique<juce::Slider> (name);
    s->setSliderStyle (juce::Slider::LinearBar);
    s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    auto* prm = proc.apvts.getParameter (id);
    s->setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    s->setTooltip (tip);
    s->getProperties().set ("bipolar", bipolar);
    sliderAtts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, *s));
    glows.push_back (std::make_unique<GlowOnMouse> (*s));
    place (*s, pg);
    byId[key.isEmpty() ? id : key] = s.get();
    sliders.push_back (std::move (s));
    return *sliders.back();
}

juce::Slider& DonkBassEditor::addKnob (const juce::String& id, const juce::String& label, const juce::String& tip, int pg, bool bipolar,
                                       const juce::String& key)
{
    auto s = std::make_unique<juce::Slider>();
    s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s->setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);           // the value is drawn inside the knob
    s->setColour (juce::Slider::textBoxOutlineColourId, ui::charcoal);
    s->setColour (juce::Slider::textBoxBackgroundColourId, ui::panel);
    s->setMouseDragSensitivity (200);
    auto* prm = proc.apvts.getParameter (id);
    s->setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    s->setTooltip (tip);
    s->getProperties().set ("bipolar", bipolar);
    sliderAtts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, *s));
    glows.push_back (std::make_unique<GlowOnMouse> (*s));
    place (*s, pg);
    byId[key.isEmpty() ? id : key] = s.get();
    knobLabels.push_back ({ s.get(), label, pg });
    sliders.push_back (std::move (s));
    return *sliders.back();
}

juce::TextButton& DonkBassEditor::addToggle (const juce::String& id, const juce::String& text, const juce::String& tip, int pg)
{
    auto b = std::make_unique<juce::TextButton> (text);
    b->setClickingTogglesState (true);
    b->setTooltip (tip);
    buttonAtts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, *b));
    place (*b, pg);
    byId[id] = b.get();
    buttons.push_back (std::move (b));
    return *buttons.back();
}

juce::TextButton& DonkBassEditor::addButton (const juce::String& text, const juce::String& tip, int pg, std::function<void()> onClick)
{
    auto b = std::make_unique<RClickButton> (text);
    b->setTooltip (tip);
    auto* bp = b.get();
    b->onClick = [bp, f = std::move (onClick)]
    {
        if (bp->lastWasRight) { if (bp->onRight) bp->onRight(); return; }   // right-click never acts as a left click
        if (f) f();
    };
    place (*b, pg);
    byId[juce::String ("btn_") + text] = b.get();
    buttons.push_back (std::move (b));
    return *buttons.back();
}

void DonkBassEditor::setParamValue (const juce::String& id, float value)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
        prm->endChangeGesture();
    }
}

//---------------------------------------------------------------- pages
void DonkBassEditor::setPage (int pg)
{
    page = juce::jlimit (0, kNumPages - 1, pg);
    proc.lastPage = page;
    for (int i = 0; i < kNumPages; ++i)
        pageTabs[i]->setToggleState (i == page, juce::dontSendNotification);
    refreshVisibility();
    if (addMenu != nullptr) addMenu->setVisible (false);
    if (bgDirty[page] || ! pageBg[page].isValid()) renderBackground();   // otherwise its cached picture is still right
    repaint();
}

void DonkBassEditor::layoutFxTabs()
{
    const auto chain = proc.getFxChain();
    const int n = (int) chain.size(), step = chainStep (n);
    for (int k = 0; k < n; ++k)
    {
        const int m = chain[(size_t) k];
        if (m != draggingFx) fxTabs[m]->setBounds (kChainX + k * step, 124, step - 3, 30);
    }
    c ("btn_+").setBounds (kChainX + n * step, 124, 30, 30);
}

void DonkBassEditor::chainChanged()
{
    // the chain changed (add / remove / generators / undo / presets): buttons, selection, visibility, artwork
    const auto chain = proc.getFxChain();
    if (shownFx < 0 || std::find (chain.begin(), chain.end(), shownFx) == chain.end())
        shownFx = chain.empty() ? -1 : chain.back();
    proc.lastFx = shownFx;
    for (int i = 0; i < DonkBassProcessor::kNumFx; ++i) fxTabs[i]->setSelected (i == shownFx);
    layoutFxTabs();
    refreshVisibility();
    requestBackground();                                       // NEW DONK can change the chain several times: one redraw
}

void DonkBassEditor::updateOctave()
{
    if (octSel == nullptr) return;
    octSel->setIndex (proc.getUserOctave());
    octSel->repaint();
}

void DonkBassEditor::updateHistoryButtons()
{
    c ("btn_<").setEnabled (proc.canStepHistory (-1));
    c ("btn_>").setEnabled (proc.canStepHistory (1));
}

void DonkBassEditor::refreshLocks()
{
    const bool tabLocked[kNumPages] = { proc.lockEasy, proc.lockAdv, proc.lockMore, proc.lockFx };
    for (int i = 0; i < kNumPages; ++i)                                    // "NO REROLL" tape on locked tabs
    {
        pageTabs[i]->getProperties().set ("locked", tabLocked[i]);
        pageTabs[i]->repaint();
    }
    if (donkIt != nullptr) donkIt->setAllLocked (proc.allLocked());
    {   // MORPH: nothing to morph when everything is locked: dimmed (no tape), clicks do nothing
        auto& m = c ("btn_MORPH");
        m.setAlpha (proc.allLocked() ? 0.35f : 1.0f);
        if (auto* tc = dynamic_cast<juce::SettableTooltipClient*> (&m))
            tc->setTooltip (proc.allLocked() ? "MORPH DONK: all locked. nothing to morph." : "MORPH DONK: same donk, new haircut.");
    }
}

void DonkBassEditor::shakeTapes()
{
    // same wiggle the padlocks had (~0.4 s, a few degrees, settling), each locked tab starting ~70 ms after the last
    const bool tabLocked[kNumPages] = { proc.lockEasy, proc.lockAdv, proc.lockMore, proc.lockFx };
    if (! (tabLocked[0] || tabLocked[1] || tabLocked[2] || tabLocked[3])) return;
    tapeShakeStart = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (! tapeShaker.tick)
        tapeShaker.tick = [this]
        {
            const bool locked[kNumPages] = { proc.lockEasy, proc.lockAdv, proc.lockMore, proc.lockFx };
            const double t = juce::Time::getMillisecondCounterHiRes() * 0.001 - tapeShakeStart;
            constexpr float len = 0.4f, gap = 0.07f;
            static const float jitter[kNumPages] = { 0.0f, 0.013f, 0.004f, 0.021f };   // not a perfectly even ripple
            bool running = false;
            int n = 0;
            for (int i = 0; i < kNumPages; ++i)
            {
                float ang = 0.0f;
                if (locked[i])
                {
                    const float local = (float) t - ((float) n++ * gap + jitter[i]);
                    if (local < len) running = true;
                    if (local > 0.0f && local < len)
                    {
                        const float shakeT = 1.0f - local / len;
                        ang = 0.20f * shakeT * std::sin ((1.0f - shakeT) * 6.0f * juce::MathConstants<float>::twoPi);
                    }
                }
                if (std::abs ((float) pageTabs[i]->getProperties().getWithDefault ("tapeAng", 0.0f) - ang) > 1.0e-5f)
                {
                    pageTabs[i]->getProperties().set ("tapeAng", ang);
                    pageTabs[i]->repaint();
                }
            }
            if (! running) tapeShaker.stopTimer();
        };
    tapeShaker.startTimerHz (60);
}

void DonkBassEditor::afterNewSound (bool animate, bool buttonAnim)
{
    updateStyleButtons();
    updateHistoryButtons();
    presetSelector.setIndex (-1);
    presetSelector.repaint();
    layoutFxTabs();
    if (animate && donkIt != nullptr) donkIt->play (buttonAnim);
}

bool DonkBassEditor::isShown (juce::Component* comp) const
{
    if (const auto t = fxTabOf.find (comp); t != fxTabOf.end()) return proc.isInChain (t->second);
    if (const auto pl = byId.find ("btn_+"); pl != byId.end() && pl->second == comp)
        return proc.getFxChain().size() < (size_t) DonkBassProcessor::kNumFx;
    if (const auto big = byId.find ("btn_+  ADD FX"); big != byId.end() && big->second == comp)
        return proc.getFxChain().empty();
    if (const auto e = opExtraOf.find (comp); e != opExtraOf.end()) return e->second == shownOp;
    const auto it = fxModuleOf.find (comp);
    if (it == fxModuleOf.end()) return true;
    if (it->second != shownFx || ! proc.isInChain (shownFx)) return false;
    if (const auto cm = compModeOf.find (comp); cm != compModeOf.end())
        return cm->second == (proc.apvts.getParameter ("comp_mode")->getValue() > 0.5f ? 1 : 0);   // the parameter itself: never one step behind
    return true;
}

void DonkBassEditor::openAddMenu()
{
    addMenu->setBounds (fxPanel);
    addMenu->setVisible (true);
    addMenu->toFront (false);
    addMenu->repaint();
}

void DonkBassEditor::selectFx (int module)
{
    shownFx = juce::jlimit (-1, DonkBassProcessor::kNumFx - 1, module);
    proc.lastFx = shownFx;
    for (int i = 0; i < DonkBassProcessor::kNumFx; ++i) fxTabs[i]->setSelected (i == shownFx);
    refreshVisibility();
    requestBackground();
}

void DonkBassEditor::refreshVisibility()
{
    for (auto& [comp, pg] : pageOf)
        comp->setVisible ((pg == Always || pg == page) && isShown (comp));
    for (int o = 0; o < kOps; ++o)
        envs[o]->setVisible (page == Adv && o == shownOp);
}

void DonkBassEditor::selectOp (int op)
{
    shownOp = op;
    for (int o = 0; o < kOps; ++o)
    {
        tabs[o]->setSelected (o == op);
        envs[o]->setVisible (page == Adv && o == op);
    }
    for (auto& [comp, o] : opExtraOf) comp->setVisible (page == Adv && o == op);
}

void DonkBassEditor::updateABButtons()
{
    const int s = proc.getABSlot();
    abButtons[0]->setToggleState (s == 0, juce::dontSendNotification);
    abButtons[1]->setToggleState (s == 1, juce::dontSendNotification);
    abButtons[2]->setButtonText (s == 0 ? "A>B" : "B>A");
}

void DonkBassEditor::updateStyleButtons()
{
    styleStrip->setIndex (proc.easyStyle);
}

void DonkBassEditor::captureKnobs()
{
    // remember where the EASY knobs are, so they can swing to the new sound's values
    for (auto* k : { "easy_donk", "easy_tone", "easy_click", "easy_m1d", "easy_card", "easy_pitch", "easy_grit", "easy_wide" })
        if (auto* sl = dynamic_cast<juce::Slider*> (&c (k)))
        {
            sl->getProperties().set ("animFrom", sl->valueToProportionOfLength (sl->getValue()));
            sl->getProperties().set ("animT", 0.0f);
        }
}

void DonkBassEditor::syncWide()
{
    // reads the parameters themselves; WIDE shows the SPREAD it set, 0 when UNISON is off
    if (wideKnob == nullptr || wideMoving) return;
    auto val = [this] (const char* id) { auto* prm = proc.apvts.getParameter (id); return prm->convertFrom0to1 (prm->getValue()); };
    const bool on = val ("uni_on") > 0.5f;
    wideMoving = true;
    wideKnob->setValue (on ? juce::jlimit (1.0, 100.0, 100.0 * std::pow (juce::jlimit (0.0, 1.0, (double) val ("uni_spread") / 85.0), 2.0 / 3.0)) : 0.0,
                        juce::dontSendNotification);
    wideMoving = false;
}

void DonkBassEditor::syncGrit()
{
    // reads the parameters themselves (already updated when a watcher fires), not the processor's delayed copy
    if (gritKnob == nullptr || gritMoving) return;
    auto val = [this] (const char* id) { auto* prm = proc.apvts.getParameter (id); return prm->convertFrom0to1 (prm->getValue()); };
    const bool drvOn = val ("drv_on") > 0.5f;
    const float fb  = val ("m1_fb") / 60.0f;
    const float drv = drvOn ? val ("drv_amt") / 70.0f : 0.0f;
    gritMoving = true;
    gritKnob->setValue (juce::jlimit (0.0, 100.0, 100.0 * juce::jmax (fb, drv)), juce::dontSendNotification);
    gritMoving = false;
}

//---------------------------------------------------------------- presets
void DonkBassEditor::refreshPresets()
{
    presetFileList = DonkBassProcessor::presetFiles();
    juce::StringArray names;
    for (auto& f : presetFileList) names.add (DonkBassProcessor::presetDisplayName (f));
    presetSelector.setNames (names);
    presetSelector.setIndex (presetFileList.indexOf (proc.currentPresetFile));
    presetSelector.repaint();
}

void DonkBassEditor::savePresetDialog()
{
    auto* w = new juce::AlertWindow ("SAVE PRESET", "Name for this sound:", juce::MessageBoxIconType::NoIcon, this);
    themeDialog (w);
    const auto suggested = (proc.currentPresetName == "INIT" || proc.currentPresetName.startsWith ("NEW DONK")) ? juce::String ("My Donk")
                                                                                                   : proc.currentPresetName;
    w->addTextEditor ("name", suggested);
    w->addButton ("SAVE", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<DonkBassEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int result)
    {
        if (safe == nullptr || result != 1) return;
        const auto name = w->getTextEditorContents ("name").trim();
        if (juce::File::createLegalFileName (name).isEmpty()) return;
        if (safe->proc.savePreset (name, false)) safe->refreshPresets();
        else
        {
            // the name is taken: ask before replacing it (after this window has closed)
            juce::MessageManager::callAsync ([safe, name] { if (safe != nullptr) safe->askOverwrite (name); });
        }
    }), true);
}

void DonkBassEditor::presetActionsMenu()
{
    juce::PopupMenu m;
    const bool hasFile = proc.currentPresetFile.existsAsFile();
    m.addSectionHeader (hasFile ? proc.currentPresetName : juce::String ("NOT A SAVED PRESET"));
    m.addItem (1, "RENAME...", hasFile);
    m.addItem (2, "DELETE...", hasFile);
    m.addItem (3, "SHOW IN FOLDER", hasFile);
    m.addSeparator();
    m.addItem (4, "SAVE PRESET...");
    juce::Component::SafePointer<DonkBassEditor> safe (this);
    m.setLookAndFeel (&getLookAndFeel());                     // menus are their own windows: hand them the plugin's look
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetSelector), [safe] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1) safe->renamePresetDialog();
        if (r == 2) safe->deletePresetDialog();
        if (r == 3) safe->proc.currentPresetFile.revealToUser();
        if (r == 4) safe->savePresetDialog();
    });
}

void DonkBassEditor::deletePresetDialog()
{
    const auto file = proc.currentPresetFile;
    if (! file.existsAsFile()) return;
    auto* w = new juce::AlertWindow ("DELETE PRESET", "Delete \"" + file.getFileNameWithoutExtension() + "\"?\nIt goes to the Recycle Bin.",
                                     juce::MessageBoxIconType::NoIcon, this);
    themeDialog (w);
    w->addButton ("DELETE", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<DonkBassEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, file] (int result)
    {
        if (safe == nullptr || result != 1) return;
        if (safe->proc.deletePreset (file)) safe->refreshPresets();
    }), true);
}

void DonkBassEditor::renamePresetDialog()
{
    const auto file = proc.currentPresetFile;
    if (! file.existsAsFile()) return;
    auto* w = new juce::AlertWindow ("RENAME PRESET", "New name:", juce::MessageBoxIconType::NoIcon, this);
    themeDialog (w);
    w->addTextEditor ("name", file.getFileNameWithoutExtension());
    w->addButton ("RENAME", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<DonkBassEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, file] (int result)
    {
        if (safe == nullptr || result != 1) return;
        if (safe->proc.renamePreset (file, w->getTextEditorContents ("name"))) safe->refreshPresets();
    }), true);
}

void DonkBassEditor::askOverwrite (const juce::String& name)
{
    auto* w = new juce::AlertWindow ("PRESET EXISTS", "\"" + name + "\" is already saved. Replace it?", juce::MessageBoxIconType::NoIcon, this);
    themeDialog (w);
    w->addButton ("REPLACE", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<DonkBassEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, name] (int result)
    {
        if (safe != nullptr && result == 1 && safe->proc.savePreset (name, true)) safe->refreshPresets();
    }), true);
}

//---------------------------------------------------------------- envelope tools
void DonkBassEditor::applyEnvShape (int shape)
{
    proc.undo.beginNewTransaction ("Envelope shape");
    const auto pre = DonkBassProcessor::opPrefix (shownOp);
    const float maxAD = donk::envMaxAD (shownOp) * 1000.0f, maxR = donk::envMaxR (shownOp) * 1000.0f;
    //                         attack        decay          sustain %  release
    const float shapes[4][4] = { { 0.0f,        0.35f * maxAD, 0.0f,   0.15f * maxR },     // PLUCK
                                 { 0.0f,        0.45f * maxAD, 75.0f,  0.3f  * maxR },     // BOUNCE (-12 dB held)
                                 { 0.0f,        0.1f  * maxAD, 100.0f, 0.05f * maxR },     // GATE
                                 { 0.5f * maxAD, 0.2f * maxAD, 100.0f, 0.5f  * maxR } };   // SWELL
    const auto& v = shapes[juce::jlimit (0, 3, shape)];
    setParamValue (pre + "a", v[0]);
    setParamValue (pre + "d", v[1]);
    setParamValue (pre + "s", v[2]);
    setParamValue (pre + "r", v[3]);
    for (auto* cId : { "ca", "cd", "cr" }) setParamValue (pre + cId, 0.0f);
}

void DonkBassEditor::copyEnv()
{
    const auto pre = DonkBassProcessor::opPrefix (shownOp);
    auto get = [this, &pre] (const char* id) { return proc.apvts.getRawParameterValue (pre + id)->load(); };
    const float maxAD = donk::envMaxAD (shownOp) * 1000.0f, maxR = donk::envMaxR (shownOp) * 1000.0f;
    envClipboard = { get ("a") / maxAD, get ("d") / maxAD, get ("s"), get ("r") / maxR, get ("ca"), get ("cd"), get ("cr") };
    envClipboardFull = true;
}

void DonkBassEditor::pasteEnv()
{
    if (! envClipboardFull) return;
    proc.undo.beginNewTransaction ("Paste envelope");
    const auto pre = DonkBassProcessor::opPrefix (shownOp);
    const float maxAD = donk::envMaxAD (shownOp) * 1000.0f, maxR = donk::envMaxR (shownOp) * 1000.0f;
    setParamValue (pre + "a", envClipboard[0] * maxAD);
    setParamValue (pre + "d", envClipboard[1] * maxAD);
    setParamValue (pre + "s", envClipboard[2]);
    setParamValue (pre + "r", envClipboard[3] * maxR);
    setParamValue (pre + "ca", envClipboard[4]);
    setParamValue (pre + "cd", envClipboard[5]);
    setParamValue (pre + "cr", envClipboard[6]);
}

//---------------------------------------------------------------- ratio names
// Each modulator is described against the operator it bends: BODY vs BASE, TONE vs BODY, CLICK vs BASE.
juce::PopupMenu DonkBassEditor::ratioMenu (int op)
{
    const int targetOp = op == donk::Mod2 ? donk::Mod1 : donk::Car;
    const float target = donk::kRatios[juce::jlimit (0, donk::kNumRatios - 1, ratios[targetOp]->getIndex())];
    const int cur = ratios[op]->getIndex();
    juce::Array<int> inTune, other;
    for (int i = 0; i < donk::kNumRatios; ++i)
    {
        const float r = donk::kRatios[i];
        if (op == donk::Car ? baseInTune (r) : modInTune (r, target)) inTune.add (i); else other.add (i);
    }
    juce::PopupMenu m;
    m.addSectionHeader (op == donk::Car ? juce::String ("IN TUNE")
                                        : "HARMONIC  (vs " + juce::String (targetOp == donk::Car ? "BASE " : "BODY ") + juce::String (target, 2) + ")");
    for (int i : inTune)
    {
        const float r = donk::kRatios[i];
        m.addItem (i + 1, juce::String (r, 2) + "    " + (op == donk::Car ? baseInterval (r) : modCharacter (r, target)), true, i == cur);
    }
    m.addColumnBreak();
    m.addSectionHeader (op == donk::Car ? "OFF-KEY" : "METALLIC / BELL");
    for (int k = 0; k < other.size(); ++k)
    {
        if (k > 0 && k % 22 == 0) m.addColumnBreak();
        m.addItem (other[k] + 1, juce::String (donk::kRatios[other[k]], 2), true, other[k] == cur);
    }
    return m;
}

juce::String DonkBassEditor::ratioHint (int op)
{
    const float r = donk::kRatios[juce::jlimit (0, donk::kNumRatios - 1, ratios[op]->getIndex())];
    if (op == donk::Car)
        return "RATIO " + juce::String (r, 2) + ": " + baseInterval (r) + ".";
    const int targetOp = op == donk::Mod2 ? donk::Mod1 : donk::Car;
    const float target = donk::kRatios[juce::jlimit (0, donk::kNumRatios - 1, ratios[targetOp]->getIndex())];
    const char* names[kOps] = { "OP BASE", "MOD 1 BODY", "MOD 2 TONE", "MOD 3 CLICK" };
    juce::ignoreUnused (names);
    return "RATIO " + juce::String (r, 2) + ": " + modCharacter (r, target) + ".";
}

//---------------------------------------------------------------- mouse: hint bar + undo steps
void DonkBassEditor::flashHint (const juce::String& t)
{
    hint.setText (t);
    hintHoldUntil = juce::Time::getMillisecondCounter() + 2000;
}

void DonkBassEditor::mouseMove (const juce::MouseEvent& e)
{
    if (juce::Time::getMillisecondCounter() < hintHoldUntil) return;      // a lock message is showing
    for (auto* comp = e.eventComponent; comp != nullptr && comp != this; comp = comp->getParentComponent())
        if (auto* tc = dynamic_cast<juce::TooltipClient*> (comp))
        {
            const auto t = tc->getTooltip();
            if (t.isNotEmpty()) { hint.setText (t); return; }
        }
    hint.setText ({});                                                    // over nothing: no tip
}

void DonkBassEditor::mouseExit (const juce::MouseEvent& e)
{
    if (juce::Time::getMillisecondCounter() < hintHoldUntil) return;
    // left the window (straight off a control or off the background): the bar goes quiet
    if (e.eventComponent == this || ! getLocalBounds().contains (e.getEventRelativeTo (this).getPosition()))
        hint.setText ({});
}

void DonkBassEditor::mouseDown (const juce::MouseEvent& e)
{
    proc.undo.beginNewTransaction();
    // the "+" tiles close when you click anywhere else (except the + buttons that open them)
    if (addMenu != nullptr && addMenu->isVisible() && e.eventComponent != addMenu.get()
        && e.eventComponent != &c ("btn_+") && e.eventComponent != &c ("btn_+  ADD FX"))
        addMenu->setVisible (false);
    if (e.eventComponent == this && e.mods.isPopupMenu()) { zoomMenu (e.getPosition()); return; }   // right-click the background = zoom
}

//---------------------------------------------------------------- zoom
juce::File DonkBassEditor::settingsFile()
{
    return DonkBassProcessor::presetFolder().getParentDirectory().getChildFile ("settings.xml");
}

float DonkBassEditor::loadZoom()
{
    if (auto xml = juce::XmlDocument::parse (settingsFile()))
        return juce::jlimit (0.7f, 2.0f, (float) xml->getDoubleAttribute ("zoom", 1.0));
    return 1.0f;
}

void DonkBassEditor::saveZoom (float z)
{
    juce::XmlElement xml ("DONKBASS_SETTINGS");
    if (auto old = juce::XmlDocument::parse (settingsFile())) xml = *old;
    xml.setAttribute ("zoom", (double) z);
    xml.writeTo (settingsFile());
}

void DonkBassEditor::setScaleFactor (float newScale)
{
    hostScale = newScale;                                       // the host's (DPI) scale, our zoom goes on top
    juce::AudioProcessorEditor::setScaleFactor (hostScale * userZoom);
    invalidateBackgrounds();
}

void DonkBassEditor::applyZoom (float z, bool redrawNow)
{
    userZoom = juce::jlimit (0.7f, 2.0f, z);
    juce::AudioProcessorEditor::setScaleFactor (hostScale * userZoom);
    proc.apvts.state.setProperty ("uiZoom", userZoom, nullptr);           // saved with the project (never in presets)
    if (redrawNow) invalidateBackgrounds();                               // dragging: the old cache is stretched until release
    repaint();
}

//---------------------------------------------------------------- corner grip
void ZoomGrip::paint (juce::Graphics& g)
{
    // three short diagonal ridges, like a hardware grip
    const float w = (float) getWidth(), h = (float) getHeight();
    for (int i = 0; i < 4; ++i)
    {
        const float o = 4.0f + (float) i * 4.0f;
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawLine (w - o, h - 1.0f, w - 1.0f, h - o, 1.4f);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawLine (w - o - 1.0f, h - 1.0f, w - 1.0f, h - o - 1.0f, 0.8f);
    }
}

void ZoomGrip::mouseDown (const juce::MouseEvent& e)
{
    startZoom = ed.userZoom;
    startScreen = e.getScreenPosition();
}

void ZoomGrip::mouseDrag (const juce::MouseEvent& e)
{
    // screen-space drag (the window grows under the mouse, so local coordinates would feed back): new width / old width
    const auto d = e.getScreenPosition() - startScreen;
    const float baseW = 700.0f * startZoom * ed.hostScale, baseH = 428.0f * startZoom * ed.hostScale;
    const float k = 0.5f * ((baseW + (float) d.x) / baseW + (baseH + (float) d.y) / baseH);   // both directions count, ratio fixed
    ed.applyZoom (startZoom * k, false);
}

void ZoomGrip::mouseUp (const juce::MouseEvent&)
{
    ed.applyZoom (ed.userZoom, true);                                      // sharp again at the new size
    DonkBassEditor::saveZoom (ed.userZoom);                               // and the default for new windows
}

void DonkBassEditor::zoomMenu (juce::Point<int> at)
{
    // opened from a 1 px anchor inside the editor at the click point: scales with the plugin, opens at the mouse
    menuAnchor.setBounds (at.x, at.y, 1, 1);
    juce::PopupMenu m;
    m.setLookAndFeel (&laf);                                   // menus are their own windows: hand them the plugin's look
    m.addSectionHeader ("SIZE  (or drag the corner)");
    const float zs[5] = { 0.75f, 1.0f, 1.25f, 1.5f, 2.0f };
    for (int i = 0; i < 5; ++i)
        m.addItem (i + 1, juce::String (juce::roundToInt (zs[i] * 100.0f)) + " %", true, std::abs (userZoom - zs[i]) < 0.01f);
    juce::Component::SafePointer<DonkBassEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuAnchor), [safe, zs] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        safe->applyZoom (zs[r - 1]);
        saveZoom (zs[r - 1]);                                   // remembered for every new Donk Bass window
    });
}

void DonkBassEditor::timerCallback()
{
    // JUCE 8 renders plugin windows with Direct2D by default (GPU/driver memory). This UI is static artwork plus
    // a few small widgets, so the software renderer (index 0) is plenty. Harmless on JUCE 7.
    if (auto* peer = getPeer())
    {
        peer->setCurrentRenderingEngine (0);
        rendererFixed = true;
        repaint();
    }
    else if (++rendererTries > 200)
        rendererFixed = true;
    if (rendererFixed) stopTimer();
}

//---------------------------------------------------------------- layout
void DonkBassEditor::resized()
{
    // the layout is always 700 x 428; size is only ever the zoom (scale factor). If a host hands us extra pixels
    // (FL can, while the corner is dragged), snap back, or the bottom strip stretches.
    if (getWidth() != 700 || getHeight() != 428) { setSize (700, 428); return; }
    const int M = 16, W = getWidth();
    about.setBounds (getLocalBounds());

    // toolbar:  [preset browser][SAVE]   [  EASY  ][  ADV  ][  MORE  ][  FX  ]
    presetSelector.setBounds (24, 84, 220, 28);
    c ("btn_SAVE").setBounds (248, 84, 50, 28);
    for (int i = 0; i < kNumPages; ++i) pageTabs[i]->setBounds (312 + i * 93, 84, 90, 28);

    // header:  [plague doctor][title] ...... [ PLAY C5 | DRAG ] [ SUB | LEVEL ]
    // header plates sit on the tab grid below: PLAY over EASY, DRAG over ADV, SUB over MORE, LEVEL over FX
    const int gx = 312, gs = 93, gw = 90;                     // tab x, step, width
    playPlate = { gx, 9, gs + gw, 46 };
    doctor.setBounds (16, 0, 76, 72);                       // art at 18,12 72x72 (rises 10 px on hover): body cut at y 65, beak tip + hands over the tape
    c ("play").setBounds (gx + 6, playPlate.getY() + 8, gw - 9, 30);
    c ("export").setBounds (gx + gs + 3, playPlate.getY() + 8, gw - 9, 30);
    subPlate = { gx + 2 * gs, 9, gs + gw, 46 };
    c ("sub_on").setBounds (gx + 2 * gs + 6, subPlate.getY() + 8, gw - 9, 30);
    c ("sub_level").setBounds (gx + 3 * gs + 3, subPlate.getY() + 11, gw - 9, 24);

    // footer:  [A][B][A>B] [UNDO][REDO][RESET]  [ hint ............ ]  [OUTPUT][meter]
    footerPlate = { M, 377, W - 2 * M, 28 };
    abButtons[0]->setBounds (22, 380, 26, 22);
    abButtons[1]->setBounds (50, 380, 26, 22);
    abButtons[2]->setBounds (78, 380, 38, 22);
    c ("btn_UNDO").setBounds (122, 380, 44, 22);
    c ("btn_REDO").setBounds (168, 380, 44, 22);
    c ("btn_RESET").setBounds (214, 380, 44, 22);
    hint.setBounds (264, 379, 244, 24);
    c ("zoomgrip").setBounds (getWidth() - 21, getHeight() - 21, 18, 18);
    {   // the uamee logo in the bottom strip (same maths as the background): clickable
        const float tw = juce::GlyphArrangement::getStringWidth (ui::font (9.5f, true), "DONK BASS   BY");
        const float lh = 13.0f, lw = logoAspect * lh;
        const float x0 = ((float) getWidth() - (tw + 8.0f + lw)) * 0.5f, cy = 405.0f + (float) (getHeight() - 405) * 0.5f;
        logoLink.setBounds (juce::Rectangle<float> (x0 + tw + 8.0f, cy - lh * 0.5f, lw, lh).expanded (3.0f).toNearestInt());
    }   // the bottom-right corner (instead of a screw)
    c ("output").setBounds (514, 380, 92, 22);
    c ("meter").setBounds (610, 380, 68, 22);                // dosimeter

    // EASY: selectors (top left), live view (top right), six knobs (bottom)
    easyTop    = { M, 124, 340, 126 };
    scopePanel = { 366, 124, W - M - 366, 126 };
    easyKnobs  = { M, 256, W - 2 * M, 116 };
    // EASY top-left:  [CLASSIC|MODERN|HEAVY]  /  [<][ NEW DONK ][>][MORPH]  /  [OCT] under MORPH
    styleStrip->setBounds (22, 131, 326, 26);
    donkIt->setBounds (48, 160, 180, 50);
    c ("btn_<").setBounds (25, 173, 20, 24);                            // same size + look as the preset arrows
    c ("btn_>").setBounds (231, 173, 20, 24);
    c ("btn_MORPH").setBounds (260, 163, 88, 44);
    c ("octave").setBounds (262, 216, 86, 26);
    c ("weirdness").setBounds (22, 216, 232, 26);                       // under NEW DONK and its arrows
    c ("fxled").setBounds (pageTabs[FxPage]->getX() + 4, pageTabs[FxPage]->getY() + 7, 14, 14);
    scopeView->setBounds (scopePanel.reduced (5));
    const char* easyKeys[8] = { "easy_donk", "easy_tone", "easy_click", "easy_m1d", "easy_card", "easy_pitch", "easy_grit", "easy_wide" };
    const int kStep = (easyKnobs.getWidth() - 10) / 8;
    {   // label (17 px above the box) + knob (a square, the box's width, 6 px inset), centred in the plate as one block
        const int knobSide = kStep - 12, labelH = 17;
        const int blockH = labelH + 6 + knobSide;
        const int top = easyKnobs.getY() + (easyKnobs.getHeight() - blockH) / 2 + labelH;
        for (int i = 0; i < 8; ++i)
            c (easyKeys[i]).setBounds (easyKnobs.getX() + 5 + i * kStep, top, kStep, knobSide + 12);
    }

    // ADV: BASE / DONK / BODY / TONE / TONE op / CLICK / CLICK op, all flowing up into BASE
    const int colW = 340, stripH = 40, rowH = 22;
    const int stripY[kOps] = { 124, 192, 260, 328 }, rowY[3] = { 167, 235, 303 };
    for (int k = 0; k < kOps; ++k) strips[k] = { M, stripY[k], colW, stripH };
    for (int r = 0; r < 3; ++r) rows[r] = { M, rowY[r], colW, rowH };
    for (int op = 0; op < kOps; ++op)
    {
        const int sx = strips[op].getX(), sy = strips[op].getY();
        tabs[op]->setBounds (sx + 4, sy + 4, 74, 32);
        waves[op]->setBounds (sx + 82, sy + 14, 124, 23);
        ratios[op]->setBounds (sx + 210, sy + 14, 70, 23);
        c (DonkBassProcessor::opPrefix (op) + "fb").setBounds (sx + 284, sy + 15, 52, 21);
    }
    c ("donk").setBounds (rows[0].getX() + 82, rows[0].getY() + 1, 196, 20);
    c ("tame").setBounds (rows[0].getX() + 282, rows[0].getY() + 1, 54, 20);
    c ("tone").setBounds (rows[1].getX() + 82, rows[1].getY() + 1, 166, 20);
    c ("tone_route").setBounds (rows[1].getX() + 252, rows[1].getY() + 1, 84, 20);
    c ("click").setBounds (rows[2].getX() + 82, rows[2].getY() + 1, 110, 20);
    c ("click_fixed").setBounds (rows[2].getX() + 196, rows[2].getY() + 1, 52, 20);
    c ("click_route").setBounds (rows[2].getX() + 252, rows[2].getY() + 1, 84, 20);
    envPanel = { 366, 124, W - M - 366, 248 };
    for (int op = 0; op < kOps; ++op)
        envs[op]->setBounds (envPanel.getX() + 3, envPanel.getY() + 4, 312, EnvelopeView::kTitleH + 160 + EnvelopeView::kReadoutH);
    const char* tools[7] = { "env_sync", "shape0", "shape1", "shape2", "shape3", "copy", "paste" };
    for (int i = 0; i < 7; ++i)
        c (tools[i]).setBounds (envPanel.getX() + 3 + i * 45, envPanel.getY() + 204, 42, 20);
    for (int op = 0; op < kOps; ++op)                       // the shown operator's SOFT + START PHASE, under its envelope
    {
        const auto pre = DonkBassProcessor::opPrefix (op);
        if (op > 0) c (pre + "soft").setBounds (envPanel.getX() + 3, envPanel.getY() + 226, 186, 20);
        else        c ("trim").setBounds (envPanel.getX() + 3, envPanel.getY() + 226, 186, 20);
        c (pre + "phase").setBounds (envPanel.getX() + 193, envPanel.getY() + 226, 122, 20);
    }

    // MORE: PITCH | GLIDE | NOISE | FILTER | FEEL | FINE TUNE | UNISON
    morePlates[0] = { M, 124, 216, 84 };
    morePlates[1] = { M, 214, 216, 78 };
    morePlates[5] = { M, 298, 216, 74 };
    morePlates[2] = { 242, 124, 216, 248 };
    morePlates[3] = { 468, 124, 216, 84 };
    morePlates[4] = { 468, 214, 216, 78 };
    morePlates[6] = { 468, 298, 216, 74 };
    auto barAt = [] (juce::Rectangle<int> pl, int row) { return juce::Rectangle<int> (pl.getX() + 10, pl.getY() + 24 + row * 26, pl.getWidth() - 20, 22); };
    c ("pitch_amt").setBounds (barAt (morePlates[0], 0));
    c ("pitch_time").setBounds (barAt (morePlates[0], 1));
    c ("glide").setBounds (barAt (morePlates[1], 0));
    c ("legato").setBounds (barAt (morePlates[1], 1));
    c ("noise_level").setBounds (barAt (morePlates[5], 0));
    c ("noise_colour").setBounds (barAt (morePlates[5], 1));
    c ("noise_follow").setBounds (morePlates[5].getRight() - 112, morePlates[5].getY() + 4, 104, 17);
    c ("flt_cut").setBounds (barAt (morePlates[2], 0));
    c ("flt_res").setBounds (barAt (morePlates[2], 1));
    c ("flt_env").setBounds (barAt (morePlates[2], 2));
    c ("flt_dec").setBounds (barAt (morePlates[2], 3));
    {
        const auto pl = morePlates[2];
        const char* lfoIds[4] = { "lfo_div", "lfo_tone", "lfo_vib", "lfo_cut" };
        for (int i = 0; i < 4; ++i) c (lfoIds[i]).setBounds (pl.getX() + 10, pl.getY() + 146 + i * 24, pl.getWidth() - 20, 20);
    }
    c ("vel_bright").setBounds (barAt (morePlates[3], 0));
    c ("key_scale").setBounds (barAt (morePlates[3], 1));
    auto halfAt = [&] (juce::Rectangle<int> pl, int row, int col)     // two bars side by side
    {
        auto b = barAt (pl, row);
        const int hw = (b.getWidth() - 6) / 2;
        return b.withWidth (hw).withX (b.getX() + col * (hw + 6));
    };
    c ("car_fine").setBounds (halfAt (morePlates[4], 0, 0));
    c ("m1_fine").setBounds (halfAt (morePlates[4], 0, 1));
    c ("m2_fine").setBounds (halfAt (morePlates[4], 1, 0));
    c ("m3_fine").setBounds (halfAt (morePlates[4], 1, 1));
    c ("uni_on").setBounds (morePlates[6].getRight() - 60, morePlates[6].getY() + 4, 52, 17);   // in the title row, like NOISE FOLLOWS
    c ("uni_detune").setBounds (barAt (morePlates[6], 0));
    c ("uni_spread").setBounds (barAt (morePlates[6], 1));

    // FX: chain strip on top, the selected module's controls in one big panel
    fxStrip = { M, 124, W - 2 * M, 30 };
    fxPanel = { M, 160, W - 2 * M, 212 };
    layoutFxTabs();
    {
        for (int m = 0; m < DonkBassProcessor::kNumFx; ++m)
            c (DonkBassProcessor::fxOnId (m)).setBounds (fxPanel.getX() + 14, fxPanel.getY() + 13, 22, 22);   // header LED
        // knob rows (fxRows): fixed spots, the MIX-type knob alone on the right behind a divider
        for (const auto& row : fxRows())
        {
            const int n = (int) row.ids.size();
            const bool mix = n > 1 && isMixId (row.ids.back());
            const int nl = mix ? n - 1 : n;
            const int left = fxPanel.getX() + 10, right = fxPanel.getRight() - (mix ? 124 : 10), lw = right - left;
            const int kw = juce::jmin (94, lw / juce::jmax (1, nl));
            const int x0 = left + (lw - nl * kw) / 2, ky = fxPanel.getY() + 88;
            for (int k = 0; k < nl; ++k) c (row.ids[(size_t) k]).setBounds (x0 + k * kw, ky, kw, 96);
            if (mix) c (row.ids.back()).setBounds (fxPanel.getRight() - 10 - 110 + (110 - kw) / 2, ky, kw, 96);
        }
        c ("btn_+  ADD FX").setBounds (fxPanel.getCentreX() - 85, fxPanel.getCentreY() - 26, 170, 46);
        // selectors sit in the header, right side
        const int sx = fxPanel.getRight() - 14, sy = fxPanel.getY() + 12;   // inside the header bar
        c ("drv_type").setBounds (sx - 170, sy, 170, 24);
        c ("dly_div").setBounds  (sx - 130, sy, 130, 24);
        c ("dly_mode").setBounds (sx - 130 - 8 - 170, sy, 170, 24);
        c ("rv_mode").setBounds  (sx - 150, sy, 150, 24);
        c ("comp_mode").setBounds (sx - 150, sy, 150, 24);
        c ("fs_mode").setBounds  (sx - 170, sy, 170, 24);
        c ("fx_on").setBounds (M, 124, kChainX - M - 4, 30);
    }

    invalidateBackgrounds();                                   // layout changed: every page's picture is stale
}

void DonkBassEditor::invalidateBackgrounds()
{
    for (int i = 0; i < kNumPages; ++i)
    {
        bgDirty[i] = true;
        if (i != page) pageBg[i] = juce::Image();             // other pages: free the memory, redrawn when shown
    }
    renderBackground();
}

void DonkBassEditor::renderBackground()
{
    if (getWidth() <= 0 || envs[0] == nullptr) return;
    const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    const float scale = juce::jlimit (1.0f, 4.0f, (display != nullptr ? (float) display->scale : 1.0f) * userZoom);
    // Software image type, opaque 24-bit: never backed by GPU memory. Re-drawn only when the page changes.
    const int bw = (int) std::ceil ((float) getWidth() * scale), bh = (int) std::ceil ((float) getHeight() * scale);
    auto& background = pageBg[page];
    if (! background.isValid() || background.getWidth() != bw || background.getHeight() != bh)   // same size: reuse the memory
        background = juce::Image (juce::Image::RGB, bw, bh, false, juce::SoftwareImageType());
    bgDirty[page] = false;
    juce::Graphics g (background);
    g.addTransform (juce::AffineTransform::scale (scale));
    paintBackground (g);
}

void DonkBassEditor::paint (juce::Graphics& g)
{
    if (pageBg[page].isValid())
        g.drawImage (pageBg[page], getLocalBounds().toFloat());  // static layers are cached: cheap repaints
}

static void recessedPlate (juce::Graphics& g, juce::Rectangle<float> plate, int shadow)
{
    softShadowRect (g, plate, shadow, 4.0f, 0.65f, 3.0f);
    g.setColour (juce::Colour (0xff2e363b));
    g.fillRoundedRectangle (plate, 4.0f);
    g.setColour (ui::charcoal);
    g.drawRoundedRectangle (plate.reduced (0.5f), 4.0f, 1.2f);
    g.setColour (juce::Colour (0x18ffffff));
    g.drawHorizontalLine ((int) plate.getBottom() - 2, plate.getX() + 3, plate.getRight() - 3);
}

static void plateTitle (juce::Graphics& g, juce::Rectangle<int> plate, const juce::String& title)
{
    g.setFont (ui::font (11.5f, true));
    g.setColour (ui::lime);
    g.drawText (title, plate.getX() + 8, plate.getY() + 3, plate.getWidth() - 56, 18, juce::Justification::centredLeft);
}

// ---- radiation decor ------------------------------------------------------------------------------------------
static juce::String utf8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }
static const juce::Colour kStickerYellow (0xb08f8150);                     // faded, greyish mustard, a bit see-through

static juce::Path trefoilPath (float cx, float cy, float R, float angle = 0.0f)
{
    juce::Path p;
    for (int k = 0; k < 3; ++k)
    {
        const float c0 = juce::MathConstants<float>::pi + (float) k * juce::MathConstants<float>::twoPi / 3.0f;
        p.addPieSegment (cx - R, cy - R, 2.0f * R, 2.0f * R, c0 - juce::MathConstants<float>::pi / 6.0f,
                         c0 + juce::MathConstants<float>::pi / 6.0f, 0.32f);
    }
    p.addEllipse (cx - R * 0.2f, cy - R * 0.2f, R * 0.4f, R * 0.4f);
    p.applyTransform (juce::AffineTransform::rotation (angle, cx, cy));
    return p;
}

// Faded spray-stencil text (capital height h), a little overspray around it.
static void stencilText (juce::Graphics& g, const juce::String& text, float x, float y, float h, juce::Colour col, float angle = 0.0f)
{
    auto tf = ui::typeface (true);
   #if JUCE_MAJOR_VERSION >= 8
    juce::Font f = tf != nullptr ? juce::Font (juce::FontOptions (tf).withHeight (100.0f)) : ui::font (100.0f, true);
   #else
    juce::Font f = tf != nullptr ? juce::Font (tf).withHeight (100.0f) : ui::font (100.0f, true);
   #endif
    f = f.withExtraKerningFactor (0.12f);
    juce::GlyphArrangement ga;
    ga.addLineOfText (f, text, 0.0f, 0.0f);
    juce::Path p;
    ga.createPath (p);
    const auto b = p.getBounds();
    const float k = h / juce::jmax (1.0f, b.getHeight());
    p.applyTransform (juce::AffineTransform::translation (-b.getX(), -b.getY()).scaled (k).translated (x, y)
                          .rotated (angle, x, y));
    for (auto o : { juce::Point<float> (-0.7f, 0.3f), juce::Point<float> (0.6f, -0.4f), juce::Point<float> (0.2f, 0.7f) })
    {
        g.setColour (col.withMultipliedAlpha (0.25f));
        g.fillPath (p, juce::AffineTransform::translation (o));
    }
    g.setColour (col);
    g.fillPath (p);
}

// Round yellow trefoil sticker, a bit worn, one edge peeling.
static void trefoilSticker (juce::Graphics& g, float cx, float cy, float d, float angle)
{
    const auto r = juce::Rectangle<float> (cx - d * 0.5f, cy - d * 0.5f, d, d);
    g.setColour (juce::Colours::black.withAlpha (0.2f));
    g.fillEllipse (r.translated (0.0f, 1.0f));
    g.setColour (kStickerYellow);
    g.fillEllipse (r);
    g.setColour (juce::Colour (0xff15130f).withAlpha (0.75f));
    g.drawEllipse (r.reduced (1.2f), 1.0f);
    g.fillPath (trefoilPath (cx, cy, d * 0.36f, angle));
}

// Rectangular warning sticker: small trefoil + text, stuck on at a slight angle, its top-right corner lifting off.
static void warningSticker (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text)
{
    juce::Graphics::ScopedSaveState keepSticker (g);
    g.addTransform (juce::AffineTransform::rotation (-0.05f, r.getCentreX(), r.getCentreY()));
    const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight(), cs = h * 0.45f;
    juce::Path body;                                                    // the corner is missing: it's lifted
    body.startNewSubPath (x, y);
    body.lineTo (x + w - cs, y);
    body.lineTo (x + w, y + cs);
    body.lineTo (x + w, y + h);
    body.lineTo (x, y + h);
    body.closeSubPath();
    g.setColour (juce::Colours::black.withAlpha (0.2f));
    g.fillPath (body, juce::AffineTransform::translation (0.0f, 1.0f));
    g.setColour (kStickerYellow);
    g.fillPath (body);
    g.setColour (juce::Colour (0xff15130f).withAlpha (0.55f));
    g.strokePath (body, juce::PathStrokeType (0.8f));
    g.fillPath (trefoilPath (x + h * 0.62f, r.getCentreY(), h * 0.32f));
    stencilText (g, text, x + h * 1.2f, r.getCentreY() - h * 0.25f, h * 0.5f, juce::Colour (0xff15130f).withAlpha (0.7f));
    // the lifted corner: a shadow on the panel under it, the curled flap (its darker underside), a light edge
    juce::Path shade;
    shade.addQuadrilateral (x + w - cs, y, x + w, y + cs, x + w + 0.8f, y + cs * 0.4f, x + w - cs * 0.4f, y - 0.8f);
    g.setColour (juce::Colours::black.withAlpha (0.27f));
    g.fillPath (shade);
    juce::Path flap;
    flap.addTriangle (x + w - cs, y, x + w, y + cs, x + w - cs * 0.35f, y + cs * 0.35f);
    g.setColour (juce::Colour (0xd06e633d));
    g.fillPath (flap);
    g.setColour (juce::Colour (0x70c8be96));
    g.drawLine (x + w - cs, y, x + w, y + cs, 0.7f);
}

// The logo, TX81Z style: striped DOИK + B, hollow outlined ASS (Oswald glyph outlines), "FM DONK SYNTH" centred under it.
// Built from glyph outlines and scaled by their real bounds, so it sits exactly where it should at any zoom.
static void drawLogo (juce::Graphics& g, float x)
{
    auto textPath = [] (const juce::String& text, bool bold, float kerning)
    {
        auto tf = ui::typeface (bold);
       #if JUCE_MAJOR_VERSION >= 8
        juce::Font f (juce::FontOptions (tf).withHeight (100.0f));
       #else
        juce::Font f = juce::Font (tf).withHeight (100.0f);
       #endif
        f = f.withExtraKerningFactor (kerning);
        juce::GlyphArrangement ga;
        ga.addLineOfText (f, text, 0.0f, 0.0f);
        juce::Path p;
        ga.createPath (p);
        return p;
    };
    auto placed = [] (juce::Path p, float left, float top, float capH)        // scale so the capitals are capH tall
    {
        const auto b = p.getBounds();
        const float k = capH / juce::jmax (1.0f, b.getHeight());
        p.applyTransform (juce::AffineTransform::translation (-b.getX(), -b.getY()).scaled (k).translated (left, top));
        return p;
    };
    const float capH = 36.0f, top = 7.0f;
    auto donk = placed (textPath (juce::String (juce::CharPointer_UTF8 ("DO\xd0\x98K")), true, 0.02f), x, top, capH);   // DOИK
    auto bass = placed (textPath ("BASS", true, 0.02f), donk.getBounds().getRight() + capH * 0.30f, top, capH);
    juce::Path both;
    both.addPath (donk);
    both.addPath (bass);
    const float w = both.getBounds().getWidth();

    // The title itself, TX81Z style: DOИK (grey) and the B (lime) in 9 even horizontal stripes, "ASS" as a thin lime
    // outline (like the hollow "81"). Same Oswald letters, same place as before, so the tagline under it doesn't move.
    {
        // BASS split into B + ASS, from one glyph run so the spacing is the font's own; same transform as "bass" above
        juce::Path pB, pASS;
        {
            auto tf = ui::typeface (true);
           #if JUCE_MAJOR_VERSION >= 8
            juce::Font f (juce::FontOptions (tf).withHeight (100.0f));
           #else
            juce::Font f = juce::Font (tf).withHeight (100.0f);
           #endif
            f = f.withExtraKerningFactor (0.02f);
            juce::GlyphArrangement ga;
            ga.addLineOfText (f, "BASS", 0.0f, 0.0f);
            juce::Path all;
            for (int i = 0; i < ga.getNumGlyphs(); ++i)
            {
                juce::Path gp;
                ga.getGlyph (i).createPath (gp);
                (i == 0 ? pB : pASS).addPath (gp);
                all.addPath (gp);
            }
            const auto ab = all.getBounds(), target = bass.getBounds();
            const float k = target.getHeight() / juce::jmax (1.0f, ab.getHeight());
            const auto t = juce::AffineTransform::translation (-ab.getX(), -ab.getY()).scaled (k).translated (target.getX(), target.getY());
            pB.applyTransform (t);
            pASS.applyTransform (t);
        }
        juce::Path stripes;                                                    // 9 even bands over the capitals
        const float band = capH / 9.0f;
        for (int i = 0; i < 9; ++i) stripes.addRectangle (x - 4.0f, top + (float) i * band, w + 8.0f, band * 0.75f);
        juce::Path solid;                                                      // the striped letters
        solid.addPath (donk);
        solid.addPath (pB);
        {   // soft shadow, striped too
            juce::Graphics::ScopedSaveState keepShadow (g);
            g.reduceClipRegion (stripes, juce::AffineTransform::translation (1.5f, 1.5f));
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.fillPath (solid, juce::AffineTransform::translation (1.5f, 1.5f));
        }
        {
            juce::Graphics::ScopedSaveState keepStripes (g);
            g.reduceClipRegion (stripes);
            g.setColour (juce::Colour (0xffdfe5e7));
            g.fillPath (donk);
            g.setColour (ui::lime);
            g.fillPath (pB);
        }
        // ASS: one even outline traced along the letter shapes (no gaps), a much lighter shadow so it stays crisp
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        g.strokePath (pASS, juce::PathStrokeType (1.0f, juce::PathStrokeType::curved), juce::AffineTransform::translation (1.0f, 1.0f));
        g.setColour (ui::lime);
        g.strokePath (pASS, juce::PathStrokeType (1.0f, juce::PathStrokeType::curved));
    }

    // tagline, spaced capitals, centred under the title
    auto tag = textPath ("FM DONK SYNTH", false, 0.32f);
    const auto tb = tag.getBounds();
    const float tagH = 8.5f, tagW = tb.getWidth() * tagH / juce::jmax (1.0f, tb.getHeight());
    tag = placed (tag, x + (w - tagW) * 0.5f, top + capH + 6.0f, tagH);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillPath (tag, juce::AffineTransform::translation (0.0f, 1.0f));
    g.setColour (juce::Colour (0xffa3aeb3));
    g.fillPath (tag);
}

void DonkBassEditor::paintBackground (juce::Graphics& g)
{
    const int Wi = getWidth(), Hi = getHeight();
    const float W = (float) Wi, H = (float) Hi;

    g.setGradientFill (juce::ColourGradient (ui::bgTop, 0.0f, 0.0f, ui::bgBottom, 0.0f, H, false));
    g.fillAll();

    // concrete wall panels: tar-sealed joints under the toolbar and above the footer
    drawSeam (g, false, 121.0f, 0.0f, W, 78);
    drawSeam (g, false, 374.0f, 0.0f, W, 79);
    if (page == Adv || page == Easy) drawSeam (g, true, 361.0f, 124.0f, page == Easy ? 252.0f : 370.0f, 80);

    // header strip
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a666c), 0.0f, 0.0f, juce::Colour (0xff3f494f), 0.0f, 64.0f, false));
    g.fillRect (0, 0, Wi, 64);
    g.setColour (ui::charcoal);
    g.drawHorizontalLine (64, 0.0f, W);

    // hazard tape under the header
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (juce::Rectangle<int> (0, 65, Wi, 7));
        g.setColour (juce::Colour (0xff101315));
        g.fillRect (0, 65, Wi, 7);
        g.setColour (ui::lime.withAlpha (0.88f));
        for (float sx = -12.0f; sx < W + 12.0f; sx += 16.0f)
        {
            juce::Path stripe;
            stripe.startNewSubPath (sx, 72.0f); stripe.lineTo (sx + 8.0f, 72.0f);
            stripe.lineTo (sx + 15.0f, 65.0f);  stripe.lineTo (sx + 7.0f, 65.0f);
            stripe.closeSubPath();
            g.fillPath (stripe);
        }
    }
    g.setGradientFill (juce::ColourGradient (juce::Colour (0x77000000), 0.0f, 72.0f, juce::Colour (0x00000000), 0.0f, 90.0f, false));
    g.fillRect (0, 72, Wi, 18);
    {   // scuffed hazard tape + water stains below it
        juce::Random wear (5);
        for (int i = 0; i < 60; ++i)
        {
            g.setColour (wear.nextBool() ? juce::Colour (0xff101315) : juce::Colour (0xff3f494f).withAlpha (0.8f));
            g.fillRect (wear.nextFloat() * W, 65.0f + wear.nextFloat() * 7.0f, 1.0f + wear.nextFloat() * 4.0f, 1.0f + wear.nextFloat() * 2.0f);
        }
        drawRustStreaks (g, 0.0f, W, 72.0f, 26, 13.0f, 41);
    }

    if (! dust.isValid() || dust.getWidth() != Wi * 2 || dust.getHeight() != Hi * 2)   // grime over the chrome, under the
    {                                                                                    // controls: drawn once, then reused
        dust = juce::Image (juce::Image::ARGB, Wi * 2, Hi * 2, true, juce::SoftwareImageType());
        juce::Graphics dg (dust);
        dg.addTransform (juce::AffineTransform::scale (2.0f));
        drawGrime (dg, Wi, Hi);
    }
    g.drawImage (dust, juce::Rectangle<float> (0.0f, 0.0f, W, H));

    // toolbar plate, SUB plate, footer plate
    recessedPlate (g, { 16.0f, 80.0f, W - 32.0f, 36.0f }, 8);
    recessedPlate (g, subPlate.toFloat(), 6);
    recessedPlate (g, playPlate.toFloat(), 6);
    recessedPlate (g, footerPlate.toFloat(), 8);
    {   // thin dividers between the toolbar groups
        g.setColour (ui::charcoal.withAlpha (0.8f));
        g.fillRect (305.0f, 86.0f, 1.0f, 24.0f);
        for (int x : { 119, 215, 511 }) g.fillRect ((float) x, 382.0f, 1.0f, 18.0f);
    }

    // ---------------- page content
    if (page == Easy)
    {
        recessedPlate (g, easyTop.toFloat(), 10);
        recessedPlate (g, scopePanel.toFloat(), 10);
        recessedPlate (g, easyKnobs.toFloat(), 10);
        drawRustStreaks (g, (float) easyTop.getX(), (float) easyTop.getRight(), (float) easyTop.getBottom(), 5, 4.0f, 55);
    }
    else if (page == Adv)
    {
        for (int k = 0; k < kOps; ++k)
        {
            const auto st = strips[k].toFloat();
            recessedPlate (g, st, 8);
            g.setFont (ui::font (8.0f, true));
            g.setColour (ui::dim.withAlpha (0.8f));
            g.drawText ("WAVE",     (int) st.getX() + 82,  (int) st.getY() + 2, 124, 11, juce::Justification::centred);
            g.drawText ("RATIO",    (int) st.getX() + 210, (int) st.getY() + 2, 70,  11, juce::Justification::centred);
            g.drawText ("FEEDBACK", (int) st.getX() + 284, (int) st.getY() + 2, 52,  11, juce::Justification::centred);
        }
        const char* fromNames[3] = { "MOD 1", "MOD 2", "MOD 3" };
        const char* toNames[3]   = { "BASE", "MOD 1", "ROUTE" };
        for (int r = 0; r < 3; ++r)                           // arrows: everything flows up
        {
            const auto row = rows[r].toFloat();
            const float cx = row.getX() + 41.0f;
            const float y0 = row.getY() - 3.0f, y1 = row.getBottom() + 3.0f;
            g.setColour (ui::lime.withAlpha (0.7f));
            g.fillRect (cx - 1.0f, y0, 2.0f, y1 - y0);
            juce::Path tri;
            tri.addTriangle (cx - 5.0f, y0 + 7.0f, cx + 5.0f, y0 + 7.0f, cx, y0);
            g.fillPath (tri);
            g.setFont (ui::font (8.0f, true));
            g.setColour (ui::dim.withAlpha (0.75f));
            g.drawText (fromNames[r], (int) cx - 40, (int) row.getY() + 11, 33, 10, juce::Justification::centredRight);
            g.drawText (juce::String ("> ") + toNames[r], (int) cx + 6, (int) row.getY() + 1, 34, 10, juce::Justification::centredLeft);
        }
        const auto ep = envPanel.toFloat();
        recessedPlate (g, ep, 10);
        softShadowRect (g, envs[0]->getBounds().toFloat().withTrimmedTop ((float) EnvelopeView::kTitleH)
                              .withTrimmedBottom ((float) EnvelopeView::kReadoutH), 10, 3.0f, 0.8f, 4.0f);
        drawRustStreaks (g, (float) envPanel.getX(), (float) envPanel.getRight(), (float) envPanel.getBottom(), 7, 4.0f, 51);
    }
    else if (page == More)
    {
        const char* titles[7] = { "PITCH DROP  (BOING)", "GLIDE", "FILTER + LFO", "PLAY FEEL", "FINE TUNE", "NOISE", "UNISON" };
        for (int i = 0; i < 7; ++i)
        {
            recessedPlate (g, morePlates[i].toFloat(), 8);
            plateTitle (g, morePlates[i], titles[i]);
        }
        g.setFont (ui::font (9.0f, true));
        g.setColour (ui::dim);
        g.drawText ("LFO  (in time with the song, restarts every note)", morePlates[2].getX() + 12, morePlates[2].getY() + 128,
                    morePlates[2].getWidth() - 20, 14, juce::Justification::centredLeft);
    }
    else if (page == FxPage)
    {
        const int n = (int) proc.getFxChain().size();
        recessedPlate (g, fxStrip.toFloat().expanded (2.0f, 2.0f), 8);
        {   // signal line: from the FX switch through every unit to OUT (the units sit on top of it)
            const float ly = (float) fxStrip.getCentreY();
            g.setColour (ui::lime.withAlpha (0.35f));
            g.fillRect ((float) kChainX - 6.0f, ly - 0.75f, (float) fxStrip.getRight() - 34.0f - ((float) kChainX - 6.0f), 1.5f);
            const auto out = juce::Rectangle<float> ((float) fxStrip.getRight() - 32.0f, (float) fxStrip.getY() + 3.0f, 28.0f, (float) fxStrip.getHeight() - 6.0f);
            g.setColour (juce::Colour (0xff212629));
            g.fillRoundedRectangle (out, 3.0f);
            g.setColour (ui::charcoal);
            g.drawRoundedRectangle (out.reduced (0.5f), 3.0f, 1.0f);
            g.setFont (ui::font (8.5f, true));
            g.setColour (ui::dim);
            g.drawText ("OUT", out.toNearestInt(), juce::Justification::centred);
        }
        recessedPlate (g, fxPanel.toFloat(), 10);
        if (shownFx >= 0 && n > 0)
        {
            // header bar: LED (a component), name, description; the selectors (components) sit on its right
            const auto hb = juce::Rectangle<float> ((float) fxPanel.getX() + 8.0f, (float) fxPanel.getY() + 8.0f, (float) fxPanel.getWidth() - 16.0f, 32.0f);
            g.setColour (juce::Colour (0xff242b2f));
            g.fillRoundedRectangle (hb, 3.0f);
            g.setColour (ui::charcoal);
            g.drawRoundedRectangle (hb.reduced (0.5f), 3.0f, 1.0f);
            g.setColour (fxColour (shownFx).withAlpha (0.8f));                // colour code: a strip along the bottom of the bar
            g.fillRoundedRectangle (hb.getX() + 4.0f, hb.getBottom() - 3.0f, hb.getWidth() - 8.0f, 1.5f, 0.75f);
            drawFxIcon (g, shownFx, { hb.getX() + 34.0f, hb.getCentreY() - 8.0f, 16.0f, 16.0f }, fxColour (shownFx));
            const juce::String nm (DonkBassProcessor::kFxNames[shownFx]);
            const auto nf = ui::font (16.0f, true);
            const int nx = (int) hb.getX() + 56;
            g.setFont (nf);
            g.setColour (ui::lime);
            g.drawText (nm, nx, (int) hb.getY(), 200, (int) hb.getHeight(), juce::Justification::centredLeft);
            g.setFont (ui::font (9.5f, false));
            g.setColour (ui::dim);
            g.drawText (kFxDesc[shownFx], nx + (int) juce::GlyphArrangement::getStringWidth (nf, nm) + 10, (int) hb.getY() + 1,
                        200, (int) hb.getHeight(), juce::Justification::centredLeft);
            // knob groups + the MIX divider (positions come from the laid-out knobs)
            const bool ott = shownFx == 1 && proc.apvts.getParameter ("comp_mode")->getValue() > 0.5f;
            const auto& row = fxRows()[(size_t) (ott ? 13 : shownFx)];
            const int nk = (int) row.ids.size();
            if (nk > 1 && isMixId (row.ids.back()))
            {
                const float dx = (float) fxPanel.getRight() - 124.0f;
                g.setColour (ui::charcoal.withAlpha (0.9f));
                g.fillRect (dx, (float) fxPanel.getY() + 58.0f, 1.0f, 136.0f);
                g.setColour (juce::Colours::white.withAlpha (0.05f));
                g.fillRect (dx + 1.0f, (float) fxPanel.getY() + 58.0f, 1.0f, 136.0f);
            }
            int k = 0;
            for (const auto& grp : row.groups)
            {
                if (k + grp.count > nk) break;
                const auto r0 = c (row.ids[(size_t) k]).getBounds(), r1 = c (row.ids[(size_t) (k + grp.count - 1)]).getBounds();
                const float x0 = (float) r0.getX() + 8.0f, x1 = (float) r1.getRight() - 8.0f, gy = (float) fxPanel.getY() + 50.0f;
                g.setFont (ui::font (8.5f, true));
                g.setColour (ui::dim);
                g.drawText (grp.title, juce::Rectangle<float> (x0, gy, x1 - x0, 11.0f).toNearestInt(), juce::Justification::centred);
                g.setColour (ui::dim.withAlpha (0.35f));
                g.fillRect (x0, gy + 13.0f, x1 - x0, 1.0f);
                k += grp.count;
            }
        }
    }

    // radiation decor (under the grime, so it's as dirty as the rest)
    {
        const juce::Colour stencil (0xff15191b);
        // bottom strip, left and right of the credit: a trefoil sticker + REACTOR 4, a DANGER RADIATION sticker + plant number
        trefoilSticker (g, 34.0f, 416.5f, 15.0f, 0.2f);
        stencilText (g, utf8 ("\xd0\xa0\xd0\x95\xd0\x90\xd0\x9a\xd0\xa2\xd0\x9e\xd0\xa0\x20\x34"), 48.0f, 412.0f, 8.5f,
                     stencil.withAlpha (0.45f));
        warningSticker (g, { 476.0f, 409.5f, 104.0f, 14.0f },
                        utf8 ("\xd0\x9e\xd0\x9f\xd0\x90\xd0\xa1\xd0\x9d\xd0\x9e\x20\xd0\xa0\xd0\x90\xd0\x94\xd0\x98\xd0\x90\xd0\xa6\xd0\x98\xd0\xaf"));
        stencilText (g, utf8 ("\xd0\xa7\xd0\x90\xd0\xad\xd0\xa1\x2d\x31\x39\x38\x36\x20\xe2\x84\x96\x34\x34\x31\x37"),
                     588.0f, 412.5f, 7.5f, stencil.withAlpha (0.4f));
    }

    // grime over the panel and the plates (subtle)
    g.drawImage (grimeOverlay (grime, Wi, Hi), juce::Rectangle<float> (0.0f, 0.0f, W, H));
    drawWearSplotches (g, W, H);                                     // more rust + grime splotches

    // knob labels (the big DONK BASS page knobs get bigger labels)
    for (auto& kl : knobLabels)
    {
        if ((kl.page != Always && kl.page != page) || ! isShown (kl.comp)) continue;
        const auto kb = kl.comp->getBounds();
        const bool big = kl.page == Easy;
        g.setFont (ui::font (big ? 13.0f : 11.0f, true));
        g.setColour (ui::lime);
        g.drawText (kl.text, kb.getX(), kb.getY() - (big ? 17 : 15), kb.getWidth(), big ? 16 : 14, juce::Justification::centred);
    }

    drawCrack (g, 1.0f, 372.0f, -0.75f, 26.0f, 101, 0);
    drawCrack (g, W * 0.575f, 0.0f, 1.75f, 52.0f, 303, 0);
    // something leaking: a faint lime glow along the hazard tape and out of the bottom-left crack
    g.setGradientFill (juce::ColourGradient (ui::lime.withAlpha (0.10f), 0.0f, 68.5f, ui::lime.withAlpha (0.0f), 0.0f, 61.0f, false));
    g.fillRect (0.0f, 61.0f, W, 7.5f);
    g.setGradientFill (juce::ColourGradient (ui::lime.withAlpha (0.10f), 0.0f, 68.5f, ui::lime.withAlpha (0.0f), 0.0f, 77.0f, false));
    g.fillRect (0.0f, 69.0f, W, 8.0f);
    for (auto pt : { juce::Point<float> (10.0f, 366.0f) })                    // (the header crack by DRAG.wav: no glow)
    {
        g.setGradientFill (juce::ColourGradient (ui::lime.withAlpha (0.13f), pt, ui::lime.withAlpha (0.0f), pt.translated (22.0f, 0.0f), true));
        g.fillEllipse (pt.x - 22.0f, pt.y - 22.0f, 44.0f, 44.0f);
    }

    // logo + title, centred on the header's centre line (y = 32)
    if (ui::typeface (true) != nullptr)
        drawLogo (g, 92.0f);                                    // Oswald logo, drawn in code: sharp at every zoom
    else
    {
        g.setFont (ui::font (31.0f, true));
        g.setColour (ui::light);
        g.drawText ("DONK BASS", 92, 8, 280, 48, juce::Justification::centredLeft);
    }

    // credit line along the bottom edge
    g.setColour (ui::dim.withAlpha (0.5f));
    g.setFont (ui::font (9.5f, true));
    {   // "DONK BASS  BY  [uamee logo]", dead centre of the bottom strip, the logo tinted like the text
        const juce::String txt ("DONK BASS   BY");
        const auto f = ui::font (9.5f, true);
        const float tw = juce::GlyphArrangement::getStringWidth (f, txt);
        const auto logo = loadAsset (BinaryData::uamee_logo_png, (size_t) BinaryData::uamee_logo_pngSize);
        const float lh = 13.0f, lw = logo.isValid() ? (float) logo.getWidth() * lh / (float) logo.getHeight() : 0.0f;
        const float total = tw + 8.0f + lw, x0 = ((float) Wi - total) * 0.5f, cy = 405.0f + (float) (Hi - 405) * 0.5f;
        g.setFont (f);
        g.drawText (txt, juce::Rectangle<float> (x0, cy - 7.0f, tw + 2.0f, 14.0f), juce::Justification::centredLeft);
        if (logo.isValid())
            g.drawImage (logo, juce::Rectangle<float> (x0 + tw + 8.0f, cy - lh * 0.5f, lw, lh), juce::RectanglePlacement::stretchToFit, true);
    }

    // screws: window corners
    drawRustyScrew (g, 11.0f, 11.0f, 5.0f, 0.5f, false, false);
    drawRustyScrew (g, W - 11.0f, 11.0f, 5.0f, 2.1f, true, false);
    drawRustyScrew (g, 11.0f, H - 11.0f, 5.0f, 0.6f, false, true);
    // (bottom-right corner: the resize grip sits where that screw was)
}
