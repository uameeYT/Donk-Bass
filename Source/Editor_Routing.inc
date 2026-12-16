// Part of PluginEditor.cpp (one translation unit: PluginEditor.cpp #includes every Editor_*.inc in order).
// Split only to keep the files small; never compile this file on its own.

//---------------------------------------------------------------- ROUTING (the ALGORITHM, ADVANCED)
namespace routing
{
    const char* const kTxNames[donk::kNumTxAlgs] = {
        "ALG 1:  4 > 3 > 2 > 1.  CLICK > TONE > BODY > BASE",
        "ALG 2:  3 + 4 > 2 > 1.  TONE + CLICK > BODY > BASE",
        "ALG 3:  3 > 2 > 1,  4 > 1.  TONE > BODY > BASE,  CLICK > BASE",
        "ALG 4:  4 > 3 > 1,  2 > 1.  CLICK > TONE > BASE,  BODY > BASE",
        "ALG 5:  2 > 1,  4 > 3.  TWO PAIRS, BASE + TONE HEARD",
        "ALG 6:  4 > 1, 2, 3.  CLICK INTO THREE HEARD",
        "ALG 7:  4 > 3.  TONE, BODY AND BASE HEARD",
        "ALG 8:  ALL FOUR HEARD, NO FM (ORGAN)" };

    int effective (int r, int alg, int tr, int cr) { return (r & donk::kRtOn) ? r : donk::legacyRouting (alg, tr, cr); }

    int matchTx (int m)
    {
        for (int k = 0; k < donk::kNumTxAlgs; ++k) if (m == donk::kTxAlg[k]) return k;
        return -1;
    }

    int defaultMask() { return donk::legacyRouting (0, 0, 0); }

    static int cellOf (int col, int row) { return row * kCols + col; }

    Cells cardCells (int alg)
    {
        // (column, row) of BODY, TONE, CLICK as the TX81Z card draws them (op 2, 3, 4); BASE (op 1) at the bottom, centre column
        static const int t[donk::kNumTxAlgs][3][2] = {
            { { 2, 2 }, { 2, 1 }, { 2, 0 } },          // 1: one stack
            { { 2, 2 }, { 2, 1 }, { 3, 1 } },          // 2: 3 and 4 side by side over 2
            { { 2, 2 }, { 2, 1 }, { 3, 2 } },          // 3: 4 next to 2, into 1
            { { 2, 2 }, { 3, 2 }, { 3, 1 } },          // 4: 2 and 3 side by side, 4 over 3
            { { 2, 2 }, { 3, 3 }, { 3, 2 } },          // 5: two pairs
            { { 3, 3 }, { 4, 3 }, { 3, 2 } },          // 6: 4 over the row 1 2 3
            { { 3, 3 }, { 4, 3 }, { 4, 2 } },          // 7: row 1 2 3, 4 over 3
            { { 3, 3 }, { 4, 3 }, { 1, 3 } } };        // 8: all in a row (4 1 2 3: BASE stays in the middle)
        Cells c;
        const int a = juce::jlimit (0, donk::kNumTxAlgs - 1, alg);
        for (int o = 1; o < 4; ++o) c.cell[o] = cellOf (t[a][o - 1][0], t[a][o - 1][1]);
        return c;
    }

    Cells autoCells (int mask)
    {
        const int tx = matchTx (mask);
        if (tx >= 0) return cardCells (tx);
        // tidy: a row per depth (how many blocks down to BASE / OUT), each block over what it hits
        int depth[4] { 0, 0, 0, 0 };
        for (int it = 0; it < 4; ++it)
            for (int o = 1; o < 4; ++o)
            {
                int d = 0;
                for (int t = 0; t < 4; ++t) if (t != o && (mask & donk::rtBit (o, t))) d = juce::jmax (d, depth[t] + 1);
                depth[o] = juce::jmin (3, d);
            }
        int order[3] { 1, 2, 3 };
        std::stable_sort (order, order + 3, [&depth] (int a, int b) { return depth[a] < depth[b]; });
        Cells c;
        bool used[kCols * kRows] {};
        used[kBaseCell] = true;
        bool placed[4] { true, false, false, false };
        for (int o : order)
        {
            int row = 3 - depth[o], pref = 3;
            for (int t = 0; t < 4; ++t)
                if (t != o && placed[t] && (mask & donk::rtBit (o, t))) { pref = c.cell[t] % kCols; break; }
            int got = -1;
            for (int r = row; r >= 0 && got < 0; --r)
                for (int k = 0; k < 2 * kCols && got < 0; ++k)
                {
                    const int col = pref + ((k & 1) ? -(k + 1) / 2 : k / 2);
                    if (col < 0 || col >= kCols) continue;
                    if (! used[cellOf (col, r)]) got = cellOf (col, r);
                }
            if (got < 0) for (int i = 0; i < kCols * kRows; ++i) if (! used[i]) { got = i; break; }
            c.cell[o] = got;
            used[got] = true;
            placed[o] = true;
        }
        return c;
    }

    Cells cellsFor (int lp, int mask)
    {
        if (lp & kLayoutOn)
        {
            Cells c;
            bool used[kCols * kRows] {};
            used[kBaseCell] = true;
            bool ok = true;
            for (int o = 1; o < 4; ++o)
            {
                const int cell = (lp >> (5 * (o - 1))) & 31;
                if (cell >= kCols * kRows || used[cell]) { ok = false; break; }
                used[cell] = true;
                c.cell[o] = cell;
            }
            if (ok) return c;
        }
        return autoCells (mask);
    }

    int encode (const Cells& c)
    {
        return kLayoutOn | (c.cell[1] & 31) | ((c.cell[2] & 31) << 5) | ((c.cell[3] & 31) << 10);
    }

    juce::Rectangle<float> cellRect (const Layout& L, int cell)
    {
        const int col = cell % kCols - L.col0, row = cell / kCols - L.row0;
        return { L.grid.getX() + (float) col * L.cellW, L.grid.getY() + (float) row * L.cellH, L.cellW, L.cellH };
    }

    juce::Rectangle<float> boxInCell (const Layout& L, int cell, float bw, float bh, float fbSpace)
    {
        const auto r = cellRect (L, cell);
        const float w = juce::jmin (bw, (L.cellW - fbSpace) * 0.86f), h = juce::jmin (bh, L.cellH * 0.68f);
        return { r.getCentreX() - (w + fbSpace) * 0.5f, r.getCentreY() - h * 0.5f, w, h };
    }

    Layout layout (const Cells& c, int mask, juce::Rectangle<float> area, float bw, float bh, float busH, bool crop,
                   float maxCellW, float maxCellH, float fbSpace)
    {
        Layout L;
        int c0 = 0, c1 = kCols - 1, r0 = 0, r1 = kRows - 1;
        if (crop)
        {
            c0 = kCols; c1 = -1; r0 = kRows; r1 = -1;
            for (int o = 0; o < 4; ++o)
            {
                const int col = c.cell[o] % kCols, row = c.cell[o] / kCols;
                c0 = juce::jmin (c0, col); c1 = juce::jmax (c1, col);
                r0 = juce::jmin (r0, row); r1 = juce::jmax (r1, row);
            }
        }
        const int nC = c1 - c0 + 1, nR = r1 - r0 + 1;
        L.cellW = juce::jmin (maxCellW, area.getWidth() / (float) nC);
        L.cellH = juce::jmin (maxCellH, (area.getHeight() - busH) / (float) nR);
        const float gw = (float) nC * L.cellW, gh = (float) nR * L.cellH;
        L.grid = { area.getX() + (area.getWidth() - gw) * 0.5f, area.getY() + (area.getHeight() - busH - gh) * 0.5f, gw, gh };
        L.col0 = c0; L.row0 = r0;
        L.mask = mask;
        for (int o = 0; o < 4; ++o) L.box[o] = boxInCell (L, c.cell[o], bw, bh, fbSpace);
        // connected: its signal gets heard (straight to OUT, or into something that does)
        bool con[4] { true, false, false, false };
        for (int it = 0; it < 4; ++it)
            for (int o = 1; o < 4; ++o)
            {
                if (mask & donk::rtBit (o, 4)) con[o] = true;
                for (int t = 0; t < 4; ++t) if (t != o && con[t] && (mask & donk::rtBit (o, t))) con[o] = true;
            }
        for (int o = 0; o < 4; ++o) L.connected[o] = con[o];
        L.busY = L.grid.getBottom() + busH * 0.5f;
        L.busL = L.box[0].getX(); L.busR = L.box[0].getRight();            // under every heard block (its OUT port sits somewhere along it)
        for (int o = 1; o < 4; ++o)
            if (mask & donk::rtBit (o, 4))
            {
                L.busL = juce::jmin (L.busL, L.box[o].getX());
                L.busR = juce::jmax (L.busR, L.box[o].getRight());
            }
        return L;
    }

    // the cables leaving / entering a block, ordered left to right by where the other end sits (fewer crossings)
    static int outList (const Layout& L, int o, int* list)
    {
        int n = 0;
        if (o == 0) { list[n++] = 4; return n; }
        for (int t = 0; t <= 4; ++t) if (t != o && (L.mask & donk::rtBit (o, t))) list[n++] = t;
        std::sort (list, list + n, [&L] (int a, int b)
        {
            const float xa = a == 4 ? 1.0e6f : L.box[a].getCentreX(), xb = b == 4 ? 1.0e6f : L.box[b].getCentreX();
            return xa < xb;
        });
        return n;
    }

