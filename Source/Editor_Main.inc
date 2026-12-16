// Part of PluginEditor.cpp (one translation unit: PluginEditor.cpp #includes every Editor_*.inc in order).
// Split only to keep the files small; never compile this file on its own.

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
    const char* const kNewDonkTip = "NEW DONK: pull the lever. donk guaranteed.";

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
    setOpaque (true);                                       // the cached background covers every pixel: nothing behind needs drawing
    bounceListener.ed = this;
    serious = proc.uiSerious >= 0 ? proc.uiSerious != 0 : loadSerious();   // SERIOUS: this project's, else the last one used
    ui::serious = serious;

    // ================= always visible: toolbar
    // presets: files in AppData\Roaming\Donk\Donk Bass\Presets, subfolders = sections in the list
    presetSelector.textFor = [this] (int) { return proc.currentPresetName + (shownDirty ? " *" : ""); };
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
        captureKnobs();                                                     // the knobs swing to the preset's values
        proc.loadPreset (presetFileList[i]);
        if (donkIt != nullptr && ! serious) { morphJiggle = false; donkIt->play (false); }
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
    {   // SERIOUS: after RESET in the footer, a latching switch (lit while on). Also in the SIZE menu.
        auto& sb = addButton ("SERIOUS", "SERIOUS: plain, professional look. no animations.", Always,
                              [this] { setSerious (! serious, true); });
        sb.getProperties().set ("latch", true);                          // stays on: gets an LED in the SERIOUS look
    }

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
        st->onMove = [this] { repaint(); };                                // the panel's theme wipe follows the slide (as in DONK RISER)
        styleStrip = st.get();
        place (*st, Easy);
        byId["styles"] = st.get();
        owned.push_back (std::move (st));
        auto d = std::make_unique<DonkItButton>();
        d->onClick = [this]                                                // on the click: the new donk is there at once
        {
            if (! serious && --doctorCountdown <= 0)
            {   // once in a while (about every 25 rolls) the plague doctor nods or flinches
                doctorCountdown = 18 + juce::Random::getSystemRandom().nextInt (15);
                doctor.react (juce::Random::getSystemRandom().nextBool());
            }
            captureKnobs();                                                // the knobs swing from where they were
            proc.generateDonk (proc.easyStyle);
            proc.rollCount = juce::jmin (99999, proc.rollCount + 1);
            rollCounter.setValue (proc.rollCount);
            afterNewSound (true, false);                                   // all knobs swing at once with the faint flash, as always;
        };                                                                 // the slot machine runs on its own (independent of the knobs)
        d->onSparks = [this] (float heat) { if (donkIt != nullptr) confetti.sparks (donkIt->getBounds().toFloat().reduced (6.0f, 4.0f), heat); };
        d->onTriple = [this] (int sym)                                     // three 7s: confetti. three skulls: frowns
        {
            if (donkIt == nullptr) return;
            if (sym == DonkItButton::kSeven || sym == DonkItButton::kSkull)
                confetti.burst (donkIt->getBounds().toFloat(), sym == DonkItButton::kSkull);
            else
                confetti.popSymbols (donkIt->getBounds().toFloat(), sym);
        };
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
            const float t = juce::jlimit (0.0f, 1.0f, (1.0f - a) / 0.6f);   // swing: ~0.42 s, with a little overshoot
            const float glow = juce::jlimit (0.0f, 1.0f, (a - 0.36f) / 0.64f);   // a clear lime flash, gone after ~0.45 s
            for (auto* k : { "easy_donk", "easy_tone", "easy_click", "easy_m1d", "easy_card", "easy_pitch", "easy_grit", "easy_wide" })
            {
                bool moved = true;                                        // only the knobs that actually turned light up
                if (auto* sl = dynamic_cast<juce::Slider*> (&c (k)))
                    moved = std::abs ((float) sl->getProperties().getWithDefault ("animFrom", 0.0f)
                                      - (float) sl->valueToProportionOfLength (sl->getValue())) > 0.004f;
                c (k).getProperties().set ("glow", moved ? glow : 0.0f);
                c (k).getProperties().set ("flash", moved ? glow : 0.0f);   // the cap lights up too (not on hover / drag)
                c (k).getProperties().set ("jiggle", morphJiggle);
                c (k).getProperties().set ("animT", t);
                c (k).repaint();
            }
        };
        d->getCharge = [this] { return proc.apvts.getRawParameterValue ("weirdness")->load() * 0.01f; };
        donkIt = d.get();
        place (*d, Easy);
        byId["donkit"] = d.get();
        owned.push_back (std::move (d));
        rollCounter.setValue (proc.rollCount);
        place (rollCounter, Easy);                                         // ROLLS 00042, under DEEP FRYER

        addButton ("<", "BACK: the one before. it was fine actually.", Easy,
                   [this] { captureKnobs(); proc.stepHistory (-1); afterNewSound(); });
        addButton (">", "FORWARD: back to the newer one.", Easy, [this] { captureKnobs(); proc.stepHistory (1); afterNewSound(); });
        addButton ("MORPH", "MORPH DONK: same donk, new haircut.", Easy,
                   [this] { if (proc.allLocked()) return; captureKnobs(); proc.varyDonk(); morphJiggle = true; afterNewSound (true, false); if (! serious) morphSpinner.spin(); });   // knobs swing, NEW DONK stays still, the radiation symbol spins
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
        c ("btn_MORPH").getProperties().set ("radAngle", 0.0f);           // the radiation symbol (was on NEW DONK) lives here now
        morphSpinner.button = &c ("btn_MORPH");
        morphSpinner.getCharge = [this] { return proc.apvts.getRawParameterValue ("weirdness")->load() * 0.01f; };
        morphSpinner.isLocked = [this] { return proc.allLocked(); };
        morphSpinner.start();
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

    // ---- 2026-12 sound shaping on ADVANCED: SHAPE (in the WAVE menu), FIXED Hz (in the RATIO menu), FOLD, ALGORITHM
    for (int op = 0; op < kOps; ++op)
    {
        const auto pre = DonkBassProcessor::opPrefix (op);
        auto* shapeP = proc.apvts.getParameter (pre + "shape");
        auto* fixedP = proc.apvts.getParameter (pre + "fixed");
        auto* hzP    = proc.apvts.getParameter (pre + "hz");
        auto shapeNow = [shapeP] { return juce::roundToInt (shapeP->convertFrom0to1 (shapeP->getValue())); };
        auto fixedNow = [fixedP] { return fixedP->getValue() > 0.5f; };
        auto hzNow    = [hzP] { return hzP->convertFrom0to1 (hzP->getValue()); };
        auto setParam = [] (juce::RangedAudioParameter* prm, float plain)
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
            prm->endChangeGesture();
        };
        // WAVE: the SHAPE bank as its own section in the menu; picking a WAVE (or stepping) goes back to the wave list
        auto* w = waves[op];
        w->hideTick  = [shapeNow] { return shapeNow() > 0; };
        w->iconTable = [w, shapeNow] { return shapeNow() > 0 ? donk::kNumWaves + shapeNow() - 1 : w->getIndex(); };
        w->textFor   = [w, shapeNow] (int i)
        {
            if (shapeNow() > 0) return juce::String (donk::kShapeNames[juce::jlimit (0, donk::kNumShapes - 1, shapeNow() - 1)]);
            return juce::String (donk::kWaveNames[juce::jlimit (0, donk::kNumWaves - 1, i)]);
        };
        w->extendMenu = [shapeNow] (juce::PopupMenu& m)
        {
            m.addColumnBreak();
            m.addSectionHeader ("SHAPES");
            const auto& wb = donk::waveBank();
            for (int n = 1; n <= donk::kNumShapes; ++n)
            {
                juce::PopupMenu::Item it (donk::kShapeNames[n - 1]);
                it.itemID = 1000 + n;
                it.isTicked = shapeNow() == n;
                juce::Image img (juce::Image::ARGB, 52, 28, true, juce::SoftwareImageType());
                {
                    juce::Graphics ig (img);
                    juce::Path wave;
                    for (int k = 0; k <= 52; ++k)
                    {
                        const float px = 2.0f + 48.0f * (float) k / 52.0f, py = 14.0f - wb.read (donk::kNumWaves + n - 1, (float) k / 52.0f) * 11.0f;
                        if (k == 0) wave.startNewSubPath (px, py); else wave.lineTo (px, py);
                    }
                    ig.setColour (ui::lime);
                    ig.strokePath (wave, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                }
                auto di = std::make_unique<juce::DrawableImage>();
                di->setImage (img);
                it.image = std::move (di);
                m.addItem (std::move (it));
            }
        };
        w->onMenuResult = [shapeP, setParam] (int r)
        {
            if (r > 1000) { setParam (shapeP, (float) (r - 1000)); return true; }
            setParam (shapeP, 0.0f);                                     // a WAVE picked: the wave list again
            return false;
        };
        {
            auto pick = w->onPick;
            w->onPick = [pick, shapeP, setParam] (int i) { setParam (shapeP, 0.0f); if (pick) pick (i); };   // arrows / wheel: waves
        }
        watchers.push_back (std::make_unique<juce::ParameterAttachment> (*shapeP, [w] (float) { w->repaint(); }));
        // RATIO: FIXED Hz (ignore the key) as a menu section; while fixed, the box shows Hz and the arrows / wheel move it in semitones
        auto* r = ratios[op];
        r->textFor = [fixedNow, hzNow] (int i)
        {
            if (fixedNow()) { const float h = hzNow(); return (h >= 1000.0f ? juce::String (h / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (h)) + " Hz"); }
            return juce::String (donk::kRatios[juce::jlimit (0, donk::kNumRatios - 1, i)], 2);
        };
        auto* clickFixedP = op == donk::Mod3 ? proc.apvts.getParameter ("click_fixed") : nullptr;
        r->extendMenu = [fixedNow, hzNow, clickFixedP] (juce::PopupMenu& m)
        {
            m.addColumnBreak();
            if (clickFixedP != nullptr)                                     // CLICK: the old CLICK FIXED (as if C5, any key / octave)
            {
                m.addSectionHeader ("CLICK PITCH");
                m.addItem (2100, "SAME CLICK ON EVERY NOTE  (C5)", true, clickFixedP->getValue() > 0.5f);
            }
            m.addSectionHeader ("FIXED Hz  (same pitch on every key)");
            m.addItem (2000, fixedNow() ? "FIXED: on  (click = follow the key again)" : "FIXED: off", true, fixedNow());
            static const float presets[] = { 55.0f, 82.41f, 110.0f, 220.0f, 261.63f, 440.0f, 880.0f, 1760.0f, 3520.0f };
            for (int k = 0; k < (int) std::size (presets); ++k)
            {
                const float h = presets[k];
                m.addItem (2001 + k, (h >= 1000.0f ? juce::String (h / 1000.0f, 2) + " kHz" : juce::String (h, h < 100.0f ? 1 : 0) + " Hz"),
                           true, fixedNow() && std::abs (hzNow() - h) < 0.5f);
            }
        };
        r->onMenuResult = [fixedP, hzP, fixedNow, setParam, clickFixedP] (int res)
        {
            static const float presets[] = { 55.0f, 82.41f, 110.0f, 220.0f, 261.63f, 440.0f, 880.0f, 1760.0f, 3520.0f };
            if (res == 2100 && clickFixedP != nullptr) { setParam (clickFixedP, clickFixedP->getValue() > 0.5f ? 0.0f : 1.0f); return true; }
            if (res == 2000) { setParam (fixedP, fixedNow() ? 0.0f : 1.0f); return true; }
            if (res > 2000) { setParam (hzP, presets[juce::jlimit (0, (int) std::size (presets) - 1, res - 2001)]); setParam (fixedP, 1.0f); return true; }
            if (fixedNow()) setParam (fixedP, 0.0f);                     // a ratio picked: follow the key again
            return false;
        };
        r->stepper = [fixedNow, hzNow, hzP, setParam] (int idx, int d)
        {
            if (fixedNow()) { setParam (hzP, juce::jlimit (10.0f, 5000.0f, hzNow() * std::exp2 ((float) d / 12.0f))); return -1; }   // a semitone
            return juce::jlimit (0, donk::kNumRatios - 1, idx + d);
        };
        watchers.push_back (std::make_unique<juce::ParameterAttachment> (*fixedP, [r] (float) { r->repaint(); }));
        watchers.push_back (std::make_unique<juce::ParameterAttachment> (*hzP,    [r] (float) { r->repaint(); }));
        // FOLD: under the envelope, next to SOFT / TRIM
        auto& fb = addBar (pre + "fold", "FOLD", juce::String (kOpLong[op]) + " FOLD: folds the wave back on itself. brassy, hollow, honky.", Adv);
        opExtraOf[&fb] = op;
    }
    {   // ALGORITHM: the live routing diagram, top left (click a box = that operator, anywhere else = the picker)
        auto av = std::make_unique<AlgoView>();
        av->getMask = [this] { return routingNow (proc); };
        av->getLayout = [this] { return (int) std::lround (proc.apvts.getRawParameterValue ("rt_layout")->load()); };
        av->getShown = [this] { return shownOp; };
        av->onOpenPicker = [this] { algoMenu(); };
        av->setTooltip ("ALGORITHM: click to edit the algorithm.");
        algoView = av.get();
        place (*av, Adv);
        byId["algoview"] = av.get();
        owned.push_back (std::move (av));
    }
    for (auto* id : { "algorithm", "tone_route", "click_route", "routing", "rt_layout" })
        watchers.push_back (std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter (id), [this] (float) { applyAlgorithm(); }));
    for (auto* id : { "donk", "tone", "click", "car_fb", "m1_fb", "m2_fb", "m3_fb", "tame" })   // the levels + FEEDBACK + TAME in the editor
        watchers.push_back (std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter (id),
                                                                         [this] (float) { if (algoPicker != nullptr && algoPicker->isVisible()) algoPicker->refresh(); }));
    opExtraOf.erase (&c ("trim"));                     // TRIM is BASE's LEVEL now: always shown, in the BASE row

    // ================= MORE page
    addBar ("pitch_amt",  "AMOUNT", "PITCH AMOUNT: how big the swoop.", More, true);
    addBar ("pitch_time", "TIME",   "PITCH TIME: how long the swoop.", More);
    addBar ("glide",      "GLIDE",  "GLIDE: slide between notes. wheee.", More);
    addToggle ("legato",  "LEGATO", "LEGATO: overlapping notes don't retrigger.", More);
    addBar ("flt_cut",    "CUTOFF",     "FILTER CUTOFF: lower = darker. rave next door.", More);
    addBar ("flt_res",    "RESONANCE",  "FILTER RESONANCE: squelch. acid optional.", More);
    addBar ("flt_env",    "ENV AMOUNT", "FILTER ENV AMOUNT: how far it sweeps.", More, true);
    addBar ("flt_dec",    "ENV DECAY",  "FILTER ENV DECAY: how long it sweeps.", More);
    {   // FILTER MODE: top-right of the FILTER plate. VOWEL: CUTOFF sweeps oo - oh - ah - eh - ee
        auto fm = std::make_unique<ParamStepSelector> (*proc.apvts.getParameter ("flt_mode"),
                                                       juce::StringArray (donk::kFltModeNames, 5), 12, false);
        fm->setTooltip ("FILTER MODE: low-pass, high-pass, band-pass, notch, or VOWEL (CUTOFF = which vowel).");
        place (*fm, More);
        byId["flt_mode"] = fm.get();
        owned.push_back (std::move (fm));
    }
    {   // BOING curve: right of the PITCH DROP bars
        auto cv = std::make_unique<PitchCurveView> (*proc.apvts.getParameter ("pitch_amt"), *proc.apvts.getParameter ("pitch_curve"),
                                                    *proc.apvts.getParameter ("pitch_bounce"), &proc.undo);
        cv->setTooltip ("BOING CURVE: drag the middle ball = how the drop bends, the right ball = bounce. double-click: classic.");
        place (*cv, More);
        byId["pitch_curve_view"] = cv.get();
        owned.push_back (std::move (cv));
    }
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
        t->onRemove = [this, i]
        {
            spawnGhost (*fxTabs[i], fxTabs[i]->getLocalBounds(), 0.3f, 180.0);   // it shrinks away, the rest close the gap
            proc.undo.beginNewTransaction ("Remove FX"); proc.removeFx (i); chainChanged();
        };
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
            if (slot != cur) { proc.moveFx (i, slot); layoutFxTabs (true); }   // the others slide aside
        };
        t->onDragEnd = [this] { draggingFx = -1; layoutFxTabs (true); renderBackground(); repaint(); };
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
    fxSelector ("drv_type", DonkBassProcessor::kDriveTypeNames, 10, "TYPE",
                "DRIVE TYPE: pick the flavour. DESTROY = carnage.", 2);
    fxKnob ("drv_amt",  "AMOUNT", "DRIVE AMOUNT: how dirty.", 2);
    fxKnob ("drv_tone", "TONE",   "DRIVE TONE: tame the fizz.", 2);
    fxKnob ("drv_mix",  "MIX",    "DRIVE MIX: dirt blended with clean.", 2);
    // CHORUS
    fxKnob ("ch_rate",  "RATE",  "CHORUS RATE: wobble speed.", 3);
    fxKnob ("ch_depth", "DEPTH", "CHORUS DEPTH: how much wobble.", 3);
    fxKnob ("ch_mix",   "MIX",   "CHORUS MIX: dry to wet.", 3);
    // DELAY
    fxSelector ("dly_mode", DonkBassProcessor::kDelayModeNames, 5, "MODE",
                "DELAY MODE: stereo, ping pong, mono, slapback, smear.", 4);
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
    fxKnob ("width_lo", "MONO BELOW", "MONO BELOW: everything under this stays mono.", 5);
    // REVERB
    fxSelector ("rv_mode", DonkBassProcessor::kVerbModeNames, 5, "MODE",
                "REVERB MODE: room, plate, hall, spring, gated.", 6);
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
    // COMB
    fxKnob ("comb_tune", "TUNE",     "COMB TUNE: semitones from the note you play.", 13, true);
    fxKnob ("comb_fb",   "FEEDBACK", "COMB FEEDBACK: how long it rings. metal pipe territory.", 13);
    fxKnob ("comb_damp", "DAMP",     "COMB DAMP: darker ring.", 13);
    fxKnob ("comb_mix",  "MIX",      "COMB MIX: dry to wet.", 13);
    // SHAPER
    {
        static const char* const kShpTypes[4] = { "TUBE", "HARD CLIP", "FOLD", "RECTIFY" };
        fxSelector ("shp_type", kShpTypes, 4, "TYPE", "SHAPER TYPE: tube, hard clip, fold, rectify.", 14);
    }
    fxKnob ("shp_drive", "DRIVE", "SHAPER DRIVE: how hard. level stays the same.", 14);
    fxKnob ("shp_mix",   "MIX",   "SHAPER MIX: dry to wet.", 14);
    shownFx = juce::jlimit (-1, DonkBassProcessor::kNumFx - 1, proc.lastFx);

    bgUpdater.fn = [this] { renderBackground(); repaint(); };
    hint.setText ({});                                 // nothing under the mouse: no tip
    addMouseListener (this, true);                     // every child reports to the hint bar + starts undo steps
    selectOp (donk::Mod1);                             // the MOD 1 BODY (donk) envelope is the one you reach for first
    applyAlgorithm();                                  // labels + route selectors for the ALGORITHM in this state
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
    addAndMakeVisible (confetti);                      // jackpot / bust particles, over everything, never takes clicks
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
    setSerious (serious, false);                       // every control in the right look from the start
    setupSliderGestures();
    proc.ensurePresetCleanMark();                           // a fresh instance: the * works from the first knob move
    presetDirtyPoll.tick = [this]
    {
        const bool d = proc.presetChanged();
        if (d != shownDirty) { shownDirty = d; presetSelector.repaint(); }
    };
    presetDirtyPoll.startTimerHz (4);
    startTimerHz (10);
}

