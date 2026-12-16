#include "PluginEditor.h"
#include <BinaryData.h>          // credit logo, fonts, factory presets, embedded by CMake (juce_add_binary_data)

// ROUTING helpers (the ALGORITHM cables), used by ADVANCED and its overlay
namespace
{
    const char* const kRtNames[5] = { "BASE", "BODY", "TONE", "CLICK", "OUT" };

    int routingNow (DonkBassProcessor& p)
    {
        auto gi = [&p] (const char* id) { return (int) std::lround (p.apvts.getRawParameterValue (id)->load()); };
        return routing::effective (gi ("routing"), gi ("algorithm"), gi ("tone_route"), gi ("click_route"));
    }

    void setIntParam (DonkBassProcessor& p, const char* id, int v)
    {
        auto* prm = p.apvts.getParameter (id);
        const float nv = prm->convertTo0to1 ((float) v);
        if (std::abs (nv - prm->getValue()) < 1.0e-7f) return;
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (nv);
        prm->endChangeGesture();
    }

    // cables + where the blocks sit, one undo step
    void setRoutingAndLayout (DonkBassProcessor& p, int m, int layout)
    {
        p.undo.beginNewTransaction ("Algorithm");
        setIntParam (p, "routing", (m | donk::kRtOn) & donk::kRtMax);
        setIntParam (p, "rt_layout", layout);
    }

