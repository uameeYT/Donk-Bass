// Part of PluginEditor.cpp (one translation unit: PluginEditor.cpp #includes every Editor_*.inc in order).
// Split only to keep the files small; never compile this file on its own.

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
    c ("btn_SERIOUS").setBounds (260, 380, 52, 22);                   // SERIOUS: the hint bar gave up ~54 px for it
    hint.setBounds (318, 379, 190, 24);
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
    styleStrip->setBounds (juce::Rectangle<int> (22, 131, 326, 26).expanded (StyleStrip::kOvershoot, 0));   // + overshoot margins
    donkIt->setBounds (48, 160, 180, 50);
    c ("btn_<").setBounds (25, 173, 20, 24);                            // same size + look as the preset arrows
    c ("btn_>").setBounds (231, 173, 20, 24);
    c ("btn_MORPH").setBounds (260, 163, 88, 44);
    c ("octave").setBounds (262, 212, 86, 22);                          // lines up with DEEP FRYER
    c ("weirdness").setBounds (22, 212, 232, 22);                       // under NEW DONK and its arrows
    rollCounter.setBounds (22, 236, 232, 10);                           // ROLLS 00042, under DEEP FRYER, clear of the plate's edge
    confetti.setBounds (getLocalBounds());
    c ("fxled").setBounds (pageTabs[FxPage]->getX() + 1, pageTabs[FxPage]->getY() + 4, 20, 20);   // 20 px to click (the LED draws centred, same size)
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

    // ADV (left column, 340 wide): the ALGORITHM diagram on top, then four equal operator rows:
    //   [ OP tab ][ WAVE ][ RATIO ][ FB ][ LEVEL ]      LEVEL: BASE = TRIM, BODY = DONK, TONE = TONE, CLICK = CLICK
    const int colW = 340, stripH = 40;
    algoPlate = { M, 124, colW, 72 };
    c ("algoview").setBounds (algoPlate.reduced (3));
    c ("tame").setBounds ({});                                       // TAME lives in the ALGORITHM editor now
    const int stripY[kOps] = { 201, 244, 287, 330 };
    for (int k = 0; k < kOps; ++k) strips[k] = { M, stripY[k], colW, stripH };
    for (int r = 0; r < 3; ++r) rows[r] = {};
    const char* levelIds[kOps] = { "trim", "donk", "tone", "click" };
    for (int op = 0; op < kOps; ++op)
    {
        const int sx = strips[op].getX(), sy = strips[op].getY();
        tabs[op]->setBounds (sx + 4, sy + 4, 56, 32);
        waves[op]->setBounds (sx + 64, sy + 14, 112, 23);
        ratios[op]->setBounds (sx + 180, sy + 14, 62, 23);
        c (DonkBassProcessor::opPrefix (op) + "fb").setBounds (sx + 246, sy + 15, 40, 21);
        c (levelIds[op]).setBounds (sx + 290, sy + 15, 46, 21);
    }
    for (auto* id : { "tone_route", "click_route", "click_fixed" }) c (id).setBounds (0, 0, 0, 0);   // in the ALGORITHM picker / CLICK's RATIO menu now
    envPanel = { 366, 124, W - M - 366, 248 };
    for (int op = 0; op < kOps; ++op)
        envs[op]->setBounds (envPanel.getX() + 3, envPanel.getY() + 4, 312, EnvelopeView::kTitleH + 160 + EnvelopeView::kReadoutH);
    const char* tools[7] = { "env_sync", "shape0", "shape1", "shape2", "shape3", "copy", "paste" };
    for (int i = 0; i < 7; ++i)
        c (tools[i]).setBounds (envPanel.getX() + 3 + i * 45, envPanel.getY() + 204, 42, 20);
    for (int op = 0; op < kOps; ++op)                       // the shown operator's SOFT + START PHASE, under its envelope
    {
        const auto pre = DonkBassProcessor::opPrefix (op);
        if (op > 0)
        {
            c (pre + "soft").setBounds (envPanel.getX() + 3, envPanel.getY() + 226, 124, 20);
            c (pre + "fold").setBounds (envPanel.getX() + 131, envPanel.getY() + 226, 58, 20);
        }
        else c (pre + "fold").setBounds (envPanel.getX() + 3, envPanel.getY() + 226, 186, 20);   // BASE: no SOFT, a wide FOLD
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
    c ("pitch_amt").setBounds (barAt (morePlates[0], 0).withWidth (130));
    c ("pitch_time").setBounds (barAt (morePlates[0], 1).withWidth (130));
    c ("pitch_curve_view").setBounds (morePlates[0].getX() + 146, morePlates[0].getY() + 22, morePlates[0].getWidth() - 156, 52);
    c ("flt_mode").setBounds (morePlates[2].getRight() - 82, morePlates[2].getY() + 3, 74, 18);
    c ("glide").setBounds (barAt (morePlates[1], 0));
    c ("legato").setBounds (barAt (morePlates[1], 1));
    c ("noise_level").setBounds (barAt (morePlates[5], 0));
    c ("noise_colour").setBounds (barAt (morePlates[5], 1));
    c ("noise_follow").setBounds (morePlates[5].getRight() - 134, morePlates[5].getY() + 2, 126, 20);   // wide enough for "FOLLOWS CLICK"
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
    c ("uni_on").setBounds (morePlates[6].getRight() - 60, morePlates[6].getY() + 2, 52, 20);   // in the title row, like NOISE FOLLOWS (20 px)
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
        c ("shp_type").setBounds (sx - 170, sy, 170, 24);
        c ("fx_on").setBounds (M, 124, kChainX - M - 4, 30);
    }

    invalidateBackgrounds();                                   // layout changed: every page's picture is stale
}