//---------------------------------------------------------------- SERIOUS mode
bool DonkBassEditor::loadSerious()
{
    if (auto xml = juce::XmlDocument::parse (settingsFile()))
        return xml->getBoolAttribute ("serious", false);
    return false;
}

void DonkBassEditor::saveSerious (bool on)
{
    juce::XmlElement xml ("DONKBASS_SETTINGS");
    if (auto old = juce::XmlDocument::parse (settingsFile())) xml = *old;
    xml.setAttribute ("serious", on);
    xml.writeTo (settingsFile());
}

void DonkBassEditor::setSerious (bool on, bool remember)
{
    // looks only: no parameter, no sound and no preset changes. Saved with the project; `remember`: also the default
    // for new windows (settings.xml), like the zoom.
    serious = on;
    ui::serious = on;
    proc.uiSerious = on ? 1 : 0;                          // the project keeps what it showed
    if (remember) saveSerious (on);
    if (auto it = byId.find ("btn_SERIOUS"); it != byId.end())
        if (auto* sb = dynamic_cast<juce::TextButton*> (it->second))
        {
            sb->setToggleState (on, juce::dontSendNotification);
            sb->setTooltip (on ? "SERIOUS: on. click for the full DONK BASS look." : "SERIOUS: plain, professional look. no animations.");
        }
    if (donkIt != nullptr) donkIt->setPlain (on);
    if (auto it = byId.find ("weirdness"); it != byId.end())
    {
        it->second->setName (on ? "WILDNESS" : "CHORNOBYL DEEP FRYER");
        it->second->repaint();
    }
    for (auto* k : { "easy_donk", "easy_tone", "easy_click", "easy_m1d", "easy_card", "easy_pitch", "easy_grit", "easy_wide" })
        if (auto it = byId.find (k); it != byId.end())
        {   // no swing / flash left over
            it->second->getProperties().set ("animT", 1.0f);
            it->second->getProperties().set ("glow", 0.0f);
        }
    refreshVisibility();                                  // ROLLS hides / shows
    hint.setText ({});
    invalidateBackgrounds();                              // the whole panel changes look
    repaint();
}

