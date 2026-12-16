// Part of PluginEditor.cpp (one translation unit: PluginEditor.cpp #includes every Editor_*.inc in order).
// Split only to keep the files small; never compile this file on its own.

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
    const float dimV = plain ? (allLocked ? 1.0f : 0.0f) : stickShown();
    if (dimV > 0.0f) g.beginTransparencyLayer (1.0f - 0.65f * dimV);        // everything locked: greyed out (fades with the sticker)
    const float a = buttonFx ? anim : 0.0f;
    auto b = getLocalBounds().toFloat().reduced (6.0f, 4.0f);
    // charged by the DEEP FRYER: a faint lime edge glow, pulsing with the fryer (nothing when it's all locked)
    const float fryV = (! allLocked && ! plain && getCharge) ? juce::jlimit (0.0f, 1.0f, getCharge()) : 0.0f;   // SERIOUS: no charge glow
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
    if (down && ! plain) { sx = 1.04f; sy = 0.86f; }                     // SERIOUS: a plain key, no squash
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
    // the slot machine, and its hand-off back to the label: after the last reel lands + a short hold, the reels shrink
    // and fade while NEW DONK springs up into place
    const float outStart = spinLen + winHold + kOutHold;
    const float outT = spinT >= 0.0f ? juce::jlimit (0.0f, 1.0f, (spinT - outStart) / kOutLen) : 1.0f;
    if (spinT >= 0.0f && outT < 1.0f)
    {
        juce::Graphics::ScopedSaveState rs (g);
        const float e = outT * outT;
        const float sc = 1.0f - 0.28f * e;
        g.addTransform (juce::AffineTransform::scale (sc, sc, b.getCentreX(), b.getCentreY()));
        if (outT > 0.0f) g.beginTransparencyLayer (1.0f - e);
        paintReels (g, b);
        if (outT > 0.0f) g.endTransparencyLayer();
    }
    if (spinT < 0.0f || outT > 0.0f)
    {
        float rise = 0.0f, alpha = 1.0f;
        if (spinT >= 0.0f)
        {   // a spring: comes up from below, overshoots a hair, settles
            const float t = outT;
            rise = 12.0f * std::exp (-5.0f * t) * std::cos (t * 9.0f) * (1.0f - t * 0.3f);
            alpha = juce::jlimit (0.0f, 1.0f, t * 2.2f);
        }
        const auto lb = b.translated (0.0f, rise);
        g.setFont (ui::font (21.0f, true));
        g.setColour (ui::charcoal.withAlpha (0.9f * alpha));
        g.drawText ("NEW DONK", lb.translated (1.0f, 2.0f).toNearestInt(), juce::Justification::centred);
        g.setColour ((hover || a > 0.0f || down ? ui::lime : ui::light).withMultipliedAlpha (alpha));
        g.drawText ("NEW DONK", lb.toNearestInt(), juce::Justification::centred);
    }
    if (labelFlash > 0.0f)
    {
        g.setColour (ui::lime.withAlpha (0.55f * labelFlash));
        g.drawRoundedRectangle (b.reduced (1.0f), 4.0f, 1.5f + labelFlash);
    }
    }
    if (dimV > 0.0f) g.endTransparencyLayer();
    if (plain && allLocked)
    {   // SERIOUS: a plain flat label, nothing slapped on
        const auto c = getLocalBounds().toFloat().getCentre();
        const auto f = ui::font (11.0f, true);
        const float w = juce::GlyphArrangement::getStringWidth (f, "OFF") + 22.0f, h = 18.0f;
        const juce::Rectangle<float> r (c.x - w * 0.5f, c.y - h * 0.5f, w, h);
        g.setColour (juce::Colour (0xff151617));
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (juce::Colour (0xff6a6e70));
        g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);
        g.setFont (f);
        g.setColour (juce::Colour (0xffb8bdbf));
        g.drawText ("OFF", r.toNearestInt(), juce::Justification::centred);
    }
    else if (stickShown() > 0.0f || stickMode != 0)
        paintSticker (g);
}

float DonkItButton::stickShown() const
{
    if (stickMode == 1) return juce::jlimit (0.0f, 1.0f, stickT * 1.6f);
    if (stickMode == 2) return 1.0f - juce::jlimit (0.0f, 1.0f, stickT);
    return allLocked ? 1.0f : 0.0f;
}

void DonkItButton::setAllLocked (bool b)
{
    if (b == allLocked) return;
    allLocked = b;
    if (plain) stickMode = 0;
    else
    {   // slapped on / peeled off (from the left or the right corner, flicked that way)
        stickMode = b ? 1 : 2;
        stickT = 0.0f;
        peelDir = rnd.nextBool() ? 1.0f : -1.0f;
        startTimerHz (60); fast = true;
    }
    repaint();
}