void DonkBassEditor::invalidateBackgrounds()
{
    for (int i = 0; i < kNumPages; ++i)
    {
        bgDirty[i] = true;
        for (int t = 0; t < 3; ++t)
        {
            themeOk[i][t] = false;
            if (i != page) pageBg[i][t] = juce::Image();    // other pages: free the memory, redrawn when shown
        }
    }
    renderBackground();
}

void DonkBassEditor::trimBackgrounds()
{
    // RAM: keep only what can be shown without waiting: the current page in every theme a style wipe may need right
    // now, every other page only in the lit theme (switching back stays instant). The rest is redrawn on demand.
    const int lit = shownTheme();
    for (int i = 0; i < kNumPages; ++i)
        for (int t = 0; t < 3; ++t)
            if (t != lit && (i != page || serious))
            {
                pageBg[i][t] = juce::Image();
                themeOk[i][t] = false;
            }
}

void DonkBassEditor::renderBackground()
{
    // the page changed (or its artwork did): only the lit theme is drawn now, the other two when a style change needs them
    if (getWidth() <= 0 || envs[0] == nullptr) return;
    for (int t = 0; t < 3; ++t) themeOk[page][t] = false;
    bgDirty[page] = false;
    renderTheme (shownTheme());
}

void DonkBassEditor::renderTheme (int theme)
{
    theme = juce::jlimit (0, 2, theme);
    if (getWidth() <= 0 || envs[0] == nullptr) return;
    const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    const float scale = juce::jlimit (1.0f, 4.0f, (display != nullptr ? (float) display->scale : 1.0f) * userZoom);
    // Software image type, opaque 24-bit: never backed by GPU memory. Re-drawn only when the page / theme changes.
    const int bw = (int) std::ceil ((float) getWidth() * scale), bh = (int) std::ceil ((float) getHeight() * scale);
    auto& background = pageBg[page][theme];
    if (! background.isValid() || background.getWidth() != bw || background.getHeight() != bh)   // same size: reuse the memory
        background = juce::Image (juce::Image::RGB, bw, bh, false, juce::SoftwareImageType());
    themeOk[page][theme] = true;
    juce::Graphics g (background);
    g.addTransform (juce::AffineTransform::scale (scale));
    bgTheme = theme;
    ui::serious = serious;
    paintBackground (g);
}

void DonkBassEditor::ensureThemes (float fromPos, int to)
{
    if (serious) { fromPos = 1.0f; to = 1; }                         // SERIOUS: one look, no wipe
    // a wipe from fromPos to `to` shows every theme in between (CLASSIC -> HEAVY passes through MODERN): draw them first
    if (bgDirty[page]) { renderBackground(); }
    const int lo = juce::jlimit (0, 2, (int) std::floor (juce::jmin (fromPos, (float) to)));
    const int hi = juce::jlimit (0, 2, (int) std::ceil (juce::jmax (fromPos, (float) to)));
    for (int t = lo; t <= hi; ++t)
        if (! themeOk[page][t] || ! pageBg[page][t].isValid()) renderTheme (t);
}

void DonkBassEditor::paint (juce::Graphics& g)
{
    // static layers are cached (cheap repaints). The style strip's slide wipes one theme's look over the other:
    // left of a ragged front = the higher theme, right of it = the lower one; the front travels with the lime box.
    ui::serious = serious;                                           // the shared drawing code follows this window's mode
    const float wp = serious ? 1.0f                                  // SERIOUS: one black look whatever the style
                             : styleStrip != nullptr ? juce::jlimit (0.0f, 2.0f, styleStrip->wipePos()) : (float) proc.easyStyle;
    const int lo = juce::jlimit (0, 2, (int) std::floor (wp)), hi = juce::jmin (2, lo + 1);
    const float f = wp - (float) lo;
    const bool wiping = hi != lo && f > 0.001f;
    if (! themeOk[page][lo] || ! pageBg[page][lo].isValid() || (wiping && (! themeOk[page][hi] || ! pageBg[page][hi].isValid())))
        ensureThemes ((float) lo, wiping ? hi : lo);                // safety net: normally drawn before the slide starts
    if (! pageBg[page][lo].isValid()) { g.fillAll (ui::bgBottom); return; }   // (opaque window: never leave it unpainted)
    g.drawImage (pageBg[page][lo], getLocalBounds().toFloat());
    if (wiping && pageBg[page][hi].isValid())
    {
        const float W = (float) getWidth(), H = (float) getHeight();
        const float edge = -30.0f + f * (W + 60.0f);                 // the front, a little past both sides at 0 / 1
        juce::Path clip;
        clip.startNewSubPath (0.0f, 0.0f);
        {
            const auto front = WipeFront::frontLine (edge, H);
            juce::Path::Iterator it (front);
            while (it.next()) if (it.elementType != juce::Path::Iterator::closePath) clip.lineTo (it.x1, it.y1);
        }
        clip.lineTo (0.0f, H);
        clip.closeSubPath();
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (clip);
        g.drawImage (pageBg[page][hi], getLocalBounds().toFloat());
    }
}