DonkBassEditor::~DonkBassEditor()
{
    glows.clear();                       // first: each one unhooks from a control that must still exist (owned dies before glows)
    bounceListener.ed = nullptr;
    sliderGestures.ed = nullptr;
    closeTyper (false);
    proc.apvts.state.removeListener (this);
    cancelPendingUpdate();
    bgUpdater.cancelPendingUpdate();
    removeMouseListener (this);
    stopTimer();
    tapeShaker.stopTimer();
    morphSpinner.stop();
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
    b->addListener (&bounceListener);                                       // a tiny press-bounce when switched (normal themes)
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
    pg = juce::jlimit (0, kNumPages - 1, pg);
    // (no fade between tabs: the switch is instant)
    page = pg;
    proc.lastPage = page;
    trimBackgrounds();
    for (int i = 0; i < kNumPages; ++i)
        pageTabs[i]->setToggleState (i == page, juce::dontSendNotification);
    refreshVisibility();
    if (addMenu != nullptr) addMenu->setVisible (false);
    if (algoPicker != nullptr) algoPicker->setVisible (false);
    {
        const int t = shownTheme();
        if (bgDirty[page] || ! themeOk[page][t] || ! pageBg[page][t].isValid()) renderBackground();   // otherwise its cached picture is still right
    }
    repaint();
}

