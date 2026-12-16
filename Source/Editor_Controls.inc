// Part of PluginEditor.cpp (one translation unit: PluginEditor.cpp #includes every Editor_*.inc in order).
// Split only to keep the files small; never compile this file on its own.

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
    if (! isShowing() || ui::serious) return;                             // SERIOUS (WILDNESS): a plain bar, no bubbles
    const float v = (float) valueToProportionOfLength (getValue()), heat = v * v;
    if (v < 0.02f && bubbles.empty()) return;                             // idle at 0 %
    if (! ui::awake()) return;                                            // nothing playing, mouse away: bubbles pause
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
            it.isTicked = i == index && ! (hideTick && hideTick());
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
    if (extendMenu) extendMenu (m);
    juce::Component::SafePointer<StepSelector> safe (this);
    m.setLookAndFeel (&getLookAndFeel());                     // menus are their own windows: hand them the plugin's look
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                     [safe] (int result)
                     {
                         if (safe == nullptr) return;
                         safe->pressedZone = -1;
                         if (result > 0 && safe->onMenuResult && safe->onMenuResult (result)) { safe->repaint(); return; }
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
        const int table = iconTable ? iconTable() : index;
        const auto ic = juce::Rectangle<float> (mid.getX() + 4.0f, mid.getY() + 5.0f, 26.0f, mid.getHeight() - 10.0f);
        g.setColour (ui::grid);
        g.drawHorizontalLine ((int) ic.getCentreY(), ic.getX(), ic.getRight());
        juce::Path w;
        const auto& wb = donk::waveBank();
        for (int i = 0; i <= 52; ++i)
        {
            const float px = ic.getX() + ic.getWidth() * (float) i / 52.0f;
            const float py = ic.getCentreY() - wb.read (table, (float) i / 52.0f) * ic.getHeight() * 0.5f;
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