static void recessedPlate (juce::Graphics& g, juce::Rectangle<float> plate, int shadow)
{
    if (ui::serious)
    {   // SERIOUS: a black panel set into the faceplate. Light from the top left: the faceplate's edge throws a shadow
        // into it along the top and left, its bottom and right lips catch the light
        juce::ignoreUnused (shadow);
        g.setColour (juce::Colour (0xff1a1d1f));
        g.fillRoundedRectangle (plate, 3.0f);
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip;
            clip.addRoundedRectangle (plate, 3.0f);
            g.reduceClipRegion (clip);
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f), 0.0f, plate.getY(),
                                                     juce::Colours::black.withAlpha (0.0f), 0.0f, plate.getY() + 10.0f, false));
            g.fillRect (plate.withHeight (10.0f));
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.4f), plate.getX(), 0.0f,
                                                     juce::Colours::black.withAlpha (0.0f), plate.getX() + 8.0f, 0.0f, false));
            g.fillRect (plate.withWidth (8.0f));
        }
        g.setColour (juce::Colour (0xff050606));
        g.drawRoundedRectangle (plate.reduced (0.5f), 3.0f, 1.2f);
        g.setColour (juce::Colour (0x1effffff));                           // lit lips: bottom + right
        g.drawHorizontalLine ((int) plate.getBottom() - 1, plate.getX() + 3, plate.getRight() - 3);
        g.drawVerticalLine ((int) plate.getRight() - 1, plate.getY() + 3, plate.getBottom() - 3);
        g.setColour (juce::Colour (0x10ffffff));                           // the faceplate's edge just outside, catching the light
        g.drawHorizontalLine ((int) plate.getBottom() + 1, plate.getX() + 2, plate.getRight() - 1);
        return;
    }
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

    const bool S = serious;                                // SERIOUS: black vintage rack gear, no grime / rust / Chornobyl
    if (S)
    {   // black brushed panel: a soft top-to-bottom shade + fine horizontal grain
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff25292b), 0.0f, 0.0f, juce::Colour (0xff17191b), 0.0f, H, false));   // a touch lighter, so shadows read
        g.fillAll();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.035f), 0.0f, 0.0f,               // studio light from the top left
                                                 juce::Colours::black.withAlpha (0.12f), W, H, true));
        g.fillAll();
        juce::Random grain (0x81F);
        for (float y = 0.0f; y < H; y += 1.5f)
        {
            g.setColour ((grain.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.012f + 0.02f * grain.nextFloat()));
            g.fillRect (0.0f, y, W, 0.7f);
        }
        // one brushed panel everywhere (header included); only the plague doctor's plain black ledge under the header
        g.setColour (juce::Colour (0xff0a0b0c));
        g.fillRect (0, 65, Wi, 7);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine (65, 0.0f, W);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x55000000), 0.0f, 72.0f, juce::Colour (0x00000000), 0.0f, 84.0f, false));
        g.fillRect (0, 72, Wi, 12);
    }
    else
    {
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

    if (! dust.isValid() || dust.getWidth() != Wi || dust.getHeight() != Hi)   // grime over the chrome, under the controls:
    {                                                                          // drawn once at 1x (soft anyway), then reused
        dust = juce::Image (juce::Image::ARGB, Wi, Hi, true, juce::SoftwareImageType());
        juce::Graphics dg (dust);
        drawGrime (dg, Wi, Hi);
    }
    g.drawImage (dust, juce::Rectangle<float> (0.0f, 0.0f, W, H));
    }   // (end of the normal look's walls, tape and dust)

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
        if (! S) drawRustStreaks (g, (float) easyTop.getX(), (float) easyTop.getRight(), (float) easyTop.getBottom(), 5, 4.0f, 55);
    }
    else if (page == Adv)
    {
        recessedPlate (g, algoPlate.toFloat(), 8);                   // the ALGORITHM diagram
        for (int k = 0; k < kOps; ++k)
        {
            const auto st = strips[k].toFloat();
            recessedPlate (g, st, 8);
            g.setFont (ui::font (8.0f, true));
            g.setColour (ui::dim.withAlpha (0.8f));
            g.drawText ("WAVE",  (int) st.getX() + 64,  (int) st.getY() + 2, 112, 11, juce::Justification::centred);
            g.drawText ("RATIO", (int) st.getX() + 180, (int) st.getY() + 2, 62,  11, juce::Justification::centred);
            g.drawText ("FB",    (int) st.getX() + 246, (int) st.getY() + 2, 40,  11, juce::Justification::centred);
            g.drawText (k == 0 ? "TRIM" : "LEVEL", (int) st.getX() + 290, (int) st.getY() + 2, 46, 11, juce::Justification::centred);
        }
        const auto ep = envPanel.toFloat();
        recessedPlate (g, ep, 10);
        softShadowRect (g, envs[0]->getBounds().toFloat().withTrimmedTop ((float) EnvelopeView::kTitleH)
                              .withTrimmedBottom ((float) EnvelopeView::kReadoutH), 10, 3.0f, 0.8f, 4.0f);
        if (! S) drawRustStreaks (g, (float) envPanel.getX(), (float) envPanel.getRight(), (float) envPanel.getBottom(), 7, 4.0f, 51);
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
            const auto& row = fxRows()[(size_t) (ott ? kOttRow : shownFx)];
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
    if (! S)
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
    if (! S)
    {
    g.drawImage (grimeOverlay (grime, Wi, Hi), juce::Rectangle<float> (0.0f, 0.0f, W, H));
    drawWearSplotches (g, W, H);                                     // more rust + grime splotches
    paintTheme (g, bgTheme);
    }                                         // CLASSIC / MODERN / HEAVY look (labels + logo stay clean on top)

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

    if (! S)
    {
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
    }   // (end of cracks + leaking glow)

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
    if (! S)                                                    // SERIOUS: a clean panel, no screws
    {
        drawRustyScrew (g, 11.0f, 11.0f, 5.0f, 0.5f, false, false);
        drawRustyScrew (g, W - 11.0f, 11.0f, 5.0f, 2.1f, true, false);
        drawRustyScrew (g, 11.0f, H - 11.0f, 5.0f, 0.6f, false, true);
    }
    // (bottom-right corner: the resize grip sits where that screw was)
}