void DonkBassEditor::spawnGhost (juce::Component& source, juce::Rectangle<int> area, float shrinkTo, double ms)
{
    // a picture of what's leaving, on top of everything, shrinking / fading away (normal themes only)
    if (serious || ! isShowing() || area.isEmpty()) return;
    const float sc = juce::jlimit (1.0f, 3.0f, juce::Component::getApproximateScaleFactorForComponent (this));
    auto img = source.createComponentSnapshot (area, true, sc);
    auto gh = std::make_unique<GhostFade> (img, shrinkTo, ms);
    gh->setBounds (getLocalArea (&source, area));
    addAndMakeVisible (*gh);
    gh->toFront (false);
    auto* raw = gh.get();
    juce::Component::SafePointer<DonkBassEditor> sp (this);
    gh->onDone = [sp, raw]
    {
        juce::MessageManager::callAsync ([sp, raw]
        {
            if (sp == nullptr) return;
            auto& v = sp->ghosts;
            v.erase (std::remove_if (v.begin(), v.end(), [raw] (const std::unique_ptr<GhostFade>& g) { return g.get() == raw; }), v.end());
        });
    };
    ghosts.push_back (std::move (gh));
}

void DonkBassEditor::layoutFxTabs (bool animate)
{
    // animate (normal themes, FX page on screen): units glide to their new places, new ones pop in with a small bounce
    const auto chain = proc.getFxChain();
    const int n = (int) chain.size(), step = chainStep (n);
    const bool anim = animate && ! serious && isShowing() && page == FxPage;
    auto& animator = juce::Desktop::getInstance().getAnimator();
    for (int k = 0; k < n; ++k)
    {
        const int m = chain[(size_t) k];
        if (m == draggingFx) continue;
        const juce::Rectangle<int> to (kChainX + k * step, 124, step - 3, 30);
        const bool wasThere = std::find (lastChainShown.begin(), lastChainShown.end(), m) != lastChainShown.end();
        if (anim && wasThere && fxTabs[m]->getBounds() != to)
            animator.animateComponent (fxTabs[m], to, 1.0f, 140, false, 0.3, 0.0);   // glide (reorder, gaps closing)
        else
        {
            animator.cancelAnimation (fxTabs[m], false);
            fxTabs[m]->setBounds (to);
        }
        if (anim && ! wasThere) fxPopStart[m] = juce::Time::getMillisecondCounterHiRes();
    }
    if (anim && ! fxPopStart.empty())
    {
        fxPop.tick = [this]
        {
            const double now = juce::Time::getMillisecondCounterHiRes();
            for (auto it = fxPopStart.begin(); it != fxPopStart.end();)
            {
                auto* t = fxTabs[it->first];
                const float u = juce::jlimit (0.0f, 1.0f, (float) ((now - it->second) / 220.0));
                const float um = u - 1.0f, e = 1.0f + 2.7f * um * um * um + 1.7f * um * um;   // pops in, overshoots, settles
                const float sc = juce::jmax (0.05f, 0.4f + 0.6f * e);
                const auto cc = t->getBounds().toFloat().getCentre();
                t->setTransform (u >= 1.0f ? juce::AffineTransform() : juce::AffineTransform::scale (sc, sc, cc.x, cc.y));
                if (u >= 1.0f) it = fxPopStart.erase (it); else ++it;
            }
            if (fxPopStart.empty()) fxPop.stopTimer();
        };
        fxPop.startTimerHz (60);
    }
    lastChainShown = chain;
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
    layoutFxTabs (true);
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
        auto& pr = pageTabs[i]->getProperties();
        const bool was = (bool) pr.getWithDefault ("locked", false);
        if (was != tabLocked[i] && ! serious && isShowing())
        {   // the tape is slapped on / peeled off (side varies)
            if (tabLocked[i]) { pr.set ("tapeSlap", 0.0f); pr.remove ("tapePeel"); }
            else { pr.set ("tapePeel", 0.0f); pr.set ("tapeSide", tapeRnd.nextBool() ? 1.0f : -1.0f); pr.set ("tapeSlap", 1.0f); }
            startTapeAnim();
        }
        pr.set ("locked", tabLocked[i]);
        pageTabs[i]->repaint();
    }
    if (donkIt != nullptr) donkIt->setAllLocked (proc.allLocked());
    {   // MORPH: nothing to morph when everything is locked: dimmed (no tape), clicks do nothing
        auto& m = c ("btn_MORPH");
        const bool lockedAll = proc.allLocked();
        if (! morphDimInit || serious || ! isShowing())
        {   // first time / SERIOUS / not on screen: straight there
            morphDimInit = true;
            morphDimTarget = lockedAll;
            morphFader.stopTimer();
            applyMorphDim (lockedAll ? 1.0f : 0.0f);
        }
        else if (lockedAll != morphDimTarget)
        {   // fade (~0.2 s): dims and sinks a little, the reverse when it comes back
            morphDimTarget = lockedAll;
            morphFrom = morphDimV;
            morphFadeStart = juce::Time::getMillisecondCounterHiRes() * 0.001;
            morphFader.tick = [this]
            {
                const float t = juce::jlimit (0.0f, 1.0f, (float) ((juce::Time::getMillisecondCounterHiRes() * 0.001 - morphFadeStart) / 0.2));
                const float e = t * t * (3.0f - 2.0f * t);
                const float target = morphDimTarget ? 1.0f : 0.0f;
                applyMorphDim (morphFrom + (target - morphFrom) * e);
                if (t >= 1.0f) morphFader.stopTimer();
            };
            morphFader.startTimerHz (60);
        }
        if (auto* tc = dynamic_cast<juce::SettableTooltipClient*> (&m))
            tc->setTooltip (proc.allLocked() ? "MORPH DONK: all locked. nothing to morph." : "MORPH DONK: same donk, new haircut.");
    }
}