    static int inList (const Layout& L, int t, int* list)
    {
        int n = 0;
        for (int s = 1; s < 4; ++s) if (s != t && (L.mask & donk::rtBit (s, t))) list[n++] = s;
        std::sort (list, list + n, [&L] (int a, int b) { return L.box[a].getCentreX() < L.box[b].getCentreX(); });
        return n;
    }

    static float portX (juce::Rectangle<float> r, int k, int n)
    {
        // spread along the block, clear of the FEEDBACK wire on the right
        const float l = r.getX() + juce::jmin (10.0f, r.getWidth() * 0.15f), rr = r.getRight() - juce::jmin (16.0f, r.getWidth() * 0.25f);
        return l + (rr - l) * ((float) k + 0.5f) / (float) juce::jmax (1, n);
    }

    juce::Point<float> outPort (const Layout& L, int src, int dst)
    {
        int list[5];
        const int n = outList (L, src, list);
        const int total = n + (L.jacks && src > 0 ? 1 : 0);
        for (int k = 0; k < n; ++k)
            if (list[k] == dst) return { portX (L.box[src], k, total), L.box[src].getBottom() };
        return { L.box[src].getCentreX(), L.box[src].getBottom() };
    }

    juce::Point<float> inPort (const Layout& L, int src, int dst)
    {
        int list[3];
        const int n = inList (L, dst, list);
        for (int k = 0; k < n; ++k)
            if (list[k] == src) return { portX (L.box[dst], k, n), L.box[dst].getY() };
        return { L.box[dst].getCentreX(), L.box[dst].getY() };
    }

    juce::Point<float> newJack (const Layout& L, int op)
    {
        int list[5];
        const int n = outList (L, op, list);
        return { portX (L.box[op], n, n + 1), L.box[op].getBottom() };
    }

    void drawFlowArrow (juce::Graphics& g, const juce::Path& p, float size, float at)
    {
        const float len = p.getLength();
        if (len < size * 3.0f) return;
        const auto c = p.getPointAlongPath (len * at), d = p.getPointAlongPath (juce::jmin (len, len * at + 1.5f));
        auto dir = d - c;
        const float m = std::sqrt (dir.x * dir.x + dir.y * dir.y);
        if (m < 1.0e-4f) return;
        dir /= m;
        const juce::Point<float> nrm (-dir.y, dir.x);
        juce::Path tri;
        tri.addTriangle (c + dir * size, c - dir * size * 0.7f + nrm * size * 0.8f, c - dir * size * 0.7f - nrm * size * 0.8f);
        g.fillPath (tri);
    }

    juce::Path cablePath (const Layout& L, int src, int dst)
    {
        const auto a = outPort (L, src, dst);
        juce::Path p;
        p.startNewSubPath (a);
        if (dst == 4) { p.lineTo (a.x, L.busY); return p; }
        const auto b = inPort (L, src, dst);
        float dy = juce::jmax (5.0f, std::abs (b.y - a.y) * 0.5f);
        if (b.y < a.y + 3.0f) dy = juce::jmax (dy, L.cellH * 0.7f);        // hits something above it: loops round
        p.cubicTo (a.x, a.y + dy, b.x, b.y - dy, b.x, b.y);
        return p;
    }

    juce::Path fbLoop (juce::Rectangle<float> r, float reach)
    {
        // DX7 / TX81Z style: out of the block's bottom, round its right side, back into its top
        const float x = r.getRight() - juce::jmin (10.0f, r.getWidth() * 0.18f);
        const float g = juce::jmax (1.5f, reach * 0.35f);
        juce::Path p;
        p.startNewSubPath (x, r.getBottom());
        p.lineTo (x, r.getBottom() + g);
        p.lineTo (r.getRight() + reach, r.getBottom() + g);
        p.lineTo (r.getRight() + reach, r.getY() - g);
        p.lineTo (x, r.getY() - g);
        p.lineTo (x, r.getY());
        return p;
    }

    void drawSmall (juce::Graphics& g, const Layout& L, int mask, int selected, juce::Colour col, float fontH, bool numbers, bool fbOnFour)
    {
        const float lw = fontH > 7.0f ? 1.3f : 1.0f;
        g.setColour (col.withAlpha (0.75f));
        for (int o = 0; o < 4; ++o)
            for (int t = 0; t <= 4; ++t)
            {
                const bool on = o == 0 ? t == 4 : (t != o && (mask & donk::rtBit (o, t)) != 0);
                if (on)
                {
                    const auto path = cablePath (L, o, t);
                    g.strokePath (path, juce::PathStrokeType (lw));
                    if (fontH >= 7.5f) drawFlowArrow (g, path, 2.4f);
                }
            }
        g.fillRoundedRectangle (L.busL, L.busY - 1.0f, L.busR - L.busL, 2.0f, 1.0f);   // the OUT bus
        if (fbOnFour)
            g.strokePath (fbLoop (L.box[3], juce::jmax (2.5f, L.box[3].getHeight() * 0.35f)), juce::PathStrokeType (lw * 0.9f));
        static const char* const names[4] = { "BASE", "BODY", "TONE", "CLICK" };
        for (int o = 0; o < 4; ++o)
        {
            const auto r = L.box[o];
            const bool sel = o == selected;
            const float a = L.connected[o] ? 1.0f : 0.4f;
            const float rad = juce::jmin (3.0f, r.getHeight() * 0.25f);
            g.setColour ((sel ? col.withAlpha (0.25f) : juce::Colour (ui::serious ? 0xff101010 : 0xff15191b)).withMultipliedAlpha (L.connected[o] ? 1.0f : 0.7f));
            g.fillRoundedRectangle (r, rad);
            g.setColour ((sel ? col : col.withAlpha (0.6f)).withMultipliedAlpha (a));
            g.drawRoundedRectangle (r, rad, sel ? 1.4f : 1.0f);
            if (fontH > 0.0f)
            {
                g.setColour ((sel ? col : ui::light.withAlpha (0.85f)).withMultipliedAlpha (a));
                g.setFont (ui::font (juce::jmin (fontH, r.getHeight() * 0.95f), true));
                g.drawText (numbers ? juce::String (o + 1) : juce::String (names[o]), r.toNearestInt(), juce::Justification::centred, false);
            }
        }
    }
}

//---------------------------------------------------------------- the cable editor
routing::Layout RoutingCanvas::makeLayout (const routing::Cells& c, int m) const
{
    const auto b = getLocalBounds().toFloat();
    return big ? routing::layout (c, m, b.reduced (6.0f, 2.0f), 100.0f, 22.0f, 14.0f, false, 1.0e6f, 1.0e6f, 30.0f)
               : routing::layout (c, m, b.reduced (2.0f, 2.0f), 48.0f, 13.0f, 6.0f, true, 66.0f, 18.0f, 0.0f);
}

routing::Cells RoutingCanvas::cellsNow() const
{
    return routing::cellsFor (getLayout ? getLayout() : 0, mask);
}

void RoutingCanvas::glide()
{
    animArmed = true;
    animT0 = juce::Time::getMillisecondCounterHiRes();
}

void RoutingCanvas::timerCallback()
{
    // the glide (ALG / INIT) + the big editor's note pulse (polled while it's on screen)
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (big && getNoteSerial && ! ui::serious)
    {
        const int sn = getNoteSerial();
        if (lastSerial >= 0 && sn != lastSerial) pulseT0 = now;
        lastSerial = sn;
    }
    const bool pulsing = now - pulseT0 < 450.0;
    if (animating || pulsing) repaint();
    if (! animating && ! (big && isShowing() && getNoteSerial)) stopTimer();
}

int RoutingCanvas::boxAt (juce::Point<float> p) const
{
    for (int o = 0; o < 4; ++o) if (lay.box[o].expanded (2.0f).contains (p)) return o;
    return -1;
}

bool RoutingCanvas::onJack (int o, juce::Point<float> p) const
{
    // the empty jack, or any of its cable ports: a new cable starts there
    if (! big || locked || o <= 0) return false;
    if (p.getDistanceFrom (routing::newJack (lay, o)) < 7.0f) return true;
    for (int t = 0; t <= 4; ++t)
        if (t != o && (mask & donk::rtBit (o, t)) && p.getDistanceFrom (routing::outPort (lay, o, t)) < 6.0f) return true;
    return false;
}

bool RoutingCanvas::onLoop (int o, juce::Point<float> p) const
{
    if (! big) return false;
    const auto& r = lay.box[o];
    return ! r.contains (p) && juce::Rectangle<float> (r.getRight() - 12.0f, r.getY() - 5.0f, 40.0f, r.getHeight() + 10.0f).contains (p);
}