//---------------------------------------------------------------- theme flair (2026-12): small, faint, page-wide
// CLASSIC: an enamel nameplate of a made-up Soviet home computer, an inventory sticker, an OTK stamp.
// MODERN: frosted glass on the plates, mono micro-labels + hairlines. HEAVY: an exclusion-zone plate, reactor-desk hints.
static void enamelPlate (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, float alpha)
{
    g.setColour (juce::Colours::black.withAlpha (0.3f * alpha));
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), 2.0f);
    g.setColour (juce::Colour (0xffd9cfb8).withAlpha (alpha));                  // cream enamel
    g.fillRoundedRectangle (r, 2.0f);
    g.setColour (juce::Colour (0xffb8322a).withAlpha (alpha));                  // red band on the left
    g.fillRoundedRectangle (r.withWidth (r.getHeight() * 0.9f), 2.0f);
    g.setColour (juce::Colour (0xff6b6152).withAlpha (alpha));
    g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 0.8f);
    juce::Random chip ((juce::int64) (r.getX() * 7.0f));                         // enamel chips
    for (int i = 0; i < 4; ++i)
    {
        g.setColour (juce::Colour (0xff3a342b).withAlpha (0.5f * alpha));
        g.fillEllipse (r.getX() + chip.nextFloat() * r.getWidth(), r.getY() + chip.nextFloat() * r.getHeight(), 1.4f, 1.1f);
    }
    g.setFont (ui::font (r.getHeight() * 0.62f, true));
    g.setColour (juce::Colour (0xff2a241c).withAlpha (alpha));
    g.drawText (text, r.withTrimmedLeft (r.getHeight() * 0.9f + 2.0f).toNearestInt(), juce::Justification::centred);
}

static void inkStamp (juce::Graphics& g, juce::Point<float> c, const juce::String& text, float h, float angle, float alpha)
{
    juce::Graphics::ScopedSaveState ss (g);
    g.addTransform (juce::AffineTransform::rotation (angle, c.x, c.y));
    const auto f = ui::font (h * 0.62f, true);
    const float w = juce::GlyphArrangement::getStringWidth (f, text) + h * 0.9f;
    const juce::Rectangle<float> r (c.x - w * 0.5f, c.y - h * 0.5f, w, h);
    const auto ink = juce::Colour (0xff4a4fb0);                                  // violet-blue stamp ink
    g.setColour (ink.withAlpha (alpha));
    g.drawRoundedRectangle (r, h * 0.45f, 1.1f);
    g.drawRoundedRectangle (r.reduced (1.8f), h * 0.4f, 0.6f);
    g.setFont (f);
    g.drawText (text, r.toNearestInt(), juce::Justification::centred);
    juce::Random gaps ((juce::int64) (c.x * 3.0f + c.y));                       // a patchy stamp: bits missing
    for (int i = 0; i < 6; ++i)
    {
        g.setColour (juce::Colour (0xff2b3033).withAlpha (0.55f));
        g.fillEllipse (r.getX() + gaps.nextFloat() * w, r.getY() + gaps.nextFloat() * h, 1.6f, 1.2f);
    }
}