void DonkBassEditor::applyMorphDim (float v)
{
    // MORPH DONK switched off: dim (and with it greyer on the dark panel), a touch smaller, sunk 2 px
    morphDimV = v;
    auto& m = c ("btn_MORPH");
    m.setAlpha (1.0f - 0.65f * v);
    const auto bc = m.getBounds().toFloat().getCentre();                 // (the transform works in the parent's space)
    m.setTransform (v <= 0.0f ? juce::AffineTransform()
                              : juce::AffineTransform::scale (1.0f - 0.04f * v, 1.0f - 0.04f * v, bc.x, bc.y).translated (0.0f, 2.0f * v));
}

void DonkBassEditor::bounceButton (juce::Button& b)
{
    // toggles: pushed in a little, spring back with a tiny overshoot (~0.25 s)
    if (serious || ! isShowing()) return;
    bounceStart[&b] = juce::Time::getMillisecondCounterHiRes();
    bouncer.tick = [this]
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        for (auto it = bounceStart.begin(); it != bounceStart.end();)
        {
            auto* btn = it->first;
            const float u = juce::jlimit (0.0f, 1.0f, (float) ((now - it->second) / 250.0));
            const float sc = 1.0f - 0.1f * std::sin (juce::MathConstants<float>::twoPi * u * 0.9f) * std::exp (-3.5f * u);
            const auto cc = btn->getBounds().toFloat().getCentre();
            btn->setTransform (u >= 1.0f ? juce::AffineTransform() : juce::AffineTransform::scale (sc, sc, cc.x, cc.y));
            if (u >= 1.0f) it = bounceStart.erase (it); else ++it;
        }
        if (bounceStart.empty()) bouncer.stopTimer();
    };
    bouncer.startTimerHz (60);
}