int RoutingCanvas::cableAt (juce::Point<float> p) const
{
    if (boxAt (p) >= 0) return 0;
    const float tol = big ? 5.0f : 3.5f;
    for (int o = 1; o < 4; ++o)
        for (int t = 0; t <= 4; ++t)
        {
            const int bit = t != o ? donk::rtBit (o, t) : 0;
            if (bit == 0 || ! (mask & bit)) continue;
            juce::Point<float> np;
            routing::cablePath (lay, o, t).getNearestPoint (p, np);
            if (np.getDistanceFrom (p) < tol) return bit;
        }
    juce::Point<float> np;
    routing::cablePath (lay, 0, 4).getNearestPoint (p, np);
    return np.getDistanceFrom (p) < tol ? -1 : 0;
}

int RoutingCanvas::dropAt (juce::Point<float> p) const
{
    for (int o = 0; o < 4; ++o) if (lay.box[o].expanded (4.0f).contains (p)) return o;
    if (p.y > lay.busY - 8.0f) return 4;                                    // the OUT bus along the bottom
    return -1;
}

int RoutingCanvas::cellAt (juce::Point<float> p) const
{
    if (! lay.grid.contains (p)) return -1;
    const int col = juce::jlimit (0, routing::kCols - 1, (int) ((p.x - lay.grid.getX()) / lay.cellW) + lay.col0);
    const int row = juce::jlimit (0, routing::kRows - 1, (int) ((p.y - lay.grid.getY()) / lay.cellH) + lay.row0);
    return row * routing::kCols + col;
}