void DonkItButton::paintSticker (juce::Graphics& g)
{
    // everything locked: a crooked strip of masking tape across it, "OUT OF ORDER" in marker.
    // ON: dropped in a bit big + tilted, slapped flat (squash), shadow tightens. OFF: a top corner curls up, then it's
    // flicked away (spin + fade) to the side the corner came from.
    const auto c = getLocalBounds().toFloat().getCentre();
    const float w = (float) getWidth() * 0.86f, h = 22.0f;
    juce::Path tape;                                                      // torn ends: a few zig-zags
    tape.startNewSubPath (-w * 0.5f, -h * 0.5f);
    tape.lineTo (w * 0.5f, -h * 0.5f + 1.0f);
    const float zr[5] = { 3.0f, -2.0f, 4.0f, -1.0f, 2.5f };
    for (int i = 1; i <= 5; ++i) tape.lineTo (w * 0.5f + zr[i - 1], -h * 0.5f + h * (float) i / 5.0f);
    tape.lineTo (-w * 0.5f, h * 0.5f - 1.0f);
    for (int i = 4; i >= 0; --i) tape.lineTo (-w * 0.5f - zr[i] * 0.8f, -h * 0.5f + h * (float) i / 5.0f);
    tape.closeSubPath();

    float rot = -0.07f, scale = 1.0f, sx = 1.0f, sy = 1.0f, dx = 0.0f, dy = 0.0f, alpha = 1.0f, shOff = 2.0f, shA = 0.35f, fold = 0.0f;
    if (stickMode == 1)
    {
        const float t = stickT;
        if (t < 0.55f)
        {   // falling onto the button
            const float u = t / 0.55f, e = u * u;
            scale = 1.35f - 0.35f * e;
            rot = -0.07f + 0.22f * (1.0f - e);
            alpha = juce::jmin (1.0f, u * 2.5f);
            shOff = 2.0f + 8.0f * (1.0f - e);
            shA = 0.15f + 0.2f * e;
        }
        else
        {   // thwack: squashed flat for a moment, then settles
            const float u = (t - 0.55f) / 0.45f;
            const float sq = std::sin (juce::MathConstants<float>::pi * u) * std::exp (-2.0f * u);
            sy = 1.0f - 0.14f * sq;
            sx = 1.0f + 0.07f * sq;
        }
    }
    else if (stickMode == 2)
    {
        const float t = stickT;
        if (t < 0.45f) fold = t / 0.45f;                                  // a corner curls up
        else
        {   // flicked away
            const float u = (t - 0.45f) / 0.55f;
            fold = 1.0f;
            dx = peelDir * 70.0f * u;
            dy = -18.0f * u + 50.0f * u * u;
            rot += peelDir * 1.3f * u;
            alpha = 1.0f - u;
            shOff = 2.0f + 10.0f * u;
            shA *= 1.0f - u;
        }
    }
    const auto tf = juce::AffineTransform::scale (scale * sx, scale * sy).rotated (rot).translated (c.x + dx, c.y + dy);

    // the curled corner: a triangle cut out of the tape, its underside folded back over it
    const juce::Point<float> C (peelDir > 0.0f ? w * 0.5f : -w * 0.5f, -h * 0.5f);
    const float f = fold * h * 0.85f;
    const juce::Point<float> P1 (C.x - peelDir * f * 1.5f, C.y), P2 (C.x, C.y + f);

    if (alpha < 1.0f) g.beginTransparencyLayer (alpha);
    {
        juce::Graphics::ScopedSaveState keep (g);
        g.addTransform (tf);
        g.setColour (juce::Colours::black.withAlpha (shA));
        g.fillPath (tape, juce::AffineTransform::translation (0.0f, shOff / juce::jmax (0.5f, scale)));
        {
            juce::Graphics::ScopedSaveState cut (g);
            if (f > 0.5f)
            {
                juce::Path hole;
                hole.addRectangle (-w, -h * 2.0f, w * 2.0f, h * 4.0f);
                hole.addTriangle (C, P1, P2);
                hole.setUsingNonZeroWinding (false);
                g.reduceClipRegion (hole);
            }
            g.setColour (juce::Colour (0xffe6dcbd));
            g.fillPath (tape);
            g.setColour (juce::Colour (0x22000000));                      // a few creases
            for (float x : { -0.28f, 0.05f, 0.31f })
                g.drawLine (w * x, -h * 0.5f, w * x + 3.0f, h * 0.5f, 1.0f);
            g.setColour (juce::Colour (0xff1b1f21));
            g.setFont (ui::font (16.0f, true).italicised());
            g.drawText ("OUT OF ORDER", juce::Rectangle<float> (-w * 0.5f, -h * 0.5f, w, h).toNearestInt(), juce::Justification::centred);
        }
        if (f > 0.5f)
        {   // the flap: the corner mirrored over the fold line, its paler underside up
            const auto d = P2 - P1;
            const float len2 = d.x * d.x + d.y * d.y;
            const float k = ((C.x - P1.x) * d.x + (C.y - P1.y) * d.y) / len2;
            const juce::Point<float> foot (P1.x + d.x * k, P1.y + d.y * k);
            const juce::Point<float> C2 (2.0f * foot.x - C.x, 2.0f * foot.y - C.y);
            juce::Path flap;
            flap.addTriangle (P1, P2, C2);
            g.setColour (juce::Colours::black.withAlpha (0.25f));
            g.fillPath (flap, juce::AffineTransform::translation (0.8f, 1.5f));
            g.setColour (juce::Colour (0xffcfc4a3));
            g.fillPath (flap);
            g.setColour (juce::Colour (0x33000000));
            g.drawLine ({ P1, P2 }, 0.8f);
        }
    }
    if (alpha < 1.0f) g.endTransparencyLayer();
}

void DonkItButton::mouseDown (const juce::MouseEvent&)
{
    down = true;
    repaint();
}

void DonkItButton::mouseUp (const juce::MouseEvent& e)
{
    down = false;
    const bool winShowing = spinT >= 0.0f && winHold > 0.0f;            // three of a kind on show: that one plays out
    if (! allLocked && ! winShowing && getLocalBounds().contains (e.getPosition()))
    {                                                                     // mid-spin: a new donk, the spin starts over
        if (onClick) onClick();                                           // the new donk right away: you hear it on the click
        if (! plain) startSpin();                                         // the reels spin on their own (the knobs swing on the click)
    }
    repaint();
}

void DonkItButton::startSpin()
{
    const float fry = getCharge ? juce::jlimit (0.0f, 1.0f, getCharge()) : 0.0f;
    spinLen = 0.3f;                                                       // quick, the same at any DEEP FRYER setting:
    spinFry = fry;                                                        // frying only makes it look meaner (shake, flicker, sparks)
    reelSpeed = kReelSpeed * (1.0f + 0.6f * fry);                         // and the reels blur past faster
    const float stops[3] = { 0.5f, 0.75f, 1.0f };
    for (int i = 0; i < 3; ++i)
    {
        reelStop[i] = stops[i] * spinLen;
        reelFinal[i] = rnd.nextInt (kSymbols);
    }
    spinT = 0.0f;
    for (auto& l : reelLanded) l = false;
    winHold = 0.0f;
    startTimerHz (60); fast = true;
    repaint();
}