void DonkBassEditor::startTapeAnim()
{
    // NO REROLL tapes going on (0.25 s) / coming off (0.3 s)
    tapeAnimLast = juce::Time::getMillisecondCounterHiRes();
    tapeAnim.tick = [this]
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const float dt = (float) ((now - tapeAnimLast) * 0.001);
        tapeAnimLast = now;
        bool running = false;
        for (int i = 0; i < kNumPages; ++i)
        {
            auto& pr = pageTabs[i]->getProperties();
            const float sl = (float) pr.getWithDefault ("tapeSlap", 1.0f);
            if (sl < 1.0f) { pr.set ("tapeSlap", juce::jmin (1.0f, sl + dt / 0.25f)); running = true; pageTabs[i]->repaint(); }
            if (pr.contains ("tapePeel"))
            {
                const float pe = (float) pr["tapePeel"] + dt / 0.3f;
                if (pe >= 1.0f) pr.remove ("tapePeel"); else { pr.set ("tapePeel", pe); running = true; }
                pageTabs[i]->repaint();
            }
        }
        if (! running) tapeAnim.stopTimer();
    };
    tapeAnim.startTimerHz (60);
}

void DonkBassEditor::shakeTapes()
{
    // same wiggle the padlocks had (~0.4 s, a few degrees, settling), each locked tab starting ~70 ms after the last
    if (serious) return;                                                  // SERIOUS: no animations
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
    if (animate && donkIt != nullptr && ! serious) donkIt->play (buttonAnim);   // SERIOUS: no animations
}