void RoutingCanvas::paint (juce::Graphics& g)
{
    mask = getMask ? getMask() : donk::kTxAlg[0];
    const auto cells = cellsNow();
    lay = makeLayout (cells, mask);
    lay.jacks = big && ! locked;
    const auto col = ui::lime;
    const juce::Colour cut (0xffff6a50);

    // ALG / INIT: the blocks slide to where they go (instant in SERIOUS)
    const int key = routing::encode (cells);
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (key != lastLayoutKey)
    {
        if (big && animArmed && lastLayoutKey >= 0 && ! ui::serious && now - animT0 < 600.0)
        {
            for (int o = 0; o < 4; ++o) animFrom[o] = shownBox[o];
            animT0 = now;
            animating = true;
            startTimerHz (60);
        }
        animArmed = false;
        lastLayoutKey = key;
    }
    if (animating)
    {
        const float t = (float) ((now - animT0) / 150.0);
        if (t >= 1.0f || ui::serious) animating = false;
        else
        {
            const float e = 1.0f - (1.0f - t) * (1.0f - t);
            for (int o = 0; o < 4; ++o)
            {
                const auto& a = animFrom[o];
                const auto& b = lay.box[o];
                lay.box[o] = { a.getX() + (b.getX() - a.getX()) * e, a.getY() + (b.getY() - a.getY()) * e,
                               a.getWidth() + (b.getWidth() - a.getWidth()) * e, a.getHeight() + (b.getHeight() - a.getHeight()) * e };
            }
        }
    }
    for (int o = 0; o < 4; ++o) shownBox[o] = lay.box[o];

    if (! big)
    {
        routing::drawSmall (g, lay, mask, getShown ? getShown() : -1, col, 7.5f, false, false);
        return;
    }

    // a block being moved follows the mouse; its cables come along
    int ghostCell = -1;
    if (moveOp > 0 && moved)
    {
        const auto home = lay.box[moveOp];
        lay.box[moveOp] = home.withCentre (hoverPt - grabOff);
        ghostCell = cellAt (lay.box[moveOp].getCentre());
    }
    const int hovCable = dragSrc < 0 && adjOp < 0 && moveOp < 0 && ! locked ? cableAt (hoverPt) : 0;
    const int hovBox = boxAt (hoverPt);
    const float valA = locked ? 1.0f : 0.4f;                                // levels / FEEDBACK: dimmed while unlocked

    // the grid: only while unlocked
    if (! locked)
    {
        for (int i = 0; i < routing::kCols * routing::kRows; ++i)
        {
            const auto r = routing::cellRect (lay, i).reduced (3.0f, 2.0f);
            g.setColour (col.withAlpha (i == routing::kBaseCell ? 0.03f : 0.05f));
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (col.withAlpha (0.12f));
            g.drawRoundedRectangle (r, 3.0f, 0.8f);
        }
    }

    // cables (under the blocks)
    for (int o = 0; o < 4; ++o)
        for (int t = 0; t <= 4; ++t)
        {
            const int bit = o == 0 ? (t == 4 ? -1 : 0) : (t != o ? donk::rtBit (o, t) : 0);
            if (bit == 0 || (bit > 0 && ! (mask & bit))) continue;
            const auto path = routing::cablePath (lay, o, t);
            const bool hc = bit == hovCable && bit > 0;
            g.setColour ((hc ? cut : col).withAlpha (0.12f));
            g.strokePath (path, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (hc ? cut : col.withAlpha (bit < 0 ? 0.6f : 0.9f));
            g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            routing::drawFlowArrow (g, path, 4.0f);                         // which way the signal goes
        }
    // OUT bus
    {
        const auto bus = juce::Rectangle<float> (lay.busL, lay.busY - 2.5f, lay.busR - lay.busL, 5.0f);
        const bool hot = dragSrc > 0 && moved && dropAt (hoverPt) == 4;
        g.setColour (hot ? col : col.withAlpha (0.75f));
        g.fillRoundedRectangle (bus, 2.5f);
        g.setFont (ui::font (10.0f, true));
        g.drawText ("OUT", juce::Rectangle<float> (bus.getRight() + 5.0f, lay.busY - 7.0f, 40.0f, 14.0f).toNearestInt(), juce::Justification::centredLeft);
    }
    // a note: a dot runs down every cable to OUT (normal themes)
    {
        const float pt = (float) ((now - pulseT0) / 450.0);
        if (! ui::serious && pt >= 0.0f && pt < 1.0f)
        {
            for (int o = 0; o < 4; ++o)
                for (int t = 0; t <= 4; ++t)
                {
                    const bool on = o == 0 ? t == 4 : (t != o && (mask & donk::rtBit (o, t)) != 0);
                    if (! on) continue;
                    const auto path = routing::cablePath (lay, o, t);
                    const auto pnt = path.getPointAlongPath (path.getLength() * pt);
                    const float fade = 1.0f - pt * pt;
                    g.setColour (col.withAlpha (0.25f * fade));
                    g.fillEllipse (pnt.x - 6.0f, pnt.y - 6.0f, 12.0f, 12.0f);
                    g.setColour (col.brighter (0.4f).withAlpha (fade));
                    g.fillEllipse (pnt.x - 2.8f, pnt.y - 2.8f, 5.6f, 5.6f);
                }
        }
    }
    // the cable being dragged
    if (dragSrc > 0 && moved)
    {
        const auto a = routing::newJack (lay, dragSrc);
        const float dy = juce::jmax (8.0f, std::abs (hoverPt.y - a.y) * 0.5f);
        juce::Path p;
        p.startNewSubPath (a);
        p.cubicTo (a.x, a.y + dy, hoverPt.x, hoverPt.y - dy, hoverPt.x, hoverPt.y);
        juce::Path dashed;
        const float dl[] = { 5.0f, 4.0f };
        juce::PathStrokeType (2.0f).createDashedStroke (dashed, p, dl, 2);
        const int d = dropAt (hoverPt);
        g.setColour (d >= 0 && d != dragSrc && donk::rtCanAdd (mask, dragSrc, d) ? col : ui::dim);
        g.fillPath (dashed);
    }
    // the ghost: where the moved block lands (a swap partner shows where it goes)
    if (moveOp > 0 && moved && ghostCell >= 0)
    {
        const bool ok = ghostCell != routing::kBaseCell;
        const auto gr = routing::boxInCell (lay, ghostCell, 100.0f, 22.0f, 30.0f);
        juce::Path rr, dashed;
        rr.addRoundedRectangle (gr, 4.0f);
        const float dl[] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.4f).createDashedStroke (dashed, rr, dl, 2);
        g.setColour (ok ? col.withAlpha (0.12f) : cut.withAlpha (0.1f));
        g.fillRoundedRectangle (gr, 4.0f);
        g.setColour (ok ? col : cut);
        g.fillPath (dashed);
        for (int o = 1; o < 4; ++o)
            if (o != moveOp && cells.cell[o] == ghostCell)
            {   // the block already there moves to where this one came from
                const auto back = routing::boxInCell (lay, cells.cell[moveOp], 100.0f, 22.0f, 30.0f);
                juce::Path rb, db;
                rb.addRoundedRectangle (back, 4.0f);
                juce::PathStrokeType (1.0f).createDashedStroke (db, rb, dl, 2);
                g.setColour (col.withAlpha (0.5f));
                g.fillPath (db);
                g.setFont (ui::font (9.0f, true));
                g.drawText (kRtNames[o], back.toNearestInt(), juce::Justification::centred);
            }
    }
    // blocks (the moved one last, on top)
    int drawOrder[4] { 0, 1, 2, 3 };
    if (moveOp > 0) std::swap (drawOrder[moveOp], drawOrder[3]);
    for (int o : drawOrder)
    {
        const auto r = lay.box[o];
        const bool shown = (getShown ? getShown() : -1) == o;
        const bool legal = dragSrc <= 0 || ! moved || o == dragSrc || donk::rtCanAdd (mask, dragSrc, o);
        const bool target = dragSrc > 0 && moved && legal && o != dragSrc && dropAt (hoverPt) == o;
        const bool lifted = o == moveOp && moved;
        const float a = (legal ? 1.0f : 0.3f) * (lay.connected[o] ? 1.0f : 0.55f);
        if (lifted)
        {
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillRoundedRectangle (r.translated (2.0f, 3.0f), 4.0f);
        }
        juce::ColourGradient bg (juce::Colour (ui::serious ? 0xff1c1c1c : 0xff262d31), r.getX(), r.getY(),
                                 juce::Colour (ui::serious ? 0xff0e0e0e : 0xff181d20), r.getX(), r.getBottom(), false);
        g.setGradientFill (bg);
        g.setOpacity (legal ? 1.0f : 0.5f);
        g.fillRoundedRectangle (r, 4.0f);
        g.setOpacity (1.0f);
        const auto edgeCol = (target || lifted ? col : (hovBox == o || shown ? col.withAlpha (0.85f) : col.withAlpha (0.4f))).withMultipliedAlpha (a);
        if (! locked && o > 0 && ! lifted)
        {   // unlocked: movable blocks get a dashed edge
            juce::Path rr, dashed;
            rr.addRoundedRectangle (r.reduced (0.5f), 4.0f);
            const float dl[] = { 4.0f, 2.5f };
            juce::PathStrokeType (hovBox == o ? 1.6f : 1.2f).createDashedStroke (dashed, rr, dl, 2);
            g.setColour (edgeCol);
            g.fillPath (dashed);
        }
        else
        {
            g.setColour (edgeCol);
            g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, target || lifted ? 2.0f : 1.2f);
        }

        // FEEDBACK: the wire loop on its right (brighter / thicker = more), the amount next to it
        float fbv = 0.0f;
        if (auto* fp = fbParam ? fbParam (o) : nullptr) fbv = fp->getValue();
        {
            const bool hl = locked && (onLoop (o, hoverPt) || (adjOp == o && adjKind == 2));
            g.setColour ((hl ? col : col.withAlpha (0.3f + 0.7f * fbv)).withMultipliedAlpha (a * (locked ? 1.0f : 0.6f)));
            const auto loop = routing::fbLoop (r, 9.0f);
            g.strokePath (loop, juce::PathStrokeType (1.0f + 1.4f * fbv, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
            routing::drawFlowArrow (g, loop, 3.5f);                         // FEEDBACK: the signal feeding itself, same arrow as a cable
            g.setFont (ui::font (8.5f, true));
            g.setColour ((hl ? col : ui::dim).withMultipliedAlpha (a * valA));
            g.drawText (fbv > 0.005f ? juce::String (juce::roundToInt (fbv * 100.0f)) : juce::String ("FB"),
                        juce::Rectangle<float> (r.getRight() + 11.0f, r.getCentreY() - 6.0f, 22.0f, 12.0f).toNearestInt(), juce::Justification::centredLeft);
        }
        // op number (as on the TX81Z card), name, LEVEL
        {
            const auto nb = juce::Rectangle<float> (r.getX() + 4.0f, r.getCentreY() - 6.0f, 12.0f, 12.0f);
            g.setColour (col.withAlpha (0.18f).withMultipliedAlpha (a));
            g.fillRoundedRectangle (nb, 2.0f);
            g.setFont (ui::font (9.0f, true));
            g.setColour ((shown ? col : ui::light.withAlpha (0.8f)).withMultipliedAlpha (a));
            g.drawText (juce::String (o + 1), nb.toNearestInt(), juce::Justification::centred);
        }
        const auto body = r.withTrimmedLeft (20.0f).withTrimmedRight (6.0f);
        g.setFont (ui::font (11.5f, true));
        g.setColour ((shown ? col : ui::light).withMultipliedAlpha (a));
        g.drawText (kRtNames[o], body.withTrimmedBottom (2.0f).toNearestInt(), juce::Justification::centredLeft);
        if (auto* lp = levelParam ? levelParam (o) : nullptr)
        {
            const float lv = lp->getValue();
            const bool hl = locked && (adjOp == o && adjKind == 1);
            g.setFont (ui::font (10.0f, true));
            g.setColour ((hl ? col : ui::dim).withMultipliedAlpha (a * valA));
            g.drawText (juce::String (juce::roundToInt (lp->convertFrom0to1 (lv))), body.withTrimmedBottom (2.0f).toNearestInt(),
                        juce::Justification::centredRight);
            const auto barR = juce::Rectangle<float> (r.getX() + 4.0f, r.getBottom() - 3.5f, r.getWidth() - 8.0f, 2.0f);
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillRoundedRectangle (barR, 1.0f);
            g.setColour (col.withMultipliedAlpha (a * valA * (hl ? 1.0f : 0.8f)));
            g.fillRoundedRectangle (barR.withWidth (barR.getWidth() * lv), 1.0f);
        }
        if (! lay.connected[o] && ! lifted)
        {
            g.setFont (ui::font (7.5f, true));
            g.setColour (cut.withAlpha (0.85f));
            g.drawText ("NOT CONNECTED", juce::Rectangle<float> (r.getX(), r.getBottom() + 1.0f, r.getWidth(), 9.0f).toNearestInt(),
                        juce::Justification::centred);
        }
        // ports: a circle per cable, out of the bottom / into the top; unlocked: + an empty jack to pull a new one from
        if (! lifted)
        {
            auto port = [&g, &col, a] (juce::Point<float> c, bool lit)
            {
                g.setColour (juce::Colour (0xff0c0f10));
                g.fillEllipse (c.x - 4.0f, c.y - 4.0f, 8.0f, 8.0f);
                g.setColour ((lit ? col : col.withAlpha (0.85f)).withMultipliedAlpha (a));
                g.fillEllipse (c.x - 2.6f, c.y - 2.6f, 5.2f, 5.2f);
            };
            for (int t = 0; t <= 4; ++t)
                if ((o == 0 && t == 4) || (o > 0 && t != o && (mask & donk::rtBit (o, t)))) port (routing::outPort (lay, o, t), false);
            for (int sIdx = 1; sIdx < 4; ++sIdx)
                if (sIdx != o && (mask & donk::rtBit (sIdx, o))) port (routing::inPort (lay, sIdx, o), false);
            if (lay.jacks && o > 0)
            {
                const auto j = routing::newJack (lay, o);
                const bool hj = onJack (o, hoverPt) || dragSrc == o;
                g.setColour (juce::Colour (0xff0c0f10));
                g.fillEllipse (j.x - 4.5f, j.y - 4.5f, 9.0f, 9.0f);
                g.setColour ((hj ? col : col.withAlpha (0.8f)).withMultipliedAlpha (a));
                g.drawEllipse (j.x - 4.0f, j.y - 4.0f, 8.0f, 8.0f, hj ? 2.0f : 1.2f);
                if (hj) g.fillEllipse (j.x - 1.8f, j.y - 1.8f, 3.6f, 3.6f);
            }
        }
    }
}

void RoutingCanvas::hoverStatus (juce::Point<float> p)
{
    if (! big) return;
    if (locked)
    {
        for (int o = 0; o < 4; ++o)
            if (onLoop (o, p))
            {
                auto* fp = fbParam ? fbParam (o) : nullptr;
                status (juce::String (kRtNames[o]) + " FEEDBACK " + (fp != nullptr ? fp->getCurrentValueAsText() : juce::String())
                        + ": wheel or drag (shift = fine). double-click = off");
                return;
            }
        const int b = boxAt (p);
        if (b >= 0)
        {
            if (auto* lp = levelParam ? levelParam (b) : nullptr)
                status (juce::String (kRtNames[b]) + " LEVEL " + lp->getCurrentValueAsText()
                        + ((mask & donk::rtBit (b, 4)) ? " (how loud)" : " (how hard it hits)") + ": wheel or drag (shift = fine)");
            else
                status ("BASE: the main operator, always heard");
            return;
        }
        status (cableAt (p) != 0 ? juce::String ("unlock the grid to change the cables") : juce::String());
        return;
    }
    if (moveOp > 0 && moved)
    {
        const int cell = cellAt (lay.box[moveOp].getCentre());
        if (cell < 0) { status ("drop it on the grid (or press ESC)"); return; }
        if (cell == routing::kBaseCell) { status ("BASE stays where it is"); return; }
        const auto cells = cellsNow();
        for (int o = 1; o < 4; ++o)
            if (o != moveOp && cells.cell[o] == cell) { status (juce::String ("let go: swap with ") + kRtNames[o]); return; }
        status (juce::String ("let go: ") + kRtNames[moveOp] + " here.  ESC = cancel");
        return;
    }
    if (dragSrc > 0 && moved)
    {
        const int d = dropAt (p);
        if (d < 0 || d == dragSrc) status ("drop it on a block, or on OUT");
        else if (d == 4 && (mask & donk::rtBit (dragSrc, 4))) status (juce::String (kRtNames[dragSrc]) + " is already heard");
        else if (! donk::rtCanAdd (mask, dragSrc, d)) status (juce::String ("no loops: ") + kRtNames[d] + " already feeds " + kRtNames[dragSrc]);
        else status (juce::String ("let go: ") + kRtNames[dragSrc] + " > " + kRtNames[d]);
        return;
    }
    for (int o = 1; o < 4; ++o)
        if (onJack (o, p)) { status (juce::String ("drag from ") + kRtNames[o] + " to what it should hit (or OUT to hear it)"); return; }
    for (int o = 0; o < 4; ++o)
        if (onLoop (o, p)) { status ("lock the grid to change the feedback"); return; }
    const int b = boxAt (p);
    if (b == 0) { status ("BASE stays where it is. always heard"); return; }
    if (b > 0) { status (juce::String ("drag to move ") + kRtNames[b] + ". drag from its jack to patch. lock the grid to change levels"); return; }
    const int cb = cableAt (p);
    if (cb == -1) { status ("BASE > OUT: always there"); return; }
    if (cb > 0)
        for (int o = 1; o < 4; ++o)
            for (int t = 0; t <= 4; ++t)
                if (t != o && donk::rtBit (o, t) == cb) { status (juce::String ("click to cut ") + kRtNames[o] + " > " + kRtNames[t]); return; }
    status ({});
}

void RoutingCanvas::mouseMove (const juce::MouseEvent& e)
{
    hoverPt = e.position;
    hoverStatus (hoverPt);
    repaint();
}

void RoutingCanvas::mouseEnter (const juce::MouseEvent& e)
{
    hovering = true;
    mouseMove (e);
}

void RoutingCanvas::mouseExit (const juce::MouseEvent&)
{
    hovering = false;
    hoverPt = { -100.0f, -100.0f };
    status ({});
    repaint();
}

void RoutingCanvas::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    pressPt = hoverPt = e.position;
    moved = false;
    dragSrc = adjOp = moveOp = -1;
    adjKind = 0;
    pressBox = boxAt (e.position);
    if (! big) return;
    if (locked)
    {
        juce::RangedAudioParameter* p = nullptr;
        for (int o = 0; o < 4 && p == nullptr; ++o)
            if (onLoop (o, e.position)) { p = fbParam ? fbParam (o) : nullptr; adjKind = 2; adjOp = o; }
        if (p == nullptr && pressBox >= 0) { p = levelParam ? levelParam (pressBox) : nullptr; adjKind = 1; adjOp = pressBox; }
        if (p == nullptr) { adjOp = -1; adjKind = 0; return; }
        if (newTransaction) newTransaction();
        adjStart = p->getValue();
        p->beginChangeGesture();
        return;
    }
    grabKeyboardFocus();
    for (int o = 1; o < 4; ++o) if (onJack (o, e.position)) { dragSrc = o; return; }
    if (pressBox > 0) { moveOp = pressBox; grabOff = e.position - lay.box[pressBox].getCentre(); return; }
    for (int o = 0; o < 4; ++o)
        if (onLoop (o, e.position)) { if (onUnlockedEdit) onUnlockedEdit(); return; }
}