void DonkItButton::paintSymbol (juce::Graphics& g, int symbol, juce::Point<float> c, float s, float alpha)
{
    switch (symbol)
    {
        case 0:
        {   // radiation trefoil
            juce::Path t;
            const float R = s * 0.5f;
            for (int k = 0; k < 3; ++k)
            {
                const float c0 = (float) k * juce::MathConstants<float>::twoPi / 3.0f;
                t.addPieSegment (c.x - R, c.y - R, 2.0f * R, 2.0f * R, c0 - juce::MathConstants<float>::pi / 6.0f,
                                 c0 + juce::MathConstants<float>::pi / 6.0f, 0.3f);
            }
            t.addEllipse (c.x - R * 0.18f, c.y - R * 0.18f, R * 0.36f, R * 0.36f);
            g.setColour (ui::lime.withAlpha (alpha));
            g.fillPath (t);
            break;
        }
        case 1:
        {   // skull
            const float w = s * 0.78f, h = s * 0.62f;
            g.setColour (ui::light.withAlpha (alpha));
            g.fillEllipse (c.x - w * 0.5f, c.y - s * 0.5f, w, h);
            g.fillRoundedRectangle (c.x - w * 0.3f, c.y - s * 0.5f + h * 0.8f, w * 0.6f, s * 0.32f, 2.0f);
            g.setColour (juce::Colour (0xff0d1709).withAlpha (alpha));
            g.fillEllipse (c.x - w * 0.33f, c.y - s * 0.22f, w * 0.26f, w * 0.26f);
            g.fillEllipse (c.x + w * 0.07f, c.y - s * 0.22f, w * 0.26f, w * 0.26f);
            for (int k = 0; k < 3; ++k) g.fillRect (c.x - w * 0.2f + (float) k * w * 0.16f, c.y + s * 0.2f, 1.2f, s * 0.12f);
            break;
        }
        case 2:
        {   // BAR BAR BAR
            g.setColour (ui::lime.withAlpha (alpha));
            for (int k = 0; k < 3; ++k)
                g.fillRoundedRectangle (c.x - s * 0.42f, c.y - s * 0.4f + (float) k * s * 0.3f, s * 0.84f, s * 0.2f, 1.5f);
            break;
        }
        case 4:
        {   // biohazard: three rings round a hub, cut through the middle
            const float R = s * 0.5f, r = R * 0.42f;
            juce::Path p;
            for (int k = 0; k < 3; ++k)
            {
                const float ang = -juce::MathConstants<float>::halfPi + (float) k * juce::MathConstants<float>::twoPi / 3.0f;
                const juce::Point<float> o (c.x + std::cos (ang) * R * 0.5f, c.y + std::sin (ang) * R * 0.5f);
                p.addEllipse (o.x - r, o.y - r, 2.0f * r, 2.0f * r);
            }
            g.setColour (juce::Colour (0xffff8a1e).withAlpha (alpha));
            g.strokePath (p, juce::PathStrokeType (juce::jmax (1.2f, s * 0.11f)));
            g.drawEllipse (c.x - R * 0.3f, c.y - R * 0.3f, R * 0.6f, R * 0.6f, juce::jmax (1.0f, s * 0.08f));
            g.setColour (juce::Colour (0xff0d1709).withAlpha (alpha));
            g.fillEllipse (c.x - R * 0.12f, c.y - R * 0.12f, R * 0.24f, R * 0.24f);
            break;
        }
        case 5:
        {   // gas mask: grey hood, two round lime eyes, a filter can
            const float w = s * 0.74f, h = s * 0.7f;
            g.setColour (juce::Colour (0xff7d8a7a).withAlpha (alpha));
            g.fillRoundedRectangle (c.x - w * 0.5f, c.y - s * 0.48f, w, h, w * 0.4f);
            g.setColour (ui::lime.withAlpha (alpha * 0.85f));
            g.fillEllipse (c.x - w * 0.36f, c.y - s * 0.3f, w * 0.28f, w * 0.28f);
            g.fillEllipse (c.x + w * 0.08f, c.y - s * 0.3f, w * 0.28f, w * 0.28f);
            g.setColour (juce::Colour (0xff4a5448).withAlpha (alpha));
            g.fillRoundedRectangle (c.x - w * 0.2f, c.y + s * 0.12f, w * 0.4f, s * 0.36f, 2.0f);
            g.setColour (juce::Colour (0xff0d1709).withAlpha (alpha));
            for (int k = 0; k < 3; ++k) g.fillRect (c.x - w * 0.14f, c.y + s * 0.18f + (float) k * s * 0.1f, w * 0.28f, 1.0f);
            break;
        }
        case 6:
        {   // geiger counter: yellow box, a dial with its needle in the red
            const float w = s * 0.86f, h = s * 0.62f, top = c.y - h * 0.4f;
            g.setColour (juce::Colour (0xffffd23a).withAlpha (alpha));
            g.fillRoundedRectangle (c.x - w * 0.5f, top, w, h, 2.0f);
            g.drawLine (c.x - w * 0.3f, top, c.x - w * 0.1f, top - s * 0.14f, juce::jmax (1.0f, s * 0.07f));   // handle
            g.drawLine (c.x - w * 0.1f, top - s * 0.14f, c.x + w * 0.3f, top - s * 0.14f, juce::jmax (1.0f, s * 0.07f));
            const juce::Rectangle<float> dial (c.x - w * 0.36f, top + h * 0.14f, w * 0.72f, h * 0.6f);
            g.setColour (juce::Colour (0xff0d1709).withAlpha (alpha));
            g.fillRoundedRectangle (dial, 1.5f);
            const juce::Point<float> piv (dial.getCentreX(), dial.getBottom() - 1.0f);
            g.setColour (juce::Colour (0xffff3b2f).withAlpha (alpha));
            g.drawLine (piv.x, piv.y, piv.x + dial.getWidth() * 0.36f, dial.getY() + dial.getHeight() * 0.25f, juce::jmax (1.0f, s * 0.06f));
            break;
        }
        case 7:
        {   // lightning bolt
            juce::Path p;
            p.startNewSubPath (c.x + s * 0.12f, c.y - s * 0.5f);
            p.lineTo (c.x - s * 0.28f, c.y + s * 0.06f);
            p.lineTo (c.x - s * 0.02f, c.y + s * 0.06f);
            p.lineTo (c.x - s * 0.14f, c.y + s * 0.5f);
            p.lineTo (c.x + s * 0.3f, c.y - s * 0.08f);
            p.lineTo (c.x + s * 0.04f, c.y - s * 0.08f);
            p.closeSubPath();
            g.setColour (ui::lime.withAlpha (alpha));
            g.fillPath (p);
            break;
        }
        case 8:
        {   // cherries: the fruit machine classic
            const float r = s * 0.2f;
            const juce::Point<float> a (c.x - s * 0.2f, c.y + s * 0.22f), b (c.x + s * 0.18f, c.y + s * 0.28f), top (c.x + s * 0.08f, c.y - s * 0.44f);
            juce::Path stems;
            stems.startNewSubPath (a); stems.quadraticTo (c.x - s * 0.1f, c.y - s * 0.2f, top.x, top.y);
            stems.startNewSubPath (b); stems.quadraticTo (c.x + s * 0.2f, c.y - s * 0.1f, top.x, top.y);
            g.setColour (juce::Colour (0xff6fa83a).withAlpha (alpha));
            g.strokePath (stems, juce::PathStrokeType (juce::jmax (1.0f, s * 0.06f)));
            g.setColour (juce::Colour (0xffe02a3a).withAlpha (alpha));
            g.fillEllipse (a.x - r, a.y - r, 2.0f * r, 2.0f * r);
            g.fillEllipse (b.x - r, b.y - r, 2.0f * r, 2.0f * r);
            g.setColour (juce::Colours::white.withAlpha (alpha * 0.6f));
            g.fillEllipse (a.x - r * 0.5f, a.y - r * 0.55f, r * 0.45f, r * 0.45f);
            g.fillEllipse (b.x - r * 0.5f, b.y - r * 0.55f, r * 0.45f, r * 0.45f);
            break;
        }
        default:
        {   // lucky 7, hot yellow (case 3)
            g.setColour (juce::Colour (0xffffd23a).withAlpha (alpha));
            g.setFont (ui::font (s * 1.05f, true));
            g.drawText ("7", juce::Rectangle<float> (c.x - s, c.y - s * 0.62f, 2.0f * s, s * 1.24f).toNearestInt(), juce::Justification::centred);
            break;
        }
    }
}