static void inventorySticker (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, float alpha)
{
    juce::Path s;                                                                // top-right corner peeled back
    const float k = r.getHeight() * 0.55f;
    s.startNewSubPath (r.getX(), r.getY());
    s.lineTo (r.getRight() - k, r.getY());
    s.lineTo (r.getRight(), r.getY() + k);
    s.lineTo (r.getRight(), r.getBottom());
    s.lineTo (r.getX(), r.getBottom());
    s.closeSubPath();
    g.setColour (juce::Colours::black.withAlpha (0.25f * alpha));
    g.fillPath (s, juce::AffineTransform::translation (0.0f, 0.8f));
    g.setColour (juce::Colour (0xffe9e4d6).withAlpha (alpha));
    g.fillPath (s);
    juce::Path flap;
    flap.addTriangle (r.getRight() - k, r.getY(), r.getRight(), r.getY() + k, r.getRight() - k, r.getY() + k);
    g.setColour (juce::Colour (0xffc9c2b0).withAlpha (alpha));
    g.fillPath (flap);
    g.setColour (juce::Colour (0xff22201c).withAlpha (0.8f * alpha));             // a little barcode + the number
    juce::Random bars (77);
    float x = r.getX() + 2.0f;
    for (int i = 0; i < 9; ++i) { const float bw = bars.nextBool() ? 0.6f : 1.2f; g.fillRect (x, r.getY() + 1.5f, bw, r.getHeight() - 3.0f); x += bw + 0.8f; }
    g.setFont (ui::font (r.getHeight() * 0.62f, true));
    g.drawText (text, juce::Rectangle<float> (x + 2.0f, r.getY(), r.getRight() - k - x - 2.0f, r.getHeight()).toNearestInt(),
                juce::Justification::centredLeft);
}

static void glassPlate (juce::Graphics& g, juce::Rectangle<float> r)
{
    // frosted glass: a soft sheen over the top part, a thin bright top edge
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.045f), 0.0f, r.getY(),
                                             juce::Colours::white.withAlpha (0.0f), 0.0f, r.getY() + r.getHeight() * 0.55f, false));
    g.fillRoundedRectangle (r, 5.0f);
    juce::ColourGradient edge (juce::Colours::white.withAlpha (0.0f), r.getX(), 0.0f, juce::Colours::white.withAlpha (0.0f), r.getRight(), 0.0f, false);
    edge.addColour (0.5, juce::Colours::white.withAlpha (0.16f));
    g.setGradientFill (edge);
    g.fillRect (r.getX() + 4.0f, r.getY() + 0.5f, r.getWidth() - 8.0f, 0.8f);
}

static void microLabel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, juce::Justification j, float alpha)
{
   #if JUCE_MAJOR_VERSION >= 8
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), r.getHeight() * 0.85f, juce::Font::plain)));
   #else
    g.setFont (juce::Font (juce::Font::getDefaultMonospacedFontName(), r.getHeight() * 0.85f, juce::Font::plain));
   #endif
    g.setColour (ui::light.withAlpha (alpha));
    g.drawText (text, r.toNearestInt(), j);
}

static void zonePlate (juce::Graphics& g, juce::Rectangle<float> r, float alpha)
{
    // weathered exclusion-zone plate: yellow, black border, trefoil + "ЗОНА ОТЧУЖДЕНИЯ"-style text, rust spots
    g.setColour (juce::Colours::black.withAlpha (0.3f * alpha));
    g.fillRect (r.translated (0.0f, 1.0f));
    g.setColour (juce::Colour (0xffd9b52a).withAlpha (0.75f * alpha));
    g.fillRect (r);
    g.setColour (juce::Colour (0xff15130f).withAlpha (0.8f * alpha));
    g.drawRect (r.reduced (1.0f), 1.0f);
    g.fillPath (trefoilPath (r.getX() + r.getHeight() * 0.55f, r.getCentreY(), r.getHeight() * 0.28f, 0.2f));
    g.setFont (ui::font (r.getHeight() * 0.5f, true));
    g.drawText (utf8 ("\xd0\x97\xd0\x9e\xd0\x9d\xd0\x90"), r.withTrimmedLeft (r.getHeight() * 1.1f).toNearestInt(), juce::Justification::centred);   // ЗОНА
    juce::Random rust ((juce::int64) r.getX());
    for (int i = 0; i < 7; ++i)
    {
        const float rr = 1.0f + rust.nextFloat() * 2.2f;
        g.setColour (juce::Colour (0xff6a3412).withAlpha ((0.35f + 0.3f * rust.nextFloat()) * alpha));
        g.fillEllipse (r.getX() + rust.nextFloat() * r.getWidth(), r.getY() + rust.nextFloat() * r.getHeight(), rr, rr * 0.8f);
    }
}

static void rodIndicators (juce::Graphics& g, juce::Rectangle<float> r, int n, float alpha)
{
    // a reactor desk's control-rod position strip: little vertical gauges, each rod at its own depth
    juce::Random rods (1986);
    const float step = r.getWidth() / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const auto cell = juce::Rectangle<float> (r.getX() + (float) i * step + 0.6f, r.getY(), step - 1.2f, r.getHeight());
        g.setColour (juce::Colour (0xff0b0c0a).withAlpha (0.6f * alpha));
        g.fillRect (cell);
        const float depth = 0.2f + 0.75f * rods.nextFloat();
        g.setColour (juce::Colour (0xffe0a030).withAlpha (0.45f * alpha));
        g.fillRect (cell.withTrimmedTop (cell.getHeight() * depth).reduced (0.4f, 0.0f));
    }
}