void RoutingCanvas::adjust (int op, int kind, float delta)
{
    auto* p = kind == 2 ? (fbParam ? fbParam (op) : nullptr) : (levelParam ? levelParam (op) : nullptr);
    if (p == nullptr) return;
    p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, p->getValue() + delta));
}

void RoutingCanvas::mouseDrag (const juce::MouseEvent& e)
{
    hoverPt = e.position;
    if (e.position.getDistanceFrom (pressPt) > 3.0f) moved = true;
    if (adjOp >= 0)
    {
        auto* p = adjKind == 2 ? fbParam (adjOp) : levelParam (adjOp);
        const float k = e.mods.isShiftDown() ? 0.001f : 0.005f;
        const float d = ((pressPt.y - e.position.y) + (e.position.x - pressPt.x)) * k;   // up / right = more
        p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, adjStart + d));
        hoverStatus (pressPt);
        repaint();
        return;
    }
    hoverStatus (hoverPt);
    repaint();
}

void RoutingCanvas::mouseUp (const juce::MouseEvent& e)
{
    if (adjOp >= 0)
    {
        auto* p = adjKind == 2 ? fbParam (adjOp) : levelParam (adjOp);
        p->endChangeGesture();
        adjOp = -1;
        adjKind = 0;
        repaint();
        return;
    }
    const auto frozen = [this] { return getLayout != nullptr && (getLayout() & routing::kLayoutOn) ? getLayout() : routing::encode (cellsNow()); };
    if (moveOp > 0)
    {
        const int op = moveOp;
        moveOp = -1;
        if (moved)
        {
            auto box = lay.box[op];
            const int cell = cellAt (box.withCentre (e.position - grabOff).getCentre());
            auto cells = cellsNow();
            if (cell >= 0 && cell != routing::kBaseCell && cell != cells.cell[op])
            {
                for (int o = 1; o < 4; ++o)
                    if (o != op && cells.cell[o] == cell) cells.cell[o] = cells.cell[op];   // swap
                cells.cell[op] = cell;
                if (setBoth) setBoth (mask, routing::encode (cells));
            }
        }
        moved = false;
        hoverStatus (e.position);
        repaint();
        return;
    }
    if (dragSrc > 0 && moved)
    {
        const int d = dropAt (e.position);
        const int src = dragSrc;
        dragSrc = -1;
        if (d >= 0 && d != src && donk::rtCanAdd (mask, src, d) && ! (mask & donk::rtBit (src, d)) && setBoth)
            setBoth (mask | donk::rtBit (src, d), frozen());               // the blocks stay where they are
        hoverStatus (e.position);
        repaint();
        return;
    }
    dragSrc = -1;
    if (moved) { repaint(); return; }
    if (! big) { if (onClick) onClick(); return; }
    if (locked) return;
    const int cb = cableAt (e.position);
    if (cb > 0 && setBoth) { setBoth (mask & ~cb, frozen()); hoverStatus (e.position); repaint(); }
}

void RoutingCanvas::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! big || ! locked) return;
    int op = -1;
    bool loop = false;
    for (int o = 0; o < 4 && op < 0; ++o) if (onLoop (o, e.position)) { op = o; loop = true; }
    if (op < 0) op = boxAt (e.position);
    if (op < 0) return;
    auto* p = loop ? (fbParam ? fbParam (op) : nullptr) : (levelParam ? levelParam (op) : nullptr);
    if (p == nullptr) return;
    if (newTransaction) newTransaction();
    p->beginChangeGesture();
    p->setValueNotifyingHost (loop ? 0.0f : p->getDefaultValue());
    p->endChangeGesture();
    repaint();
}

void RoutingCanvas::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! big) { juce::Component::mouseWheelMove (e, w); return; }
    int op = -1, kind = 0;
    for (int o = 0; o < 4 && op < 0; ++o) if (onLoop (o, e.position)) { op = o; kind = 2; }
    if (op < 0) { op = boxAt (e.position); kind = 1; }
    if (op < 0) return;
    auto* p = kind == 2 ? (fbParam ? fbParam (op) : nullptr) : (levelParam ? levelParam (op) : nullptr);
    if (p == nullptr) return;
    if (! locked) { if (onUnlockedEdit) onUnlockedEdit(); return; }       // unlocked: levels don't move, not even by wheel
    float dy = w.deltaY * (w.isReversed ? -1.0f : 1.0f);
    if (dy == 0.0f) return;
    const float step = juce::jlimit (-0.06f, 0.06f, dy * (e.mods.isShiftDown() ? 0.04f : 0.2f));
    const auto nowMs = juce::Time::getMillisecondCounter();
    static juce::uint32 lastWheel = 0;
    if (nowMs - lastWheel > 600 && newTransaction) newTransaction();      // one undo step per burst of wheel turns
    lastWheel = nowMs;
    p->beginChangeGesture();
    adjust (op, kind, step);
    p->endChangeGesture();
    hoverStatus (e.position);
    repaint();
}

bool RoutingCanvas::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey && (moveOp > 0 || dragSrc > 0))
    {
        moveOp = dragSrc = -1;
        moved = false;
        status ({});
        repaint();
        return true;
    }
    return false;
}