void DonkItButton::paintReels (juce::Graphics& g, juce::Rectangle<float> area)
{
    const float fry = spinFry;
    if (spinT < spinLen && fry > 0.0f)                                    // fried: the whole machine rattles hard
        area = area.translated ((rnd.nextFloat() - 0.5f) * 9.0f * fry, (rnd.nextFloat() - 0.5f) * 5.0f * fry);
    area = area.reduced (7.0f, 4.0f);
    const float gap = 5.0f, w = (area.getWidth() - 2.0f * gap) / 3.0f;
    for (int i = 0; i < 3; ++i)
    {
        const auto win = juce::Rectangle<float> (area.getX() + (float) i * (w + gap), area.getY(), w, area.getHeight());
        g.setColour (juce::Colour (0xff0d1709));
        g.fillRoundedRectangle (win, 3.0f);
        const float d = reelStop[i] - spinT;                              // > 0: still spinning
        const float finalPos = (float) reelFinal[i] + (float) kSymbols * std::ceil (reelSpeed * reelStop[i] / (float) kSymbols + 2.0f);
        float pos;
        if (d > 0.0f) pos = finalPos - reelSpeed * d * d / (d + 0.12f);   // full speed, then it brakes into place
        else { const float e = -d; pos = finalPos + 0.22f * std::exp (-14.0f * e) * std::sin (28.0f * e); }   // landing bounce
        if (winHold > 0.0f && spinT >= spinLen)                           // three of a kind: the symbols hop together
            pos -= 0.18f * std::abs (std::sin ((spinT - spinLen) * 12.0f)) * std::exp (-3.0f * (spinT - spinLen));
        const bool moving = d > 0.06f;
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (win.toNearestInt());
            const float symH = win.getHeight() * 0.92f, base = std::floor (pos), frac = pos - base;
            for (int j = -1; j <= 1; ++j)
            {
                const int idx = (((int) base + j) % kSymbols + kSymbols) % kSymbols;
                const juce::Point<float> c (win.getCentreX(), win.getCentreY() + (frac - (float) j) * symH);
                if (moving) paintSymbol (g, idx, c.translated (0.0f, -symH * 0.2f), symH * 0.62f, 0.18f);   // motion blur trail
                paintSymbol (g, idx, c, symH * 0.62f, moving ? 0.6f : 1.0f);
            }
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xcc0d1709), win.getCentreX(), win.getY(),      // curved glass:
                                                     juce::Colour (0x000d1709), win.getCentreX(), win.getY() + win.getHeight() * 0.35f, false));
            g.fillRect (win.withHeight (win.getHeight() * 0.35f));                                        // top + bottom fade
            g.setGradientFill (juce::ColourGradient (juce::Colour (0x000d1709), win.getCentreX(), win.getBottom() - win.getHeight() * 0.35f,
                                                     juce::Colour (0xcc0d1709), win.getCentreX(), win.getBottom(), false));
            g.fillRect (win.withTop (win.getBottom() - win.getHeight() * 0.35f));
        }
        if (d > 0.0f && fry > 0.0f && rnd.nextFloat() < 0.35f * fry)      // fried: the window flickers hot while it spins
        {
            g.setColour (ui::lime.interpolatedWith (juce::Colour (0xffffe060), rnd.nextFloat()).withAlpha (0.12f + 0.2f * fry * rnd.nextFloat()));
            g.fillRoundedRectangle (win, 3.0f);
        }
        if (d <= 0.0f && -d < 0.3f)                                       // it just landed: a lime flash round the window
        {
            g.setColour (ui::lime.withAlpha (1.0f - (-d) / 0.3f));
            g.drawRoundedRectangle (win.expanded (1.0f), 3.5f, 1.6f);
        }
        if (winHold > 0.0f && spinT >= spinLen)                           // three of a kind: all three blink gold
        {
            const float t = spinT - spinLen;
            const float on = 0.5f + 0.5f * std::cos (t * 22.0f);
            g.setColour (juce::Colour (0xffffd23a).withAlpha (on * (1.0f - juce::jlimit (0.0f, 1.0f, (t - 0.6f) / 0.45f))));
            g.drawRoundedRectangle (win.expanded (1.5f), 4.0f, 2.0f);
        }
        g.setColour (ui::charcoal);
        g.drawRoundedRectangle (win.reduced (0.5f), 3.0f, 1.0f);
    }
}

void DonkItButton::timerCallback()
{
    if (! isShowing())                                                    // window closed / minimised / other page: no work
    {
        if (spinT >= 0.0f)                                                // hidden mid-spin: every knob group lands now
        {
            for (auto& l : reelLanded) l = true;
            spinT = -1.0f;
        }
        return;
    }
    const float dt = fast ? 1.0f / 60.0f : 1.0f / 15.0f;
    if (spinT >= 0.0f)                                                    // slot machine
    {
        spinT += dt;
        if (spinT < spinLen && spinFry > 0.05f && onSparks) onSparks (spinFry);   // fried: sparks fly off it while it spins
        for (int i = 0; i < 3; ++i)
            if (! reelLanded[i] && spinT >= reelStop[i])                  // a reel landed: its knob group settles
            {
                reelLanded[i] = true;
                if (i == 2)                                               // the last one: the button punches
                {
                    play (true, false);
                    if (reelFinal[0] == reelFinal[1] && reelFinal[1] == reelFinal[2])
                    {
                        winHold = 0.8f;                                   // keep the three on show, flashing
                        if (onTriple) onTriple (reelFinal[0]);
                    }
                }
            }
        if (spinT >= spinLen + winHold + kOutHold + kOutLen)              // reels out, label back in: a soft lime flash
        {
            spinT = -1.0f;
            labelFlash = 1.0f;
        }
    }
    if (stickMode != 0)
    {
        stickT += dt / (stickMode == 1 ? 0.25f : 0.32f);
        if (stickT >= 1.0f) { stickMode = 0; stickT = 0.0f; }
    }
    labelFlash = juce::jmax (0.0f, labelFlash - dt / 0.3f);
    if (fast)
    {
        anim = juce::jmax (0.0f, anim - dt / 0.7f);
        if (onAnim && knobFx) onAnim (anim);
        if (anim <= 0.0f && spinT < 0.0f && stickMode == 0 && labelFlash <= 0.0f) { fast = false; startTimerHz (15); }
    }
    const bool charged = ! allLocked && ! plain && getCharge && getCharge() > 0.0f && ui::awake();  // idle: repaint only for the fryer glow pulse
    if (fast || spinT >= 0.0f || charged) repaint();
}

//==============================================================================
void RollCounter::paint (juce::Graphics& g)
{
    // ROLLS [0][0][0][4][2]: little dark odometer wheels, the digits light lime for a moment on a new roll
    const auto b = getLocalBounds().toFloat();
    const juce::String label ("ROLLS");
    const auto lf = ui::font (8.5f, true);
    const float lw = juce::GlyphArrangement::getStringWidth (lf, label) + 5.0f;
    const int digits = 5;
    const float dw = 8.0f, gap = 1.0f, total = lw + (float) digits * (dw + gap) - gap;
    float x = b.getCentreX() - total * 0.5f;
    g.setFont (lf);
    g.setColour (ui::dim);
    g.drawText (label, juce::Rectangle<float> (x, b.getY(), lw, b.getHeight()).toNearestInt(), juce::Justification::centredLeft);
    x += lw;
    const juce::String num = juce::String (juce::jmax (0, value)).paddedLeft ('0', digits);
    const auto df = ui::font (9.5f, true);
    for (int i = 0; i < digits; ++i)
    {
        const juce::Rectangle<float> cell (x + (float) i * (dw + gap), b.getY(), dw, b.getHeight());
        g.setColour (juce::Colour (0xff0d1709));
        g.fillRoundedRectangle (cell, 1.5f);
        g.setColour (juce::Colour (0x33ffffff));                          // a glint across the wheel's middle
        g.fillRect (cell.withHeight (1.0f).withY (cell.getCentreY() - 0.5f));
        g.setColour (ui::light.interpolatedWith (ui::lime, flash));
        g.setFont (df);
        g.drawText (num.substring (i, i + 1), cell.toNearestInt(), juce::Justification::centred);
    }
}