//---------------------------------------------------------------- themes (follow the EASY style: CLASSIC / MODERN / HEAVY)
// Drawn over the panel, the plates and the grime, under the knob labels, the logo and the controls. The layout isn't one
// centred stack like DONK RISER: the EASY artwork hangs off the NEW DONK button (top-left plate), the rest is page-wide.
void DonkBassEditor::paintTheme (juce::Graphics& g, int theme)
{
    const float W = (float) getWidth(), H = (float) getHeight();
    juce::Random rnd (4242 + theme);
    const auto top = easyTop.toFloat().reduced (2.0f);
    const juce::Point<float> dc = donkIt != nullptr ? donkIt->getBounds().toFloat().getCentre()
                                                    : juce::Point<float> (138.0f, 185.0f);   // NEW DONK's centre

    if (theme == 1)
    {   // ---- MODERN: frosted glass on the plates, mono micro-labels + hairlines, a very faint gauge face round NEW DONK
        if (page == Easy)       for (auto r : { easyTop, scopePanel, easyKnobs }) glassPlate (g, r.toFloat());
        else if (page == Adv)   { glassPlate (g, algoPlate.toFloat()); glassPlate (g, envPanel.toFloat()); for (auto& r : strips) glassPlate (g, r.toFloat()); }
        else if (page == More)  for (auto& r : morePlates) glassPlate (g, r.toFloat());
        else                    glassPlate (g, fxStrip.toFloat().expanded (2.0f, 2.0f));
        g.setColour (juce::Colours::white.withAlpha (0.07f));                    // hairlines
        g.fillRect (16.0f, 121.5f, W - 32.0f, 0.5f);
        g.fillRect (16.0f, 375.5f, W - 32.0f, 0.5f);
        microLabel (g, { W - 216.0f, 73.0f, 200.0f, 9.0f }, "FM-4OP  /  MONO  /  81FM  /  48K", juce::Justification::centredRight, 0.22f);
        if (page != Easy) return;
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (top.toNearestInt());
        for (float r : { 112.0f, 134.0f, 160.0f, 190.0f })
        {
            g.setColour (ui::lime.withAlpha (r < 120.0f ? 0.05f : 0.03f));
            g.drawEllipse (dc.x - r, dc.y - r, 2.0f * r, 2.0f * r, 1.0f);
        }
        for (int k = 0; k < 64; ++k)
        {
            const float a = (float) k * juce::MathConstants<float>::twoPi / 64.0f;
            const float r0 = 114.0f, r1 = k % 4 == 0 ? 128.0f : 119.0f;
            g.setColour (ui::lime.withAlpha (k % 4 == 0 ? 0.07f : 0.04f));
            g.drawLine (dc.x + std::sin (a) * r0, dc.y - std::cos (a) * r0, dc.x + std::sin (a) * r1, dc.y - std::cos (a) * r1, 1.0f);
        }
        return;
    }

    if (theme == 0)
    {   // ---- CLASSIC: an 80s home-computer / rack unit, kept subtle: warm and brushed, an Atari-style rainbow under the
        // toolbar, a ZX Spectrum-style badge (pixel trefoil + four diagonal bands) in the bottom strip, amber CRT glow
        g.setColour (juce::Colour (0xffc08a48).withAlpha (0.065f));       // warm, yellowed
        g.fillAll();
        for (float y = 124.0f; y < 372.0f; y += 2.0f)
        {   // brushed aluminium: faint horizontal grain over the body
            g.setColour (juce::Colours::white.withAlpha (0.012f + 0.022f * rnd.nextFloat()));
            const float x0 = 16.0f + rnd.nextFloat() * 40.0f, x1 = W - 16.0f - rnd.nextFloat() * 40.0f;
            g.fillRect (x0, y, x1 - x0, 0.6f);
        }
        {   // Atari rainbow: 1 px lines stepping through the hues, in the gap between the toolbar and the seam
            const juce::Colour bands[5] = { juce::Colour (0xffe0602a), juce::Colour (0xffe8b04a), juce::Colour (0xff7cc040),
                                            juce::Colour (0xff30b0c8), juce::Colour (0xff5070e0) };
            for (int i = 0; i < 5; ++i)
            {
                const float y = 116.5f + (float) i * 0.9f;
                juce::ColourGradient cg (bands[i].withAlpha (0.0f), 16.0f, y, bands[i].withAlpha (0.0f), W - 16.0f, y, false);
                cg.addColour (0.15, bands[i].withAlpha (0.2f));
                cg.addColour (0.85, bands[i].withAlpha (0.2f));
                g.setGradientFill (cg);
                g.fillRect (16.0f, y, W - 32.0f, 0.9f);
            }
        }
        {   // ZX Spectrum-style badge in the bottom strip, left of the credit: an 8 x 8 pixel trefoil, then 4 slanted bands
            const float bx = 122.0f, by = 409.0f, px = 2.0f;                 // clear of REACTOR 4 and the credit
            static const char* const tre[8] = { "..XXXX..", ".X.XX.X.", "XXX..XXX", "XXX..XXX",
                                                "XX.XX.XX", "...XX...", "..XXXX..", "..XXXX.." };
            for (int r = 0; r < 8; ++r)
                for (int c = 0; c < 8; ++c)
                    if (tre[r][c] == 'X')
                    {   // dithered: every other pixel a shade lighter, like a cheap 2-colour sprite
                        g.setColour (juce::Colour (0xffe8b04a).withAlpha (((r + c) & 1) ? 0.28f : 0.4f));
                        g.fillRect (bx + (float) c * px, by + (float) r * px, px, px);
                    }
            const juce::Colour zx[4] = { juce::Colour (0xffd83a2a), juce::Colour (0xffe8c838), juce::Colour (0xff3ab04a),
                                         juce::Colour (0xff2aa8d8) };
            const float sx = bx + 24.0f, h = 16.0f, bw = 5.0f, slant = 9.0f;
            for (int i = 0; i < 4; ++i)
            {
                juce::Path band;
                const float x = sx + (float) i * bw;
                band.startNewSubPath (x + slant, by);       band.lineTo (x + slant + bw, by);
                band.lineTo (x + bw, by + h);               band.lineTo (x, by + h);
                band.closeSubPath();
                g.setColour (zx[i].withAlpha (0.38f));
                g.fillPath (band);
            }
            g.setFont (ui::font (7.5f, true));                              // the model badge next to it, faded
            g.setColour (juce::Colour (0xffd8cfc0).withAlpha (0.3f));
            g.drawText ("DB-81  48K", juce::Rectangle<float> (sx + 4.0f * bw + slant + 5.0f, by, 60.0f, h).toNearestInt(),
                        juce::Justification::centredLeft);
        }
        if (page == Easy)
        {   // amber phosphor glow round the live view, like an old CRT, with a few pixel steps at its corners
            const auto sp = scopePanel.toFloat().reduced (3.0f);
            for (int k = 1; k <= 4; ++k)
            {
                g.setColour (juce::Colour (0xffffb04a).withAlpha (0.05f / (float) k));
                g.drawRoundedRectangle (sp.reduced ((float) k * 1.5f), 4.0f, 2.0f);
            }
            g.setColour (juce::Colour (0xffffb04a).withAlpha (0.14f));
            for (int k = 0; k < 4; ++k)
            {
                g.fillRect (sp.getRight() - 4.0f - (float) k * 2.0f, sp.getBottom() - 2.0f - (float) (3 - k) * 2.0f, 2.0f, 2.0f);
                g.fillRect (sp.getX() + 2.0f + (float) k * 2.0f, sp.getY() + (float) (3 - k) * 2.0f, 2.0f, 2.0f);
            }
        }
        // the made-up Soviet home computer's enamel nameplate + its year, an inventory sticker, an OTK stamp
        enamelPlate (g, { 418.0f, 409.0f, 52.0f, 12.0f }, utf8 ("\xd0\x94\xd0\x91-86"), 0.5f);   // DB-86 in Cyrillic
        stencilText (g, "1986", 426.0f, 423.0f, 4.5f, juce::Colour (0xffd8cfc0).withAlpha (0.25f));
        inventorySticker (g, { W - 84.0f, 74.0f, 62.0f, 9.0f }, utf8 ("\xd0\x98\xd0\x9d\xd0\x92 0442"), 0.45f);   // INV 0442 in Cyrillic
        inkStamp (g, { 246.0f, 415.0f }, utf8 ("\xd0\x9e\xd0\xa2\xd0\x9a 3"), 13.0f, -0.18f, 0.32f);              // OTK 3 in Cyrillic
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), W * 0.5f, H * 0.5f,
                                                 juce::Colour (0xff1a1006).withAlpha (0.22f), 0.0f, 0.0f, true));
        g.fillAll();
        return;
    }

    // ---- HEAVY: absolutely filthy. darker, soot, rust bleeding from the screws, oil, splatter, scratches
    if (page == Easy)
    {   // a huge faded trefoil behind NEW DONK, cracks running out of it across the plate
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (top.toNearestInt());
        const auto t = trefoilPath (dc.x, dc.y, 150.0f, 0.3f);
        g.setColour (juce::Colour (0xff12100c).withAlpha (0.3f));
        g.fillPath (t);
        g.setColour (juce::Colour (0xffb08a3a).withAlpha (0.07f));
        g.strokePath (t, juce::PathStrokeType (1.2f));
        for (int c = 0; c < 9; ++c)
        {
            float a = rnd.nextFloat() * juce::MathConstants<float>::twoPi, r = 60.0f + rnd.nextFloat() * 10.0f;
            juce::Path crack;
            crack.startNewSubPath (dc.x + std::sin (a) * r, dc.y - std::cos (a) * r);
            while (r < 260.0f)
            {
                r += 10.0f + rnd.nextFloat() * 22.0f;
                a += (rnd.nextFloat() - 0.5f) * 0.25f;
                crack.lineTo (dc.x + std::sin (a) * r, dc.y - std::cos (a) * r);
            }
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.strokePath (crack, juce::PathStrokeType (1.4f));
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.strokePath (crack, juce::PathStrokeType (0.8f), juce::AffineTransform::translation (0.8f, 0.8f));
        }
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), dc.x, dc.y,
                                                 juce::Colours::black.withAlpha (0.45f), top.getRight(), top.getY(), true));
        g.fillRect (top);
    }
    // the exclusion-zone plate in the bottom strip, the reactor desk's rod-position strip under the header plates,
    // worn painted cell numbers next to it
    zonePlate (g, { 214.0f, 408.0f, 64.0f, 16.0f }, 0.6f);
    rodIndicators (g, { 318.0f, 57.0f, 160.0f, 6.0f }, 24, 0.7f);
    stencilText (g, "17-44", 484.0f, 57.0f, 6.0f, juce::Colour (0xffb08a3a).withAlpha (0.3f));
    stencilText (g, utf8 ("\xd0\x91\xd0\x9b\xd0\x9e\xd0\x9a 4"), W - 70.0f, 75.0f, 7.0f, juce::Colour (0xffb08a3a).withAlpha (0.25f));   // BLOK 4 in Cyrillic
    g.setColour (juce::Colours::black.withAlpha (0.14f));
    g.fillAll();
    for (int k = 0; k < 46; ++k)
    {   // soot blotches (soft: a few stacked ellipses)
        const float x = rnd.nextFloat() * W, y = rnd.nextFloat() * H, r = 10.0f + rnd.nextFloat() * 45.0f;
        const juce::Colour c = rnd.nextBool() ? juce::Colour (0xff0b0907) : juce::Colour (0xff2a1d10);
        for (int i = 3; i >= 1; --i)
        {
            const float rr = r * (float) i / 3.0f;
            g.setColour (c.withAlpha (0.045f));
            g.fillEllipse (x - rr, y - rr * 0.8f, 2.0f * rr, 1.6f * rr);
        }
    }
    const juce::Point<float> screws[] = { { 11.0f, 11.0f }, { W - 11.0f, 11.0f }, { 22.0f, 84.0f }, { W - 22.0f, 84.0f },
                                          { 22.0f, 128.0f }, { W - 22.0f, 128.0f }, { 22.0f, 260.0f }, { W - 22.0f, 260.0f },
                                          { 22.0f, 380.0f }, { W - 22.0f, 380.0f } };
    for (auto sc : screws)
        for (int k = 0; k < 3; ++k)
        {   // rust runs down from every screw / plate corner
            const float x = sc.x + (rnd.nextFloat() - 0.5f) * 8.0f, len = 30.0f + rnd.nextFloat() * 110.0f, w = 1.5f + rnd.nextFloat() * 3.5f;
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff7a3e16).withAlpha (0.45f), x, sc.y,
                                                     juce::Colour (0xff4a2a10).withAlpha (0.0f), x, sc.y + len, false));
            g.fillRoundedRectangle (x - w * 0.5f, sc.y, w, len, w * 0.5f);
        }
    for (int k = 0; k < 7; ++k)
    {   // oil smudges: brown-yellow sheen
        const float x = rnd.nextFloat() * W, y = 60.0f + rnd.nextFloat() * (H - 60.0f), r = 20.0f + rnd.nextFloat() * 40.0f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3d2f12).withAlpha (0.28f), x, y,
                                                 juce::Colour (0xff3d2f12).withAlpha (0.0f), x + r, y, true));
        g.fillEllipse (x - r, y - r * 0.6f, 2.0f * r, 1.2f * r);
    }
    for (int k = 0; k < 14; ++k)
    {   // splatter: a blob + droplets
        const float x = rnd.nextFloat() * W, y = rnd.nextFloat() * H;
        g.setColour (juce::Colour (0xff0e0c08).withAlpha (0.35f));
        const float r = 2.0f + rnd.nextFloat() * 5.0f;
        g.fillEllipse (x - r, y - r, 2.0f * r, 2.0f * r);
        for (int d = 0; d < 7; ++d)
        {
            const float a = rnd.nextFloat() * juce::MathConstants<float>::twoPi, dist = r + 3.0f + rnd.nextFloat() * 16.0f, dr = 0.6f + rnd.nextFloat() * 1.6f;
            g.fillEllipse (x + std::cos (a) * dist - dr, y + std::sin (a) * dist - dr, 2.0f * dr, 2.0f * dr);
        }
    }
    for (int k = 0; k < 40; ++k)
    {   // scratches through the paint
        const float x = rnd.nextFloat() * W, y = rnd.nextFloat() * H, a = rnd.nextFloat() * juce::MathConstants<float>::pi;
        const float len = 8.0f + rnd.nextFloat() * 40.0f;
        g.setColour (juce::Colours::white.withAlpha (0.05f + 0.05f * rnd.nextFloat()));
        g.drawLine (x, y, x + std::cos (a) * len, y + std::sin (a) * len, 0.7f);
    }
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), W * 0.45f, H * 0.52f,
                                             juce::Colours::black.withAlpha (0.55f), 0.0f, 0.0f, true));
    g.fillAll();
}

//---------------------------------------------------------------- theme wipe front (over the controls)
juce::Path WipeFront::frontLine (float edge, float H)
{
    juce::Path p;
    for (int k = 0; k <= 24; ++k)
    {   // ragged: two waves + a fixed jitter, like grime spreading / being wiped off
        const float y = H * (float) k / 24.0f;
        const float j = (float) ((k * 7919) % 13) - 6.0f;
        const float x = edge + 14.0f * std::sin (y * 0.035f + 1.3f) + 6.0f * std::sin (y * 0.11f) + j;
        if (k == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    return p;
}