//---------------------------------------------------------------- ADVANCED: the routing picture (read only)
AlgoView::AlgoView()
{
    canvas.getMask = [this] { return getMask ? getMask() : donk::kTxAlg[0]; };
    canvas.getLayout = [this] { return getLayout ? getLayout() : 0; };
    canvas.getShown = [this] { return getShown ? getShown() : -1; };
    canvas.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (canvas);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void AlgoView::resized()
{
    canvas.setBounds (getLocalBounds().reduced (24, 3));
}

void AlgoView::paint (juce::Graphics& g)
{
    if (hover)
    {
        g.setColour (ui::lime.withAlpha (0.06f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 5.0f);
    }
}

void AlgoView::paintOverChildren (juce::Graphics& g)
{
    // a small pencil in the corner: click = edit
    const auto b = getLocalBounds().toFloat();
    const float x = b.getRight() - 16.0f, y = b.getY() + 5.0f;
    juce::Path pen;
    pen.startNewSubPath (x + 1.5f, y + 10.5f);
    pen.lineTo (x + 2.5f, y + 7.5f);
    pen.lineTo (x + 8.5f, y + 1.5f);
    pen.lineTo (x + 10.5f, y + 3.5f);
    pen.lineTo (x + 4.5f, y + 9.5f);
    pen.closeSubPath();
    g.setColour (hover ? ui::lime : ui::dim.withAlpha (0.7f));
    g.strokePath (pen, juce::PathStrokeType (1.1f));
    g.drawLine (x + 7.0f, y + 3.0f, x + 9.0f, y + 5.0f, 1.0f);
    if (hover)
    {
        g.setColour (ui::lime.withAlpha (0.45f));
        g.drawRoundedRectangle (b.reduced (1.0f), 5.0f, 1.0f);
    }
}

void AlgoView::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    if (onOpenPicker) onOpenPicker();
}

//---------------------------------------------------------------- the ALGORITHM editor
AlgoPicker::AlgoPicker()
{
    global.o = this;
    canvas.getMask = [this] { return getMask ? getMask() : donk::kTxAlg[0]; };
    canvas.getLayout = [this] { return getLayout ? getLayout() : 0; };
    canvas.setBoth = [this] (int m, int l) { if (setBoth) setBoth (m, l); refresh(); };
    canvas.levelParam = [this] (int o) { return levelParam ? levelParam (o) : nullptr; };
    canvas.fbParam = [this] (int o) { return fbParam ? fbParam (o) : nullptr; };
    canvas.newTransaction = [this] { if (newTransaction) newTransaction(); };
    canvas.getNoteSerial = [this] { return getNoteSerial ? getNoteSerial() : 0; };
    canvas.onStatus = [this] (const juce::String& s) { if (s != statusText) { statusText = s; hintChanged(); } };
    canvas.onUnlockedEdit = [this]
    {   // levels can't move while unlocked: the LOCK blinks
        lockBlinkAt = juce::Time::getMillisecondCounter();
        statusText = "lock the grid to change levels + feedback";
        hintChanged();
        repaint();
        juce::Component::SafePointer<AlgoPicker> sp (this);
        juce::Timer::callAfterDelay (650, [sp] { if (sp != nullptr) sp->repaint(); });
    };
    addAndMakeVisible (canvas);
    setOpaque (true);
    setWantsKeyboardFocus (true);
}

AlgoPicker::~AlgoPicker()
{
    if (listening) juce::Desktop::getInstance().removeGlobalMouseListener (&global);
}

void AlgoPicker::setLocked (bool l)
{
    canvas.locked = l;
    statusText = {};
    hintChanged();
    refresh();
}

void AlgoPicker::open()
{
    setLocked (true);                                                      // opens locked every time
    auto& animator = juce::Desktop::getInstance().getAnimator();
    animator.cancelAnimation (this, false);
    if (animated && ! riseFrom.isEmpty())
    {   // rises up out of the ADVANCED plate
        setBounds (riseFrom);
        setVisible (true);
        animator.animateComponent (this, fullBounds, 1.0f, 150, false, 1.2, 0.2);
    }
    else setBounds (fullBounds);
    setVisible (true);
    toFront (true);
    openedAt = juce::Time::getMillisecondCounter();
    if (! listening) { juce::Desktop::getInstance().addGlobalMouseListener (&global); listening = true; }
    refresh();
}

void AlgoPicker::close()
{
    if (animated && ! riseFrom.isEmpty() && isVisible())
    {   // sinks back into the plate, then goes
        juce::Desktop::getInstance().getAnimator().animateComponent (this, riseFrom, 1.0f, 140, false, 0.3, 1.0);
        juce::Component::SafePointer<AlgoPicker> sp (this);
        juce::Timer::callAfterDelay (150, [sp] { if (sp != nullptr) { sp->setVisible (false); sp->setBounds (sp->fullBounds); } });
    }
    else setVisible (false);
    if (listening) { juce::Desktop::getInstance().removeGlobalMouseListener (&global); listening = false; }
}

void AlgoPicker::globalDown (const juce::MouseEvent& e)
{
    if (! isVisible() || juce::Time::getMillisecondCounter() - openedAt < 250) return;
    auto* c = e.eventComponent;
    if (c == this || isParentOf (c)) return;
    juce::Component::SafePointer<AlgoPicker> sp (this);                    // not from inside the listener call
    juce::MessageManager::callAsync ([sp] { if (sp != nullptr) sp->close(); });
}

bool AlgoPicker::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { close(); return true; }
    return false;
}

void AlgoPicker::resized()
{
    canvas.setBounds (14, 27, getWidth() - 28, getHeight() - 27 - 67);
}

juce::Rectangle<float> AlgoPicker::tile (int i) const
{
    constexpr int n = donk::kNumTxAlgs + 1;                                // ALG 1-8 + INIT, all the same size
    const float pad = 14.0f, gap = 6.0f, h = 56.0f;
    const float w = ((float) getWidth() - 2.0f * pad - (float) (n - 1) * gap) / (float) n;
    return { pad + (float) i * (w + gap), (float) getHeight() - h - 7.0f, w, h };
}