    // INIT: the default routing (the classic stack) and its layout
    void initRouting (DonkBassProcessor& p)
    {
        p.undo.beginNewTransaction ("Algorithm INIT");
        for (auto* id : { "routing", "algorithm", "tone_route", "click_route", "rt_layout" }) setIntParam (p, id, 0);
    }
}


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

    // the 80s CRT screen filter over a screen: scanlines, a dark vignette to the corners, a faint glass reflection, bezel
    void crtScreenFilter (juce::Graphics& g, juce::Rectangle<float> w)
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path tube;
        tube.addRoundedRectangle (w.reduced (1.0f), 3.0f);
        g.reduceClipRegion (tube);
        g.setColour (juce::Colours::black.withAlpha (0.28f));
        for (float y = w.getY() + 1.0f; y < w.getBottom(); y += 2.0f)
            g.fillRect (w.getX(), y, w.getWidth(), 0.8f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), w.getCentreX(), w.getCentreY(),
                                                 juce::Colours::black.withAlpha (0.4f), w.getX(), w.getY(), true));
        g.fillRect (w);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.05f), 0.0f, w.getY(),
                                                 juce::Colours::white.withAlpha (0.0f), 0.0f, w.getY() + w.getHeight() * 0.35f, false));
        g.fillRect (w.withHeight (w.getHeight() * 0.35f));
        g.setColour (juce::Colour (0xff050606));                           // the bezel
        g.drawRoundedRectangle (w.reduced (0.5f), 3.0f, 1.6f);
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

    // SERIOUS: black rubber keys, like old rack gear. Lit = a small lime LED in the corner, not a glow.
    void seriousLed (juce::Graphics& g, juce::Rectangle<float> b, bool lit)
    {
        const float d = juce::jlimit (3.0f, 4.5f, b.getHeight() * 0.16f);
        const juce::Point<float> c (b.getX() + 4.0f + d * 0.5f, b.getY() + 4.0f + d * 0.5f);
        if (lit)
        {
            g.setColour (ui::lime.withAlpha (0.22f));
            g.fillEllipse (c.x - d, c.y - d, d * 2.0f, d * 2.0f);
        }
        g.setColour (lit ? ui::lime : juce::Colour (0xff0a0b0b));          // off: a blank black LED
        g.fillEllipse (c.x - d * 0.5f, c.y - d * 0.5f, d, d);
        g.setColour (juce::Colours::white.withAlpha (lit ? 0.0f : 0.08f));
        g.drawEllipse (c.x - d * 0.5f, c.y - d * 0.5f, d, d, 0.6f);
    }

    // SERIOUS: a strip of brushed aluminium (dark, satin): a soft shade, fine horizontal grain, a lighter band
    void brushedMetal (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour base, float corner, int seed)
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip;
        clip.addRoundedRectangle (r, corner);
        g.reduceClipRegion (clip);
        g.setGradientFill (juce::ColourGradient (base.brighter (0.18f), 0.0f, r.getY(), base.darker (0.25f), 0.0f, r.getBottom(), false));
        g.fillRect (r);
        juce::Random rnd (seed);
        for (float y = r.getY(); y < r.getBottom(); y += 0.7f)
        {
            const float x0 = r.getX() + rnd.nextFloat() * r.getWidth() * 0.3f, x1 = r.getRight() - rnd.nextFloat() * r.getWidth() * 0.3f;
            g.setColour ((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.02f + 0.05f * rnd.nextFloat()));
            g.fillRect (x0, y, x1 - x0, 0.5f);
        }
        juce::ColourGradient band (juce::Colours::white.withAlpha (0.0f), r.getX(), 0.0f, juce::Colours::white.withAlpha (0.0f), r.getRight(), 0.0f, false);
        band.addColour (0.42, juce::Colours::white.withAlpha (0.07f));    // a soft sheen across it
        g.setGradientFill (band);
        g.fillRect (r);
    }

    // SERIOUS rubber key wear: the same for a key every redraw (seeded by where it sits), different from key to key
    void paintRaisedSerious (juce::Graphics& g, juce::Rectangle<float> b, bool highlighted)
    {   // a plain matte black key: rounded corners, a gentle top-to-bottom shade, a thin dark border, a small soft shadow
        const float r = juce::jmin (5.0f, b.getHeight() * 0.3f);
        softShadowRect (g, b, 2, r, 0.5f, 1.0f);
        const float lift = highlighted ? 0.07f : 0.0f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c2f31).brighter (lift), 0.0f, b.getY(),
                                                 juce::Colour (0xff17191b).brighter (lift), 0.0f, b.getBottom(), false));
        g.fillRoundedRectangle (b, r);
        g.setColour (highlighted ? ui::lime.withAlpha (0.3f) : juce::Colour (0xff060707));
        g.drawRoundedRectangle (b, r, 1.0f);
    }

    void paintRaised (juce::Graphics& g, juce::Rectangle<float> b, bool highlighted)
    {
        if (ui::serious) { paintRaisedSerious (g, b, highlighted); return; }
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
        if (ui::serious)
        {   // a rubber key pushed in: the gradient turns round (dark top, a touch lighter bottom), no LED here
            const float r = juce::jmin (5.0f, b.getHeight() * 0.3f);      // pushed in: just darker
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0f1112), 0.0f, b.getY(),
                                                     juce::Colour (0xff1a1c1e), 0.0f, b.getBottom(), false));
            g.fillRoundedRectangle (b, r);
            g.setColour (juce::Colour (0xff060707));
            g.drawRoundedRectangle (b, r, 1.0f);
            juce::ignoreUnused (accent, glow);
            return;
        }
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
        if (at < 1.0f && ! ui::serious)
        {
            const float from = (float) slider.getProperties().getWithDefault ("animFrom", pos);
            const float u = at - 1.0f, c1 = 1.4f, c3 = c1 + 1.0f;
            const float e = 1.0f + c3 * u * u * u + c1 * u * u;               // springy: overshoots a little, settles
            const bool movedHere = std::abs (pos - from) > 0.004f;
            pos = from + (pos - from) * e;
            if (movedHere && (bool) slider.getProperties().getWithDefault ("jiggle", false))   // MORPH: a short, small wobble on top
                pos += 0.03f * std::sin (at * 18.85f) * (1.0f - at);
            pos = juce::jlimit (-0.04f, 1.04f, pos);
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
    const float glowIn = (float) slider.getProperties().getWithDefault ("glow", 0.0f);   // 0..1, set by GlowOnMouse
    // SERIOUS: a much fainter halo while held, and nothing inside the knob lights up
    const float glow = ui::serious ? glowIn * 0.3f : glowIn;          // halos round the arc / the knob
    const float inGlow = ui::serious ? 0.0f : glowIn;                  // the cap, rim, pointer and value turning lime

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
    const float flash = ui::serious ? 0.0f : (float) slider.getProperties().getWithDefault ("flash", 0.0f);   // NEW DONK & co
    {
    if (ui::serious)
    {   // SERIOUS: five little dots round the knob (0 / 25 / 50 / 75 / 100 %)
        for (int d = 0; d <= 4; ++d)
        {
            const float an = startAngle + (endAngle - startAngle) * (float) d * 0.25f, rr = arcR + 5.0f;
            g.setColour (ui::dim.withAlpha (0.6f));
            g.fillEllipse (c.x + std::sin (an) * rr - 1.2f, c.y - std::cos (an) * rr - 1.2f, 2.4f, 2.4f);
        }
    }
    // the flat knob (every look): one soft shadow, a gentle shade, a thin rim, a dot pointer
    const float lift = 0.12f * inGlow + 0.3f * flash;                  // held: a touch brighter; NEW DONK: a flash
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff434b50).brighter (lift).interpolatedWith (ui::lime, 0.25f * flash), c.x, c.y - bodyR,
                                             juce::Colour (0xff30373b).brighter (lift), c.x, c.y + bodyR, false));
    g.fillEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2, bodyR * 2);
    g.setColour (ui::charcoal);                                       // the rim never turns green (the user's call)
    g.drawEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2, bodyR * 2, 1.0f);
    }

    // pointer: a dot near the rim
    const float dotR = juce::jmax (1.8f, bodyR * 0.09f), dotAt = bodyR - dotR - 3.0f;
    {
        g.setColour (ui::light.interpolatedWith (ui::lime, inGlow));
        g.fillEllipse (c.x + std::sin (angle) * dotAt - dotR, c.y - std::cos (angle) * dotAt - dotR, dotR * 2.0f, dotR * 2.0f);
    }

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
    const auto txtCol = ui::light, dimCol = ui::dim;
    g.setColour (txtCol.withAlpha (0.92f).interpolatedWith (ui::lime, inGlow));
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
        g.setColour (dimCol.interpolatedWith (ui::lime, inGlow));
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
    if (ui::serious)
    {
        const bool tab = (bool) button.getProperties().getWithDefault ("tab", false);
        if (tab)
        {   // page tabs: no LED; the open page gets a thin lime stripe along its bottom
            if (on)
            {
                g.setColour (ui::lime.withAlpha (0.85f));
                g.fillRoundedRectangle (b.getCentreX() - b.getWidth() * 0.3f, b.getBottom() - 4.0f, b.getWidth() * 0.6f, 1.6f, 0.8f);
            }
        }
        else if (button.getClickingTogglesState() || (bool) button.getProperties().getWithDefault ("latch", false))
            seriousLed (g, b, on);                                        // latching switch: lime when on, a blank black LED when off
    }
}

void DonkLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool down)
{
    const bool off = (bool) button.getProperties().getWithDefault ("off", false);   // e.g. the FX tab while the FX are off
    g.setColour (off ? ui::dim.withAlpha (0.55f)
                     : ! button.isEnabled() ? ui::dim.withAlpha (0.35f) : (button.getToggleState() || down) ? ui::lime : ui::light);
    const bool isTab = (bool) button.getProperties().getWithDefault ("tab", false);
    const float peelT = (float) button.getProperties().getWithDefault ("tapePeel", -1.0f);   // >= 0: the tape is coming off
    const float slapT = (float) button.getProperties().getWithDefault ("tapeSlap", 1.0f);    // < 1: the tape is going on
    const bool taped = isTab && ((bool) button.getProperties().getWithDefault ("locked", false) || (peelT >= 0.0f && ! ui::serious));
    const auto text = button.getProperties().getWithDefault ("label", button.getButtonText()).toString();   // shown label
    if (button.getProperties().contains ("radAngle") && ! ui::serious)
    {   // MORPH DONK: the radiation symbol behind the text (faint and dark, a little lime on hover / when fried; a quarter
        // turn on every morph). Angle + animation come from the editor's RadiationSpinner.
        const auto& pr = button.getProperties();
        const float ang = (float) pr.getWithDefault ("radAngle", 0.0f), a = (float) pr.getWithDefault ("radFx", 0.0f);
        const float charge = (float) pr.getWithDefault ("radCharge", 0.0f);
        const auto b = button.getLocalBounds().toFloat().reduced (6.0f, 4.0f);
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
        const float lit = (button.isOver() || down) ? 1.0f : 0.0f;
        juce::Graphics::ScopedSaveState keepTextColour (g);
        g.setColour (juce::Colour (0xff353e43).withAlpha (0.55f).interpolatedWith (ui::lime.withAlpha (0.28f),
                     juce::jmin (1.0f, 0.6f * lit + 0.4f * a + 0.35f * charge)));
        g.fillPath (tre);
    }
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
    if (taped && ui::serious)
    {   // SERIOUS: a plain flat label over the name, no tape
        const auto f = ui::font (9.5f, true);
        const float w = juce::GlyphArrangement::getStringWidth (f, "LOCKED") + 16.0f, h = 15.0f;
        const juce::Rectangle<float> r ((float) button.getWidth() * 0.5f - w * 0.5f, (float) button.getHeight() * 0.5f - h * 0.5f + 1.0f, w, h);
        g.setColour (juce::Colour (0xff151617));
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (juce::Colour (0xff6a6e70));
        g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);
        g.setFont (f);
        g.setColour (juce::Colour (0xffb8bdbf));
        g.drawText ("LOCKED", r.toNearestInt(), juce::Justification::centred);
    }
    else if (taped)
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
        // slapped on (drops in big + tilted, squashes flat) / peeled off (lifts, flicks away, fades)
        float sc = 1.0f, sx = 1.0f, sy = 1.0f, rot = 0.0f, dx = 0.0f, dy = 0.0f, alpha = 1.0f, shDy = 1.2f;
        if (slapT < 1.0f)
        {
            if (slapT < 0.55f) { const float u = slapT / 0.55f, e = u * u; sc = 1.35f - 0.35f * e; rot = 0.2f * (1.0f - e); alpha = juce::jmin (1.0f, u * 2.5f); shDy = 1.2f + 5.0f * (1.0f - e); }
            else { const float u = (slapT - 0.55f) / 0.45f, q = std::sin (juce::MathConstants<float>::pi * u) * std::exp (-2.0f * u); sy = 1.0f - 0.16f * q; sx = 1.0f + 0.08f * q; }
        }
        if (peelT >= 0.0f)
        {
            const float side = (float) button.getProperties().getWithDefault ("tapeSide", 1.0f);
            const float u = juce::jlimit (0.0f, 1.0f, peelT);
            rot = side * 1.1f * u; dx = side * 26.0f * u; dy = -6.0f * u + 22.0f * u * u; alpha = 1.0f - u; shDy = 1.2f + 6.0f * u;
        }
        const auto tr = juce::AffineTransform::scale (sc * sx, sc * sy).rotated (-0.06f + shakeAng + rot).translated (cx + dx, cy + dy);
        tape.applyTransform (tr);
        g.setColour (juce::Colours::black.withAlpha (0.35f * alpha));
        g.fillPath (tape, juce::AffineTransform::translation (0.0f, shDy));
        g.setColour (juce::Colour (0xffe6dcbd).withMultipliedAlpha (alpha));
        g.fillPath (tape);
        juce::Graphics::ScopedSaveState keepTape (g);
        g.addTransform (tr);
        g.setColour (juce::Colour (0xff1b1f21).withMultipliedAlpha (alpha));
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
        for (int i = 0; i < (ui::serious ? 0 : (int) (b.getWidth() * b.getHeight() / 220.0f)); ++i)
        {
            g.setColour (grit.nextBool() ? juce::Colours::black.withAlpha (0.10f) : juce::Colours::white.withAlpha (0.025f));
            g.fillRect (b.getX() + grit.nextFloat() * b.getWidth(), b.getY() + grit.nextFloat() * b.getHeight(), 1.0f + grit.nextFloat() * 2.0f, 1.0f);
        }
        if (stripe && ! ui::serious) hazardStripe (g, b.withHeight (4.0f));
        else if (stripe) { g.setColour (ui::lime.withAlpha (0.6f)); g.fillRect (b.withHeight (2.0f)); }   // SERIOUS: a plain lime line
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
// fine grain, blotchy dirt patches, a few light scratches. Built once (fixed seed: looks the same every time) at 1x
// (scaled up when drawn: a quarter of the memory of the old 2x picture).
static const juce::Image& grimeOverlay (juce::Image& img, int w, int h)       // img: the editor's cache
{
    if (img.isValid() && img.getWidth() == w && img.getHeight() == h) return img;
    const int W = w, H = h;
    img = juce::Image (juce::Image::ARGB, W, H, true, juce::SoftwareImageType());
    juce::Random rnd (0x6123);
    // value noise, two octaves: big soft patches + smaller blotches
    auto grid = [&rnd] (int gw, int gh) { std::vector<float> v ((size_t) (gw * gh)); for (auto& x : v) x = rnd.nextFloat(); return v; };
    const int c1 = 85, c2 = 23;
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
        const float len = 15.0f + rnd.nextFloat() * 100.0f, ang = (rnd.nextFloat() - 0.5f) * 2.4f;
        g.setColour (juce::Colours::white.withAlpha (0.07f + rnd.nextFloat() * 0.09f));
        if (crossesDoctor ({ sx, sy, sx + std::cos (ang) * len, sy + std::sin (ang) * len }, 1.0f)) continue;
        g.drawLine (sx, sy, sx + std::cos (ang) * len, sy + std::sin (ang) * len, 0.5f);
        g.setColour (juce::Colours::black.withAlpha (0.12f));
        g.drawLine (sx, sy + 0.75f, sx + std::cos (ang) * len, sy + 0.75f + std::sin (ang) * len, 0.5f);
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
        const bool compact = in.getWidth() < 100.0f;                                         // ADVANCED BASE row: just the value
        const float tx = compact ? in.getX() + 2.0f : in.getX() + 30.0f;
        const float tw = compact ? in.getWidth() - 4.0f : in.getRight() - 52.0f - tx;      // the scale sits between the words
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
        if (compact)
        {
            g.setColour (ui::light);
            g.drawText (slider.getTextFromValue (slider.getValue()), in.toNearestInt(), juce::Justification::centred);
            return;
        }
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
    if (auto* fry = dynamic_cast<FryerSlider*> (&slider); fry != nullptr && ! ui::serious)   // DEEP FRYER: glow + bubbles, under the text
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
// the rest of the editor, split into parts (same translation unit, same order as before)
#include "Editor_Controls.inc"
#include "Editor_Widgets.inc"
#include "Editor_Buttons.inc"
#include "Editor_Main.inc"
#include "Editor_Paint.inc"
#include "Editor_Routing.inc"