bool DonkBassEditor::isShown (juce::Component* comp) const
{
    if (comp == &rollCounter) return ! serious;                           // SERIOUS: ROLLS hidden (it still counts)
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
    if (algoView != nullptr) algoView->repaint();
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
    if (styleStrip->getIndex() != proc.easyStyle && ! serious)
        ensureThemes (styleStrip->wipePos(), proc.easyStyle);      // the theme wipe needs these pictures ready
    styleStrip->setIndex (proc.easyStyle);
}

void DonkBassEditor::captureKnobs()
{
    // remember where the EASY knobs are, so they can swing to the new sound's values (SERIOUS: they just jump)
    morphJiggle = false;                                             // (MORPH sets it again right after)
    if (serious) return;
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
    hint.setText (serious ? ui::plainTip (t) : t);
    hintHoldUntil = juce::Time::getMillisecondCounter() + 2000;
}

//---------------------------------------------------------------- one set of gestures for every knob / bar
void DonkBassEditor::setupSliderGestures()
{
    sliderGestures.ed = this;
    std::function<void (juce::Component&)> walk = [&] (juce::Component& parent)
    {
        for (auto* ch : parent.getChildren())
        {
            if (auto* s = dynamic_cast<juce::Slider*> (ch))
            {
                // double-click no longer resets (it types): the default moves to CTRL / CMD + click and the menu
                const double def = s->getDoubleClickReturnValue();
                s->getProperties().set ("defVal", s->isDoubleClickReturnEnabled() ? def : s->getMinimum());
                s->setDoubleClickReturnValue (false, def);
                // SHIFT while dragging: fine steps (JUCE's velocity mode, slow)
                s->setVelocityModeParameters (0.25, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
                s->addMouseListener (&sliderGestures, false);
            }
            walk (*ch);
        }
    };
    walk (*this);
}

void DonkBassEditor::SliderGestures::mouseDown (const juce::MouseEvent& e)
{
    auto* s = dynamic_cast<juce::Slider*> (e.eventComponent);
    if (s == nullptr || ed == nullptr || ! s->isEnabled()) return;
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu m;
        m.addItem (1, "DEFAULT");
        m.addItem (2, "TYPE VALUE...");
        juce::Component::SafePointer<juce::Slider> sp (s);
        auto* edp = ed;
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (s),
                         [sp, edp] (int r)
                         {
                             if (sp == nullptr || r == 0) return;
                             if (r == 1) edp->sliderToDefault (*sp);
                             else        edp->typeValue (*sp);
                         });
        return;
    }
    pendingDefault = (e.mods.isCtrlDown() || e.mods.isCommandDown()) ? s : nullptr;   // applied on release
}