void AlgoPicker::paint (juce::Graphics& g)
{
    const int theme = ui::serious ? 3 : (getTheme ? getTheme() : 1);
    // per theme: panel top / bottom, edge, the well behind the cables
    juce::Colour top, bot, edge, well;
    switch (theme)
    {
        case 0:  top = juce::Colour (0xff3d3731); bot = juce::Colour (0xff2b2722); edge = juce::Colour (0xffc08a48); well = juce::Colour (0xff1f1c19); break;   // CLASSIC
        case 2:  top = juce::Colour (0xff2a2d2b); bot = juce::Colour (0xff1a1c1b); edge = juce::Colour (0xff8d9440); well = juce::Colour (0xff121413); break;   // HEAVY
        case 3:  top = juce::Colour (0xff1b1b1b); bot = juce::Colour (0xff0d0d0d); edge = juce::Colour (0xff4a4a4a); well = juce::Colour (0xff070807); break;   // SERIOUS
        default: top = ui::bgTop;                 bot = ui::bgBottom;              edge = ui::lime.withAlpha (0.8f); well = ui::panel;                   break;   // MODERN
    }
    const auto b = getLocalBounds().toFloat();
    g.fillAll (bot);                                                       // opaque: nothing of the page shows through
    g.setGradientFill (juce::ColourGradient (top, 0.0f, 0.0f, bot, 0.0f, b.getHeight(), false));
    g.fillRect (b);
    juce::Random rnd (777 + theme);
    if (theme == 3 || theme == 0)
        for (float y = 1.0f; y < b.getHeight(); y += 2.0f)                // brushed metal grain
        {
            g.setColour (juce::Colours::white.withAlpha ((theme == 3 ? 0.010f : 0.008f) + 0.018f * rnd.nextFloat()));
            const float x0 = rnd.nextFloat() * 30.0f, x1 = b.getWidth() - rnd.nextFloat() * 30.0f;
            g.fillRect (x0, y, x1 - x0, 0.6f);
        }
    if (theme == 0)
    {   // CLASSIC: the Atari rainbow under the title
        const juce::Colour bands[5] = { juce::Colour (0xffe0602a), juce::Colour (0xffe8b04a), juce::Colour (0xff7cc040),
                                        juce::Colour (0xff30b0c8), juce::Colour (0xff5070e0) };
        for (int i = 0; i < 5; ++i)
        {
            const float y = 26.0f + (float) i * 0.9f;
            juce::ColourGradient cg (bands[i].withAlpha (0.0f), 10.0f, y, bands[i].withAlpha (0.0f), b.getWidth() - 10.0f, y, false);
            cg.addColour (0.15, bands[i].withAlpha (0.3f));
            cg.addColour (0.85, bands[i].withAlpha (0.3f));
            g.setGradientFill (cg);
            g.fillRect (10.0f, y, b.getWidth() - 20.0f, 0.9f);
        }
    }
    if (theme == 2)
    {   // HEAVY: a strip of hazard tape along the bottom edge + grime
        juce::Graphics::ScopedSaveState ss (g);
        const auto tape = juce::Rectangle<float> (0.0f, b.getHeight() - 4.0f, b.getWidth(), 4.0f);
        g.reduceClipRegion (tape.toNearestInt());
        g.setColour (juce::Colour (0xffd8b020).withAlpha (0.45f));
        g.fillRect (tape);
        g.setColour (juce::Colour (0xff111111).withAlpha (0.6f));
        for (float x = -10.0f; x < b.getWidth() + 10.0f; x += 12.0f)
        {
            juce::Path s;
            s.addQuadrilateral (x, tape.getBottom(), x + 6.0f, tape.getBottom(), x + 10.0f, tape.getY(), x + 4.0f, tape.getY());
            g.fillPath (s);
        }
    }
    if (theme == 2)
        for (int i = 0; i < 140; ++i)
        {
            g.setColour (juce::Colours::black.withAlpha (0.05f + 0.08f * rnd.nextFloat()));
            g.fillEllipse (rnd.nextFloat() * b.getWidth(), rnd.nextFloat() * b.getHeight(), 1.0f + rnd.nextFloat() * 2.0f, 1.0f + rnd.nextFloat() * 2.0f);
        }
    g.setColour (edge);
    g.drawRect (b, 1.2f);

    // the well behind the cables
    const auto wr = canvas.getBounds().toFloat().expanded (2.0f);
    g.setColour (well);
    g.fillRoundedRectangle (wr, 4.0f);
    if (theme == 3)
    {   // SERIOUS: the CRT look of the envelope screens, a faint green tint + scanlines
        g.setColour (ui::lime.withAlpha (0.03f));
        g.fillRoundedRectangle (wr, 4.0f);
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        for (float y = wr.getY() + 1.0f; y < wr.getBottom(); y += 2.0f) g.fillRect (wr.getX(), y, wr.getWidth(), 0.7f);
    }
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (wr, 4.0f, 1.0f);


    // top-right: LOCK, TAME, X (the tips go to the plugin's hint bar); the theme's little touches top-left
    const int m = getMask ? getMask() : donk::kTxAlg[0];
    const int tx = routing::matchTx (m);
    const bool locked = canvas.locked;
    if (theme == 0)
    {   // CLASSIC: the computer's enamel plate + an OTK stamp
        enamelPlate (g, { 12.0f, 8.0f, 52.0f, 12.0f }, utf8 ("\xd0\x94\xd0\x91-86"), 0.55f);
        inkStamp (g, { 92.0f, 14.0f }, utf8 ("\xd0\x9e\xd0\xa2\xd0\x9a 3"), 12.0f, -0.15f, 0.3f);
    }
    else if (theme == 1)
    {   // MODERN: glass on the well + a mono micro-label
        glassPlate (g, canvas.getBounds().toFloat().expanded (2.0f));
        microLabel (g, { 14.0f, 9.0f, 220.0f, 9.0f }, "ROUTING  /  4-OP  /  8 ALG", juce::Justification::centredLeft, 0.28f);
    }
    else if (theme == 2)
    {   // HEAVY: the zone plate + the reactor desk's rod strip
        zonePlate (g, { 12.0f, 6.0f, 56.0f, 15.0f }, 0.55f);
        rodIndicators (g, { 76.0f, 9.0f, 110.0f, 8.0f }, 18, 0.7f);
    }
    auto key = [&g] (juce::Rectangle<float> r, bool on, bool hov)
    {
        if (on) paintPressed (g, r, true, 0.3f);
        else    paintRaised (g, r, hov);
        if (ui::serious) seriousLed (g, r, on);                             // latching: an LED, lit when on
    };
    {   // LOCK: a padlock + LOCKED / UNLOCKED, centred together in the key
        const auto lb = lockBox();
        key (lb, locked, lockHover);
        const bool blink = juce::Time::getMillisecondCounter() - lockBlinkAt < 600;
        if (blink) { g.setColour (ui::lime); g.drawRoundedRectangle (lb.expanded (1.5f), 4.0f, 1.6f); }
        const auto f = ui::font (9.5f, true);
        const juce::String txt (locked ? "LOCKED" : "UNLOCKED");
        const float iw = 10.0f, gap = 5.0f, tw = juce::GlyphArrangement::getStringWidth (f, txt);
        const auto inner = lb.withTrimmedLeft (ui::serious ? 9.0f : 0.0f);   // (SERIOUS: clear of the LED)
        const float x0 = inner.getCentreX() - (iw + gap + tw) * 0.5f, py = lb.getCentreY() + 1.0f;
        juce::Path shackle;
        if (locked) shackle.addCentredArc (x0 + 4.0f, py - 1.5f, 2.8f, 3.2f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        else        shackle.addCentredArc (x0 + 6.5f, py - 2.5f, 2.8f, 3.2f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        const auto ic = locked || lockHover ? ui::lime : ui::light;
        g.setColour (ic);
        g.strokePath (shackle, juce::PathStrokeType (1.3f));
        g.fillRoundedRectangle (x0, py - 1.5f, 8.0f, 6.0f, 1.0f);
        g.setFont (f);
        g.drawText (txt, juce::Rectangle<float> (x0 + iw + gap, lb.getY(), tw + 2.0f, lb.getHeight()).toNearestInt(), juce::Justification::centredLeft, false);
    }
    {   // TAME
        const auto tb = tameBox();
        const bool on = tameParam != nullptr && tameParam->getValue() > 0.5f;
        key (tb, on, tameHover);
        g.setFont (ui::font (10.0f, true));
        g.setColour (on ? ui::lime : ui::light);
        g.drawText ("TAME", tb.withTrimmedLeft (ui::serious ? 8.0f : 0.0f).toNearestInt(), juce::Justification::centred);
    }
    {   // CLOSE + the ADVANCED plate's pencil (the way in = the way out), text + icon centred together
        const auto cb = closeBox();
        paintRaised (g, cb, closeHover);
        const auto f = ui::font (10.0f, true);
        const float tw = juce::GlyphArrangement::getStringWidth (f, "CLOSE"), iw = 11.0f, gap = 5.0f;
        const float x0 = cb.getCentreX() - (tw + gap + iw) * 0.5f;
        const auto col = closeHover ? ui::lime : ui::light;
        g.setFont (f);
        g.setColour (col);
        g.drawText ("CLOSE", juce::Rectangle<float> (x0, cb.getY(), tw + 2.0f, cb.getHeight()).toNearestInt(), juce::Justification::centredLeft, false);
        const float x = x0 + tw + gap, y = cb.getCentreY() - 5.5f;
        juce::Path pen;
        pen.startNewSubPath (x + 1.5f, y + 10.5f);
        pen.lineTo (x + 2.5f, y + 7.5f);
        pen.lineTo (x + 8.5f, y + 1.5f);
        pen.lineTo (x + 10.5f, y + 3.5f);
        pen.lineTo (x + 4.5f, y + 9.5f);
        pen.closeSubPath();
        g.strokePath (pen, juce::PathStrokeType (1.1f));
        g.drawLine (x + 7.0f, y + 3.0f, x + 9.0f, y + 5.0f, 1.0f);
    }

    // the eight 81FM algorithms (numbered as on the TX81Z card) + INIT
    for (int i = 0; i <= donk::kNumTxAlgs; ++i)
    {
        const auto t = tile (i);
        const bool isInit = i == donk::kNumTxAlgs;
        const bool on = i == tx, hov = i == hoverTile;
        if (on) paintPressed (g, t, true, 0.4f);
        else    paintRaised (g, t, hov);
        const int tm = isInit ? routing::defaultMask() : donk::kTxAlg[i];
        const auto cells = isInit ? routing::autoCells (tm) : routing::cardCells (i);
        const auto L = routing::layout (cells, tm, t.reduced (5.0f, 4.0f).withTrimmedBottom (12.0f), 20.0f, 8.0f, 3.0f, true, 15.0f, 10.0f, 4.0f);
        routing::drawSmall (g, L, tm, -1, on || hov ? ui::lime : ui::dim, 7.0f, true, ! isInit);
        g.setFont (ui::font (9.5f, true));
        g.setColour (on ? ui::lime : ui::light);
        g.drawText (isInit ? juce::String ("INIT") : "ALG " + juce::String (i + 1), t.withTrimmedTop (t.getHeight() - 14.0f).toNearestInt(), juce::Justification::centred);
    }
}

juce::String AlgoPicker::hintText() const
{
    const bool locked = canvas.locked;
    if (statusText.isNotEmpty()) return statusText;
    if (hoverTile >= 0 && hoverTile < donk::kNumTxAlgs) return routing::kTxNames[hoverTile];
    if (hoverTile == donk::kNumTxAlgs) return "INIT: the default routing + layout";
    if (tameHover) return "TAME: keeps it from turning into harsh noise";
    if (lockHover) return locked ? "LOCKED: click to unlock, then move blocks + patch cables" : "UNLOCKED: click to lock, then change levels + feedback";
    if (closeHover) return "close the ALGORITHM editor";
    return locked ? "ALGORITHM: wheel / drag a block = its level, its wire loop = feedback"
                  : "ALGORITHM: drag blocks, drag from a jack to patch, click a cable to cut it";
}

void AlgoPicker::mouseMove (const juce::MouseEvent& e)
{
    int h = -1;
    for (int i = 0; i <= donk::kNumTxAlgs; ++i) if (tile (i).contains (e.position)) h = i;
    const bool ch = closeBox().contains (e.position), lh = lockBox().contains (e.position), th = tameBox().contains (e.position);
    if (h != hoverTile || ch != closeHover || lh != lockHover || th != tameHover)
    {
        hoverTile = h; closeHover = ch; lockHover = lh; tameHover = th;
        hintChanged();
        repaint();
    }
}

void AlgoPicker::mouseDown (const juce::MouseEvent& e)
{
    if (closeBox().contains (e.position)) { close(); return; }
    if (lockBox().contains (e.position)) { setLocked (! canvas.locked); return; }
    if (tameBox().contains (e.position) && tameParam != nullptr)
    {
        if (newTransaction) newTransaction();
        tameParam->beginChangeGesture();
        tameParam->setValueNotifyingHost (tameParam->getValue() > 0.5f ? 0.0f : 1.0f);
        tameParam->endChangeGesture();
        repaint();
        return;
    }
    for (int i = 0; i <= donk::kNumTxAlgs; ++i)
        if (tile (i).contains (e.position))
        {
            canvas.glide();                                                 // the blocks slide to the card's places
            if (i == donk::kNumTxAlgs) { if (onInit) onInit(); }
            else if (setBoth) setBoth (donk::kTxAlg[i], 0);                // 0 = the card layout
            refresh();
            return;                                                         // stays open
        }
}

void DonkBassEditor::algoMenu()
{
    if (algoPicker == nullptr)
    {
        algoPicker = std::make_unique<AlgoPicker>();
        algoPicker->getMask = [this] { return routingNow (proc); };
        algoPicker->getLayout = [this] { return (int) std::lround (proc.apvts.getRawParameterValue ("rt_layout")->load()); };
        algoPicker->setBoth = [this] (int m, int l) { setRoutingAndLayout (proc, m, l); };
        algoPicker->onInit = [this] { initRouting (proc); };
        algoPicker->newTransaction = [this] { proc.undo.beginNewTransaction ("Algorithm"); };
        algoPicker->getTheme = [this] { return shownTheme(); };
        algoPicker->tameParam = proc.apvts.getParameter ("tame");
        algoPicker->getNoteSerial = [this] { return proc.noteSerial.load (std::memory_order_relaxed); };
        algoPicker->onHint = [this] (const juce::String& t) { hint.setText (serious ? ui::plainTip (t) : t); };
        algoPicker->levelParam = [this] (int o) -> juce::RangedAudioParameter*
        {
            static const char* const ids[4] = { nullptr, "donk", "tone", "click" };
            return o > 0 && o < 4 ? proc.apvts.getParameter (ids[o]) : nullptr;
        };
        algoPicker->fbParam = [this] (int o) -> juce::RangedAudioParameter*
        {
            return o >= 0 && o < 4 ? proc.apvts.getParameter (DonkBassProcessor::opPrefix (o) + "fb") : nullptr;
        };
        addChildComponent (*algoPicker);
    }
    algoPicker->fullBounds = { 16, 124, 668, 248 };                    // over the whole ADVANCED page area
    algoPicker->riseFrom = algoPlate;
    algoPicker->animated = ! serious;
    algoPicker->open();
}

void DonkBassEditor::applyAlgorithm()
{
    // the level bars sit in their operator's row (their labels are the row headers); what they do follows the
    // ROUTING, so their hints say it; the picture + editor redraw
    const int m = routingNow (proc);
    const auto lay = routing::layout (routing::autoCells (m), m, { 0.0f, 0.0f, 100.0f, 100.0f }, 10.0f, 10.0f, 4.0f, false, 20.0f, 20.0f, 0.0f);   // only for "connected"
    auto tip = [&] (const char* id, int op, const char* heardTxt, const char* modTxt)
    {
        c (id).setName ({});
        if (auto* t = dynamic_cast<juce::SettableTooltipClient*> (&c (id)))
            t->setTooltip (! lay.connected[op] ? juce::String (kRtNames[op]) + " LEVEL: not connected. patch it in ALGORITHM."
                                               : juce::String ((m & donk::rtBit (op, 4)) ? heardTxt : modTxt));
    };
    tip ("donk",  1, "BODY LEVEL: how loud BODY is (it's heard in this routing).", "DONK: BODY smacks what it's patched into. the donk itself.");
    tip ("tone",  2, "TONE LEVEL: how loud TONE is (it's heard in this routing).", "TONE: how hard TONE hits what it's patched into.");
    tip ("click", 3, "CLICK LEVEL: how loud CLICK is (it's heard in this routing).", "CLICK: how much click on top.");
    if (algoView != nullptr) algoView->refresh();
    if (algoPicker != nullptr) algoPicker->refresh();
}

//---------------------------------------------------------------- BOING curve (MORE)
PitchCurveView::PitchCurveView (juce::RangedAudioParameter& a, juce::RangedAudioParameter& cu, juce::RangedAudioParameter& bo, juce::UndoManager* um)
    : aAmt (a, [this] (float v) { amt = v; repaint(); }, um),
      aCurve (cu, [this] (float v) { curve = v; repaint(); }, um),
      aBounce (bo, [this] (float v) { bounce = v; repaint(); }, um)
{
    aAmt.sendInitialUpdate(); aCurve.sendInitialUpdate(); aBounce.sendInitialUpdate();
}

juce::Point<float> PitchCurveView::curvePoint (float x) const
{
    const auto p = plotArea();
    const float mid = p.getCentreY();
    const float dir = amt >= 0.0f ? 1.0f : -1.0f;                           // up-swoops drawn falling, down-swoops rising
    const float c = curve * 0.01f, bo = bounce * 0.01f;
    const float k = c < 0.0f ? -4.6f + c * 7.4f : -4.6f + c * 8.6f;
    float y;
    if (x < 1.0f) y = 1.0f - donk::curveShape (x, k);
    else { const float xb = x - 1.0f; y = -bo * 0.35f * std::sin (donk::kTwoPi * xb) * std::exp (-3.0f * xb); }
    return { p.getX() + p.getWidth() * x / 2.2f, mid - dir * y * (p.getHeight() * 0.5f - 1.0f) };
}

juce::Point<float> PitchCurveView::handlePos (int which) const
{
    // CURVE: the middle of the drop. BOUNCE: the bounce's first swing (on the line when there's no bounce)
    return curvePoint (which == 1 ? 0.5f : 1.25f);
}

int PitchCurveView::handleAt (juce::Point<float> m) const
{
    int best = 0;
    float bd = 11.0f;
    for (int h = 1; h <= 2; ++h)
    {
        const float d = handlePos (h).getDistanceFrom (m);
        if (d < bd) { bd = d; best = h; }
    }
    return best;
}

void PitchCurveView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (ui::panel);
    g.fillRoundedRectangle (b, 3.0f);
    g.setColour (hover ? ui::lime.withAlpha (0.5f) : ui::charcoal);
    g.drawRoundedRectangle (b, 3.0f, 1.0f);
    const auto p = plotArea();
    g.setColour (ui::grid);
    g.drawHorizontalLine ((int) p.getCentreY(), p.getX(), p.getRight());   // 0 st: where the drop lands
    juce::Path pth;
    const int N = 60;
    for (int i = 0; i <= N; ++i)
    {
        const auto q = curvePoint (2.2f * (float) i / (float) N);
        if (i == 0) pth.startNewSubPath (q); else pth.lineTo (q);
    }
    const bool on = std::abs (amt) > 0.05f;
    g.setColour (ui::lime.withAlpha (on ? 0.12f : 0.05f));
    g.strokePath (pth, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (on ? ui::lime : ui::dim.withAlpha (0.6f));
    g.strokePath (pth, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // the two handles: CURVE (middle of the drop), BOUNCE (the swing after it); lit when hovered / held
    for (int h = 1; h <= 2; ++h)
    {
        const auto c = handlePos (h);
        const bool lit = h == held || (held == 0 && h == hot);
        const float r = lit ? 4.5f : 3.5f;
        if (lit)
        {
            g.setColour (ui::lime.withAlpha (0.25f));
            g.fillEllipse (c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f);
        }
        g.setColour (ui::panel);
        g.fillEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r);
        g.setColour (lit ? ui::lime : (on ? ui::lime.withAlpha (0.75f) : ui::dim));
        g.drawEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r, 1.5f);
        if (lit) g.fillEllipse (c.x - 1.5f, c.y - 1.5f, 3.0f, 3.0f);
    }
    g.setFont (ui::font (8.0f, true));
    g.setColour (ui::dim);
    const int show = held != 0 ? held : hot;
    g.drawText (show == 2 || (show == 0 && bounce > 0.0f) ? "BOUNCE " + juce::String (juce::roundToInt (bounce)) + " %"
                                                          : "CURVE " + juce::String (juce::roundToInt (curve)),
                b.reduced (4.0f, 2.0f).toNearestInt(), juce::Justification::topRight);
}

void PitchCurveView::mouseMove (const juce::MouseEvent& e)
{
    const int h = handleAt (e.position);
    if (h != hot)
    {
        hot = h;
        setMouseCursor (h != 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void PitchCurveView::mouseDown (const juce::MouseEvent& e)
{
    held = handleAt (e.position);                                           // only the handles drag
    if (held == 0) return;
    dragBounce = held == 2;
    startY = e.y;
    startV = dragBounce ? bounce : curve;
    (dragBounce ? aBounce : aCurve).beginGesture();
    repaint();
}

void PitchCurveView::mouseDrag (const juce::MouseEvent& e)
{
    if (held == 0) return;
    const float d = (float) (startY - e.y) * 1.5f;                          // up = more
    if (dragBounce) aBounce.setValueAsPartOfGesture (juce::jlimit (0.0f, 100.0f, startV + d));
    else            aCurve.setValueAsPartOfGesture (juce::jlimit (-100.0f, 100.0f, startV + d));
}

void PitchCurveView::mouseUp (const juce::MouseEvent& e)
{
    if (held == 0) return;
    (dragBounce ? aBounce : aCurve).endGesture();
    held = 0;
    hot = handleAt (e.position);
    repaint();
}

void PitchCurveView::mouseDoubleClick (const juce::MouseEvent&)
{
    aCurve.setValueAsCompleteGesture (0.0f);                                // the classic drop again
    aBounce.setValueAsCompleteGesture (0.0f);
}