//==============================================================================
void ConfettiLayer::burst (juce::Rectangle<float> from, bool sad)
{
    // jackpot: a pop of DONK confetti out of the top of the button. bust: dull grey frowns that sag off, slower.
    const juce::Colour party[] = { ui::lime, juce::Colour (0xffffd23a), juce::Colour (0xffff8a1e), juce::Colour (0xffb5552b),
                                   ui::light, juce::Colour (0xffe02a3a) };
    const int n = sad ? 18 : 80;
    for (int i = 0; i < n; ++i)
    {
        Bit b;
        b.x = from.getX() + from.getWidth() * (0.15f + 0.7f * rnd.nextFloat());
        b.y = from.getY() + from.getHeight() * 0.3f;
        const float ang = -juce::MathConstants<float>::halfPi + (rnd.nextFloat() - 0.5f) * (sad ? 1.6f : 2.2f);
        const float sp = sad ? 120.0f + 170.0f * rnd.nextFloat() : 220.0f + 300.0f * rnd.nextFloat();
        b.vx = std::cos (ang) * sp;  b.vy = std::sin (ang) * sp;
        b.rot = rnd.nextFloat() * juce::MathConstants<float>::twoPi;
        b.vrot = (rnd.nextFloat() - 0.5f) * (sad ? 2.0f : 14.0f);
        b.size = sad ? 10.0f + 4.0f * rnd.nextFloat() : 3.0f + 3.0f * rnd.nextFloat();
        b.age = 0.0f;
        b.life = sad ? 2.0f + 0.6f * rnd.nextFloat() : 1.2f + 0.6f * rnd.nextFloat();
        b.grav = sad ? 260.0f : 650.0f;
        b.col = sad ? juce::Colour (0xff8d9496).withMultipliedBrightness (0.8f + 0.3f * rnd.nextFloat())
                    : party[rnd.nextInt (6)];
        b.frown = sad;
        bits.push_back (b);
    }
    if (! isTimerRunning()) startTimerHz (60);
}

void ConfettiLayer::popSymbols (juce::Rectangle<float> from, int symbol)
{
    // a small win: 5 copies of the symbol hop out of the button, spin a little and drop back
    for (int i = 0; i < 5; ++i)
    {
        Bit b;
        b.x = from.getX() + from.getWidth() * (0.2f + 0.15f * (float) i);
        b.y = from.getY() + from.getHeight() * 0.4f;
        const float ang = -juce::MathConstants<float>::halfPi + ((float) i - 2.0f) * 0.28f + (rnd.nextFloat() - 0.5f) * 0.2f;
        const float sp = 230.0f + 90.0f * rnd.nextFloat();
        b.vx = std::cos (ang) * sp;  b.vy = std::sin (ang) * sp;
        b.rot = 0.0f;
        b.vrot = (rnd.nextFloat() - 0.5f) * 5.0f;
        b.size = 15.0f + 3.0f * rnd.nextFloat();
        b.age = 0.0f;
        b.life = 1.1f + 0.3f * rnd.nextFloat();
        b.grav = 600.0f;
        b.col = juce::Colours::white;
        b.frown = false;
        b.sym = symbol;
        bits.push_back (b);
    }
    if (! isTimerRunning()) startTimerHz (60);
}

void ConfettiLayer::sparks (juce::Rectangle<float> from, float heat)
{
    // a few sparks per frame off the button's edges, more the hotter the fryer: a white-hot head with a short trail,
    // flying out and arcing down, cooling white -> yellow -> orange; the odd big one splits in two
    const int n = (int) (heat * 2.2f) + (rnd.nextFloat() < heat * 2.2f - std::floor (heat * 2.2f) ? 1 : 0);
    for (int i = 0; i < n; ++i)
    {
        Bit b;
        const int edge = rnd.nextInt (4);                                // top, bottom, left, right
        b.x = edge < 2 ? from.getX() + rnd.nextFloat() * from.getWidth() : (edge == 2 ? from.getX() : from.getRight());
        b.y = edge >= 2 ? from.getY() + rnd.nextFloat() * from.getHeight() : (edge == 0 ? from.getY() : from.getBottom());
        const float out = edge == 0 ? -juce::MathConstants<float>::halfPi : edge == 1 ? juce::MathConstants<float>::halfPi
                        : edge == 2 ? juce::MathConstants<float>::pi : 0.0f;
        const float ang = out + (rnd.nextFloat() - 0.5f) * 1.6f;
        const float sp = 140.0f + 220.0f * rnd.nextFloat() * (0.6f + 0.6f * heat);
        b.vx = std::cos (ang) * sp;  b.vy = std::sin (ang) * sp - 40.0f;     // a little upward kick
        b.rot = b.vrot = 0.0f;
        b.size = 1.2f + 1.3f * rnd.nextFloat();
        b.age = 0.0f;
        b.life = 0.22f + 0.2f * rnd.nextFloat();
        b.grav = 520.0f;
        b.col = juce::Colours::white;
        b.frown = false;
        b.spark = true;
        b.splits = b.size > 2.2f && rnd.nextFloat() < 0.5f;
        bits.push_back (b);
    }
    if (! isTimerRunning()) startTimerHz (60);
}

void ConfettiLayer::timerCallback()
{
    const float dt = 1.0f / 60.0f;
    std::vector<Bit> born;
    for (auto& b : bits)
    {
        if (b.spark)
        {   // sparks: light drag, gravity; a big one pops into two small ones halfway
            b.age += dt;
            b.vy += b.grav * dt;
            b.vx *= 0.965f; b.vy *= 0.965f;
            b.x += b.vx * dt; b.y += b.vy * dt;
            if (b.splits && b.age > b.life * 0.45f)
            {
                b.splits = false;
                for (int k = 0; k < 2; ++k)
                {
                    Bit c = b;
                    const float a = std::atan2 (b.vy, b.vx) + (k == 0 ? -0.6f : 0.6f);
                    const float sp = std::sqrt (b.vx * b.vx + b.vy * b.vy) * 0.8f;
                    c.vx = std::cos (a) * sp; c.vy = std::sin (a) * sp;
                    c.size = b.size * 0.55f; c.age = b.age; c.life = b.life * 0.9f;
                    born.push_back (c);
                }
                b.age = b.life;                                           // the parent is gone
            }
            continue;
        }
        b.age += dt;
        b.vy += b.grav * dt;
        const float drag = b.frown ? 0.985f : 0.975f;                     // paper flutters: air slows it down
        b.vx *= drag; b.vy *= (b.vy > 0.0f ? (b.frown ? 0.97f : 0.95f) : drag);
        if (! b.frown && b.sym < 0) b.vx += (rnd.nextFloat() - 0.5f) * 30.0f;   // paper flutters
        b.x += b.vx * dt; b.y += b.vy * dt;
        b.rot += b.vrot * dt;
    }
    bits.erase (std::remove_if (bits.begin(), bits.end(),
                                [this] (const Bit& b) { return b.age >= b.life || b.y > (float) getHeight() + 20.0f; }), bits.end());
    bits.insert (bits.end(), born.begin(), born.end());
    if (bits.empty()) stopTimer();
    repaint();
}