void DonkBassEditor::SliderGestures::mouseUp (const juce::MouseEvent& e)
{
    // CTRL / CMD + click = default, set when the button comes up: the slider's own drag (even a tiny wobble) has
    // finished by then and can't pull it back to the old value
    auto* s = dynamic_cast<juce::Slider*> (e.eventComponent);
    if (s != nullptr && s == pendingDefault.getComponent() && ed != nullptr) ed->sliderToDefault (*s);
    pendingDefault = nullptr;
}

void DonkBassEditor::SliderGestures::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (auto* s = dynamic_cast<juce::Slider*> (e.eventComponent))
        if (ed != nullptr && s->isEnabled() && ! e.mods.isPopupMenu()) ed->typeValue (*s);
}

void DonkBassEditor::sliderToDefault (juce::Slider& s)
{
    proc.undo.beginNewTransaction ("Default");
    s.setValue ((double) s.getProperties().getWithDefault ("defVal", s.getMinimum()), juce::sendNotificationSync);
}

void DonkBassEditor::typeValue (juce::Slider& s)
{
    closeTyper (false);
    typerTarget = &s;
    typer = std::make_unique<juce::TextEditor>();
    auto& t = *typer;
    t.setFont (ui::font (13.0f, true));
    t.setJustification (juce::Justification::centred);
    t.setColour (juce::TextEditor::backgroundColourId, ui::panel);
    t.setColour (juce::TextEditor::textColourId, ui::lime);
    t.setColour (juce::TextEditor::outlineColourId, ui::lime.withAlpha (0.6f));
    t.setColour (juce::TextEditor::focusedOutlineColourId, ui::lime);
    t.setColour (juce::TextEditor::highlightColourId, ui::lime.withAlpha (0.3f));
    t.setSelectAllWhenFocused (true);
    t.setText (s.getTextFromValue (s.getValue()), false);
    const auto sb = getLocalArea (s.getParentComponent(), s.getBounds());
    const int w = juce::jmax (64, sb.getWidth()), hgt = 20;
    t.setBounds (juce::Rectangle<int> (w, hgt).withCentre (sb.getCentre()).constrainedWithin (getLocalBounds()));
    t.onReturnKey = [this] { closeTyper (true); };
    t.onEscapeKey = [this] { closeTyper (false); };
    t.onFocusLost = [this] { closeTyper (true); };
    addAndMakeVisible (t);
    t.toFront (true);
    t.grabKeyboardFocus();
    t.selectAll();
}

void DonkBassEditor::closeTyper (bool apply)
{
    if (typer == nullptr) return;
    if (apply && typerTarget != nullptr)
    {
        auto& s = *typerTarget;
        const auto txt = typer->getText().trim();
        if (txt.isNotEmpty())
        {
            proc.undo.beginNewTransaction ("Type value");
            s.setValue (juce::jlimit (s.getMinimum(), s.getMaximum(), s.getValueFromText (txt)), juce::sendNotificationSync);
        }
    }
    typerTarget = nullptr;
    typer->onReturnKey = nullptr; typer->onEscapeKey = nullptr; typer->onFocusLost = nullptr;
    typer->setVisible (false);
    removeChildComponent (typer.get());
    // deleted later: we may be inside one of its own callbacks
    auto* dying = typer.release();
    juce::MessageManager::callAsync ([dying] { delete dying; });
}

void DonkBassEditor::mouseMove (const juce::MouseEvent& e)
{
    ui::poke();
    if (juce::Time::getMillisecondCounter() < hintHoldUntil) return;      // a lock message is showing
    for (auto* comp = e.eventComponent; comp != nullptr && comp != this; comp = comp->getParentComponent())
        if (auto* tc = dynamic_cast<juce::TooltipClient*> (comp))
        {
            const auto t = tc->getTooltip();
            if (t.isNotEmpty()) { hint.setText (serious ? ui::plainTip (t) : t); return; }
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
    ui::poke();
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
    m.addSectionHeader ("LOOK");
    m.addItem (100, "SERIOUS", true, serious);                     // ticked while on; click = switch
    juce::Component::SafePointer<DonkBassEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuAnchor), [safe, zs] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        if (r == 100) { safe->setSerious (! safe->serious, true); return; }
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