void ConfettiLayer::paint (juce::Graphics& g)
{
    for (const auto& b : bits)
    {
        const float fade = b.frown ? 0.8f : 0.4f;                         // the frowns linger before they go
        const float alpha = juce::jlimit (0.0f, 1.0f, (b.life - b.age) / fade);
        if (b.spark)
        {   // trail from where it was ~25 ms ago to the head, cooling as it ages; the head is a hot dot
            const float t = juce::jlimit (0.0f, 1.0f, b.age / b.life);
            const juce::Colour hot = t < 0.35f ? juce::Colours::white.interpolatedWith (juce::Colour (0xffffe27a), t / 0.35f)
                                               : juce::Colour (0xffffe27a).interpolatedWith (juce::Colour (0xffff7a1e), (t - 0.35f) / 0.65f);
            const float a = 1.0f - t * t;
            const float sz = b.size * (1.0f - 0.5f * t);
            const juce::Point<float> tail (b.x - b.vx * 0.025f, b.y - b.vy * 0.025f);
            juce::ColourGradient trail (hot.withAlpha (0.0f), tail, hot.withAlpha (0.8f * a), { b.x, b.y }, false);
            g.setGradientFill (trail);
            g.drawLine (tail.x, tail.y, b.x, b.y, sz);
            g.setColour (hot.withAlpha (0.25f * a));                        // soft glow
            g.fillEllipse (b.x - sz * 2.0f, b.y - sz * 2.0f, sz * 4.0f, sz * 4.0f);
            g.setColour (juce::Colours::white.interpolatedWith (hot, t).withAlpha (a));
            g.fillEllipse (b.x - sz * 0.6f, b.y - sz * 0.6f, sz * 1.2f, sz * 1.2f);
            continue;
        }
        juce::Graphics::ScopedSaveState ss (g);
        if (b.sym >= 0)
        {   // a reel symbol, tilting as it flies
            g.addTransform (juce::AffineTransform::rotation (b.rot).translated (b.x, b.y));
            DonkItButton::paintSymbol (g, b.sym, { 0.0f, 0.0f }, b.size, alpha);
            continue;
        }
        g.addTransform (juce::AffineTransform::rotation (b.frown ? 0.25f * std::sin (b.rot) : b.rot).translated (b.x, b.y));
        if (! b.frown)
        {   // a paper strip, its width wobbling as it turns
            const float w = b.size * (0.35f + 0.65f * std::abs (std::cos (b.rot * 1.7f)));
            g.setColour (b.col.withAlpha (alpha));
            g.fillRect (-w * 0.5f, -b.size * 0.35f, w, b.size * 0.7f);
            continue;
        }
        const float r = b.size * 0.5f;                                    // :( sad face
        g.setColour (b.col.withAlpha (alpha));
        g.fillEllipse (-r, -r, 2.0f * r, 2.0f * r);
        g.setColour (juce::Colour (0xff1d2225).withAlpha (alpha));
        g.drawEllipse (-r, -r, 2.0f * r, 2.0f * r, 1.0f);
        g.fillEllipse (-r * 0.45f, -r * 0.4f, r * 0.24f, r * 0.3f);
        g.fillEllipse (r * 0.21f, -r * 0.4f, r * 0.24f, r * 0.3f);
        juce::Path mouth;
        mouth.startNewSubPath (-r * 0.42f, r * 0.5f);
        mouth.quadraticTo (0.0f, r * 0.08f, r * 0.42f, r * 0.5f);
        g.strokePath (mouth, juce::PathStrokeType (1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

//==============================================================================
juce::String ui::plainTip (const juce::String& tip)
{
    // SERIOUS: every joking hint has a plain one. Built ones ("NEW DONK: ADVANCED locked. ...") are already plain.
    static const std::map<juce::String, juce::String> plain = [] {
        std::map<juce::String, juce::String> m;
        const char* const pairs[][2] = {
            { "A / B: two donks enter, one leaves.", "A / B: compare two sounds." },
            { "ABOUT: who made this. click.", "ABOUT: credits and licence." },
            { "ADD FX: pick your poison.", "ADD FX: add an effect to the chain." },
            { "ADVANCED: under the hood. right-click: lock.", "ADVANCED: operators and envelopes. right-click: lock." },
            { "BACK: the one before. it was fine actually.", "BACK: the previous generated sound." },
            { "BITCRUSH BITS: fewer bits, more 8-bit console.", "BITCRUSH BITS: bit depth." },
            { "BITCRUSH RATE: lower = crunchier, cheaper.", "BITCRUSH RATE: sample rate reduction." },
            { "BODY FINE: detune. a few cents = movement.", "BODY FINE: detune, in cents." },
            { "BOING: pitch swoop. the classic donk drop.", "BOING: pitch envelope amount." },
            { "BRICKWALL: louder, harder. nothing gets past.", "BRICKWALL: output limiter." },
            { "CHORUS DEPTH: how much wobble.", "CHORUS DEPTH: modulation depth." },
            { "CHORUS RATE: wobble speed.", "CHORUS RATE: modulation rate." },
            { "CLASSIC: old-school rack donk. pure 80s.", "CLASSIC: vintage FM style." },
            { "CLICK: snap on the hit. cuts through the mix.", "CLICK: transient click level." },
            { "CLICK: how much click on top.", "CLICK: click level." },
            { "COMP ATTACK: slower = punchier.", "COMP ATTACK: attack time." },
            { "COMP MIX: parallel squash. best of both.", "COMP MIX: parallel compression amount." },
            { "COMP MODE: normal, or OTT for the full crush.", "COMP MODE: normal or OTT (multiband)." },
            { "COMP RATIO: how hard it squeezes.", "COMP RATIO: compression ratio." },
            { "COMP RELEASE: how fast it lets go.", "COMP RELEASE: release time." },
            { "COMP THRESHOLD: lower it, squash it.", "COMP THRESHOLD: compression threshold." },
            { "COPY: clone this donk to the other slot.", "COPY: copy this sound to the other slot." },
            { "COPY: grab this envelope.", "COPY: copy this envelope." },
            { "PASTE: slap it on this one.", "PASTE: paste the copied envelope." },
            { "DECAY: tight pluck to long boing.", "DECAY: decay time." },
            { "DEEP FRYER: wilder rolls. past 50 %: radioactive.", "WILDNESS: how far NEW DONK and MORPH DONK stray from the style." },
            { "DELAY DUCK: echoes in the gaps.", "DELAY DUCK: lowers the echoes while the note plays." },
            { "DELAY FEEDBACK: how many echoes.", "DELAY FEEDBACK: number of repeats." },
            { "DELAY TIME: in notes. always on beat.", "DELAY TIME: in notes, tempo-synced." },
            { "DELAY TONE: dark echoes to bright ones.", "DELAY TONE: echo brightness." },
            { "DONK BASS: fast donks, zero thinking. right-click: lock.", "DONK BASS: main controls. right-click: lock." },
            { "DONK: BODY smacks BASE. the donk itself.", "DONK: BODY modulation into BASE." },
            { "DONK: more donk. obviously.", "DONK: main modulation amount." },
            { "DRAG: straight into FL as a WAV. right-click: more.", "DRAG: drag the sound into your DAW as a WAV. right-click: more." },
            { "DRIVE AMOUNT: how dirty.", "DRIVE AMOUNT: saturation amount." },
            { "DRIVE MIX: dirt blended with clean.", "DRIVE MIX: dry to wet." },
            { "DRIVE TONE: tame the fizz.", "DRIVE TONE: brightness after the drive." },
            { "DRIVE TYPE: pick the flavour. DESTROY = carnage.", "DRIVE TYPE: saturation character." },
            { "ENVELOPE: how hard it hits, over time. drag the dots.", "ENVELOPE: modulation level over time. drag the points." },
            { "ENVELOPE: volume over time. drag the dots.", "ENVELOPE: volume over time. drag the points." },
            { "EQ LOW CUT: kill the mud.", "EQ LOW CUT: high-pass filter." },
            { "EQ MID FREQ: where MID does its thing.", "EQ MID FREQ: mid band frequency." },
            { "FEEDBACK: clean sine to gritty.", "FEEDBACK: operator self-modulation." },
            { "FEEDBACK: crank it for a noisy click.", "FEEDBACK: operator self-modulation." },
            { "FEEDBACK: it modulates itself. spicy.", "FEEDBACK: operator self-modulation." },
            { "FEEDBACK: sine, then grit, then pure noise.", "FEEDBACK: operator self-modulation." },
            { "FILTER CUTOFF: lower = darker. rave next door.", "FILTER CUTOFF: low-pass cutoff." },
            { "FILTER ENV AMOUNT: how far it sweeps.", "FILTER ENV AMOUNT: envelope sweep depth." },
            { "FILTER ENV DECAY: how long it sweeps.", "FILTER ENV DECAY: envelope sweep time." },
            { "FILTER RESONANCE: squelch. acid optional.", "FILTER RESONANCE: emphasis at the cutoff." },
            { "FLANGER DEPTH: how far it sweeps.", "FLANGER DEPTH: sweep depth." },
            { "FLANGER FEEDBACK: more jet engine.", "FLANGER FEEDBACK: resonance." },
            { "FORWARD: back to the newer one.", "FORWARD: the next generated sound." },
            { "FREQ SHIFT HZ: how far. out of tune on purpose.", "FREQ SHIFT HZ: shift amount." },
            { "GATE: on, off. no mercy.", "GATE: hard on / off shape." },
            { "GLIDE: slide between notes. wheee.", "GLIDE: portamento time." },
            { "GRIT: filth. squat-approved.", "GRIT: feedback and drive." },
            { "HAAS: cheap trick, super wide. check mono.", "HAAS: stereo widening by delay. check mono." },
            { "HEAVY: dirty, loud, neighbours calling.", "HEAVY: distorted, loud style." },
            { "LFO > FILTER: filter wobble.", "LFO > FILTER: LFO into the filter cutoff." },
            { "LFO > PITCH: vibrato. seasick optional.", "LFO > PITCH: vibrato." },
            { "LFO > TONE: wobble the bite.", "LFO > TONE: LFO into TONE." },
            { "LFO RATE: wobble speed, in notes.", "LFO RATE: in notes, tempo-synced." },
            { "LIVE VIEW: watch your donk misbehave.", "LIVE VIEW: waveform and spectrum." },
            { "MODERN: that signature uamee sound.", "MODERN: contemporary style." },
            { "MORE: pitch, filter, noise, extra spice. right-click: lock.", "MORE: pitch, filter, noise and unison. right-click: lock." },
            { "MORPH DONK: all locked. nothing to morph.", "MORPH DONK: all pages are locked." },
            { "MORPH DONK: same donk, new haircut.", "MORPH DONK: a variation of the current sound." },
            { "NEW DONK: everything's locked. right-click a tab to free it.", "NEW DONK: all pages are locked. right-click a tab to unlock it." },
            { "NEW DONK: pull the lever. donk guaranteed.", "NEW DONK: generate a new sound in the selected style." },
            { "NOISE COLOUR: dark rumble to bright hiss.", "NOISE COLOUR: noise brightness." },
            { "NOISE LEVEL: a bit of hiss. or a lot.", "NOISE LEVEL: noise amount." },
            { "OCTAVE: up or down. bass lives low.", "OCTAVE: octave shift." },
            { "OTT DEPTH: how much OTT. yes, more.", "OTT DEPTH: overall amount." },
            { "OTT DOWNWARD: crush the loud bits.", "OTT DOWNWARD: downward compression." },
            { "OTT OUT: level after the crush.", "OTT OUT: output level." },
            { "OTT UPWARD: lift the quiet bits.", "OTT UPWARD: upward compression." },
            { "OUTPUT: master volume. don't clip, comrade.", "OUTPUT: master volume." },
            { "PHASER FEEDBACK: more resonance, more whoosh.", "PHASER FEEDBACK: resonance." },
            { "PITCH AMOUNT: how big the swoop.", "PITCH AMOUNT: pitch envelope depth." },
            { "PITCH TIME: how long the swoop.", "PITCH TIME: pitch envelope time." },
            { "PLAY: hold for C5, no DAW needed. wheel: note.", "PLAY: hold to preview a note. wheel: note." },
            { "PRESETS: wheel to flip through. right-click: rename / bin it.", "PRESETS: wheel to browse. right-click: rename / delete." },
            { "REDO: ok, it happened.", "REDO" },
            { "UNDO: never happened. nobody saw.", "UNDO" },
            { "RESET: back to square one. unlocks everything.", "RESET: initialise the sound and unlock every page." },
            { "REVERB DAMP: darker tail.", "REVERB DAMP: high frequency damping." },
            { "REVERB DECAY: how long the tail.", "REVERB DECAY: tail length." },
            { "REVERB DUCK: blooms in the gaps.", "REVERB DUCK: lowers the reverb while the note plays." },
            { "REVERB LOW CUT: keep the bass dry.", "REVERB LOW CUT: high-pass on the reverb." },
            { "REVERB SIZE: closet to warehouse.", "REVERB SIZE: room size." },
            { "SAVE: banger? keep it.", "SAVE: save as a preset." },
            { "SUB LEVEL: how much floor shake.", "SUB LEVEL: sub oscillator level." },
            { "SUB: sine an octave down. rattles the tracksuit.", "SUB: sine an octave down." },
            { "SWELL: fades in slow.", "SWELL: slow attack shape." },
            { "PLUCK: short and snappy.", "PLUCK: short decay shape." },
            { "SYNC: envelopes locked to tempo. on the beat, always.", "SYNC: envelope times follow the tempo." },
            { "TAME: keeps it from turning into harsh noise.", "TAME: limits harsh high frequency noise." },
            { "TONE: TONE into BODY. more bite.", "TONE: TONE modulation into BODY." },
            { "TONE: how hard it bites.", "TONE: brightness." },
            { "TRANSIENT ATTACK: more or less punch.", "TRANSIENT ATTACK: attack emphasis." },
            { "TRANSIENT SUSTAIN: more or less body.", "TRANSIENT SUSTAIN: sustain emphasis." },
            { "UAMEE: more donks on YouTube. click.", "UAMEE: YouTube channel." },
            { "UNISON DETUNE: how far apart. fat.", "UNISON DETUNE: voice detune." },
            { "VELOCITY > BRIGHT: hit harder, it shouts louder.", "VELOCITY > BRIGHT: velocity to brightness." },
            { "WIDE: unison spread. low end stays mono, relax.", "WIDE: unison spread. low end stays mono." },
            { "WIDTH: wider. bass stays mono, the club thanks you.", "WIDTH: stereo width. bass stays mono." },
            { "All locked: nothing left to roll. bold.", "All pages locked." },
            { "SERIOUS: plain, professional look. no animations.", "SERIOUS: plain, professional look. no animations." },
            { "COMB FEEDBACK: how long it rings. metal pipe territory.", "COMB FEEDBACK: how long it rings." },
            { "BASE FOLD: folds the wave back on itself. brassy, hollow, honky.", "BASE FOLD: wavefolding amount." },
            { "BODY FOLD: folds the wave back on itself. brassy, hollow, honky.", "BODY FOLD: wavefolding amount." },
            { "TONE FOLD: folds the wave back on itself. brassy, hollow, honky.", "TONE FOLD: wavefolding amount." },
            { "CLICK FOLD: folds the wave back on itself. brassy, hollow, honky.", "CLICK FOLD: wavefolding amount." },
            { "SHAPER DRIVE: how hard. level stays the same.", "SHAPER DRIVE: drive amount, level-matched." },
            { "BOING CURVE: drag up / down = how the drop bends. drag the right end = bounce. double-click: classic.", "PITCH CURVE: drag up / down = curve, drag the right end = bounce. double-click: reset." },
        };
        for (const auto& p : pairs) m[juce::String (juce::CharPointer_UTF8 (p[0]))] = juce::String (juce::CharPointer_UTF8 (p[1]));
        return m;
    }();
    if (const auto it = plain.find (tip); it != plain.end()) return it->second;
    return tip;
}

//==============================================================================
void RadiationSpinner::timerCallback()
{
    if (button == nullptr || ! button->isShowing() || ui::serious) return;   // SERIOUS: the sign isn't drawn
    const float dt = fast ? 1.0f / 60.0f : 1.0f / 15.0f;
    const bool locked = isLocked && isLocked();
    if (! fast && ! ui::awake()) return;                                   // idle: the sign rests (no redraws)
    if (! locked)                                                          // slow drift: ~1 turn a minute, the way it last spun
    {
        const float drift = spinDir * juce::MathConstants<float>::twoPi / 60.0f * dt;
        restAngle += drift; spinFrom += drift;
        if (std::abs (restAngle) > 1000.0f) { const float w = std::fmod (restAngle, juce::MathConstants<float>::twoPi); spinFrom += w - restAngle; restAngle = w; }
    }
    float ang = restAngle;
    if (anim > 0.0f)
    {
        anim = juce::jmax (0.0f, anim - dt / 0.7f);
        const float t = juce::jlimit (0.0f, 1.0f, (1.0f - anim) / 0.5f);  // quarter turn, eased out, in ~0.35 s
        ang = spinFrom + spinDir * juce::MathConstants<float>::halfPi * (1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t));
        if (anim <= 0.0f) { fast = false; startTimerHz (15); }
    }
    const float fry = (! locked && getCharge) ? juce::jlimit (0.0f, 1.0f, getCharge()) : 0.0f;
    auto& pr = button->getProperties();
    pr.set ("radAngle", ang);
    pr.set ("radFx", anim);
    pr.set ("radCharge", fry * fry * fryerPulse());
    if (! locked || fast) button->repaint();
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
        // the bar on a spring (normal themes): it overshoots a little and settles, like a mechanical needle
        vel[ch] = vel[ch] * 0.5f + (shown[ch] - disp[ch]) * 0.55f;
        disp[ch] = juce::jmax (0.0f, disp[ch] + vel[ch]);
        if (std::abs (vel[ch]) > 1.0e-4f) changed = true;
    }
    // Geiger tick: random clicks, more often the louder it is
    const float level = juce::jmax (shown[0], shown[1]);
    if (tick > 0.0f) { tick = juce::jmax (0.0f, tick - 0.34f); changed = true; }
    if (level > 0.003f) ui::poke();                                       // sound playing: the decorative loops stay awake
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
    if (tick > 0.0f && ! ui::serious)                                   // SERIOUS: no Geiger ticks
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
        const float lit = toX (ui::serious ? shown[ch] : disp[ch]);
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
    g.drawText (ui::serious ? juce::String ("dB") : juce::String (juce::CharPointer_UTF8 ("\xc2\xb5Sv/h")), juce::Rectangle<float> (b.getRight() - 24.0f, b.getY(), 22.0f, b.getHeight()),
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
        buf[i] = proc.scope[(w + i) & (S - 1)].load (std::memory_order_relaxed);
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
    const bool crt = ! ui::serious;                           // CLASSIC / MODERN / HEAVY: a CRT screen, SERIOUS: plain
    g.setColour (crt ? juce::Colour (0xff060c07) : ui::panel);
    g.fillRoundedRectangle (b, 3.0f);
    g.setColour (ui::charcoal);
    g.drawRoundedRectangle (b.reduced (0.5f), 3.0f, 1.2f);
    if (crt)
    {   // a faint lime tint + grid over the tube
        g.setColour (ui::lime.withAlpha (0.025f));
        g.fillRoundedRectangle (b.reduced (1.0f), 3.0f);
        g.setColour (ui::lime.withAlpha (0.05f));
        for (float x = b.getX() + 16.0f; x < b.getRight() - 2.0f; x += 16.0f) g.drawVerticalLine ((int) x, b.getY() + 1.0f, b.getBottom() - 1.0f);
        for (float y = b.getY() + 16.0f; y < b.getBottom() - 2.0f; y += 16.0f) g.drawHorizontalLine ((int) y, b.getX() + 1.0f, b.getRight() - 1.0f);
    }

    const float mid = b.getHeight() * 0.5f;
    g.setColour (crt ? ui::lime.withAlpha (0.15f) : ui::grid);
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
    if (crt) crtScreenFilter (g, b);                         // scanlines, vignette, glass reflection, bezel
}

