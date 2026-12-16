#include "PluginProcessor.h"
#include <BinaryData.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginEditor.h"

namespace
{
    // every non-operator parameter, in the order of the p_[] lookup table
    enum PId
    {
        pDonk, pTone, pClick, pClickRoute, pOctave, pSubOn, pSubLevel,
        pVelBright, pKeyScale, pPitchAmt, pPitchTime, pGlide, pLegato,
        pCut, pRes, pFltEnv, pFltDec, pSync,
        pEqOn, pLowCut, pLowDb, pMidHz, pMidDb, pHighDb,
        pCompOn, pThr, pRatio, pAtk, pRel, pCompMix, pCompMode, pFxOn,
        pDrvOn, pDrvAmt, pDrvType, pDrvTone, pDrvMix,
        pChOn, pChRate, pChDepth, pChMix,
        pDlyOn, pDlyDiv, pDlyFb, pDlyTone, pDlyMix, pDlyMode, pDlyDuck,
        pWidthOn, pWidth, pHaas, pHaasMs,
        pVerbOn, pVerb, pSize, pDamp, pPre, pVerbMode, pVerbDecay, pVerbLowCut, pVerbDuck,
        pClipOn, pClip, pOut,
        pSoft1, pSoft2, pSoft3, pPh0, pPh1, pPh2, pPh3, pClickFixed, pToneRoute, pTame,
        pLfoDiv, pLfoTone, pLfoVib, pLfoCut,
        pOttDepth, pOttTime, pOttUp, pOttDown, pOttLow, pOttMid, pOttHigh, pOttOut,
        pPhOn, pPhRate, pPhDepth, pPhFb, pPhMix,
        pFlOn, pFlRate, pFlDepth, pFlFb, pFlMix,
        pBcOn, pBcBits, pBcRate, pBcMix,
        pTrOn, pTrAtk, pTrSus,
        pFsOn, pFsMode, pFsHz, pFsMix,
        pNoiseLevel, pNoiseColour, pNoiseFollow,
        pUniOn, pUniDetune, pUniSpread,
        pAlgorithm, pFltMode, pPitchCurve, pPitchBounce, pRouting,
        pCombOn, pCombTune, pCombFb, pCombDamp, pCombMix,
        pShpOn, pShpType, pShpDrive, pShpMix,
        pWidthLo,
        kNumP
    };
    const char* const kIds[kNumP] =
    {
        "donk", "tone", "click", "click_route", "octave", "sub_on", "sub_level",
        "vel_bright", "key_scale", "pitch_amt", "pitch_time", "glide", "legato",
        "flt_cut", "flt_res", "flt_env", "flt_dec", "env_sync",
        "eq_on", "eq_lowcut", "eq_low", "eq_midhz", "eq_mid", "eq_high",
        "comp_on", "comp_thr", "comp_ratio", "comp_atk", "comp_rel", "comp_mix", "comp_mode", "fx_on",
        "drv_on", "drv_amt", "drv_type", "drv_tone", "drv_mix",
        "ch_on", "ch_rate", "ch_depth", "ch_mix",
        "dly_on", "dly_div", "dly_fb", "dly_tone", "dly_mix", "dly_mode", "dly_duck",
        "width_on", "width", "haas", "haas_ms",
        "rv_on", "reverb", "rv_size", "rv_damp", "rv_pre", "rv_mode", "rv_decay", "rv_lowcut", "rv_duck",
        "clip_on", "clip", "output",
        "m1_soft", "m2_soft", "m3_soft", "car_phase", "m1_phase", "m2_phase", "m3_phase", "click_fixed", "tone_route", "tame",
        "lfo_div", "lfo_tone", "lfo_vib", "lfo_cut",
        "ott_depth", "ott_time", "ott_up", "ott_down", "ott_low", "ott_mid", "ott_high", "ott_out",
        "ph_on", "ph_rate", "ph_depth", "ph_fb", "ph_mix",
        "fl_on", "fl_rate", "fl_depth", "fl_fb", "fl_mix",
        "bc_on", "bc_bits", "bc_rate", "bc_mix",
        "tr_on", "tr_attack", "tr_sustain",
        "fs_on", "fs_mode", "fs_hz", "fs_mix",
        "noise_level", "noise_colour", "noise_follow",
        "uni_on", "uni_detune", "uni_spread",
        "algorithm", "flt_mode", "pitch_curve", "pitch_bounce", "routing",
        "comb_on", "comb_tune", "comb_fb", "comb_damp", "comb_mix",
        "shp_on", "shp_type", "shp_drive", "shp_mix",
        "width_lo"
    };
    // LFO / filter-LFO note lengths (beats): 1/1 1/2 1/4 1/8 1/16 1/4T 1/8T 1/4. 1/8.
    constexpr float kLfoDivBeats[9] = { 4.0f, 2.0f, 1.0f, 0.5f, 0.25f, 2.0f / 3.0f, 1.0f / 3.0f, 1.5f, 0.75f };
    constexpr float kDelayDivBeats[10] = { 0.125f, 1.0f / 6.0f, 0.25f, 1.0f / 3.0f, 0.375f, 0.5f, 2.0f / 3.0f, 0.75f, 1.0f, 2.0f };
}

const char* const DonkBassProcessor::kStyleNames[3] = { "CLASSIC", "MODERN", "HEAVY" };

const char* const DonkBassProcessor::kDelayModeNames[5] = { "STEREO", "PING PONG", "MONO", "SLAPBACK", "SMEAR" };
const char* const DonkBassProcessor::kVerbModeNames[5]  = { "ROOM", "PLATE", "HALL", "SPRING", "GATED" };
const char* const DonkBassProcessor::kDriveTypeNames[10] = { "SOFT", "TUBE", "DRIVE", "FOLD", "DIODE", "FUZZ", "DESTROY", "RECTIFY", "TAPE", "BITFOLD" };

const char* const DonkBassProcessor::kDelayDivNames[10] = { "1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8", "1/4T", "1/8.", "1/4", "1/2" };

juce::AudioProcessorValueTreeState::ParameterLayout DonkBassProcessor::createLayout()
{
    using namespace juce;

    auto dbText    = [] (float v, int) { return (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; };
    auto pctText   = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    auto bipText   = [] (float v, int) { return (v > 0.0f ? "+" : "") + String (roundToInt (v)) + " %"; };
    auto msText    = [] (float v, int) { return v < 10.0f ? String (v, 1) + " ms" : String (roundToInt (v)) + " ms"; };
    auto hzText    = [] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : String (roundToInt (v)) + " Hz"; };
    auto lfoText   = [] (float v, int) { return String (v, 2) + " Hz"; };
    auto stText    = [] (float v, int) { return (v > 0.0f ? "+" : "") + String (v, 1) + " st"; };
    auto ctText    = [] (float v, int) { return (v > 0.0f ? "+" : "") + String (roundToInt (v)) + " ct"; };
    auto hzRateText = [] (float v, int) { return String (v, 2) + " Hz"; };
    auto ratText   = [] (float v, int) { return String (v, 1) + " : 1"; };
    auto curveText = [] (float v, int) { return v == 0.0f ? String ("straight") : (v > 0 ? "+" : "") + String (roundToInt (v * 100.0f)) + " %"; };
    auto susText   = [] (float v, int) { return v <= 0.0f ? String ("-inf dB") : String ((v * 0.01f - 1.0f) * donk::kEnvRangeDb, 1) + " dB"; };
    auto lvlText   = [] (float v, int) { return String (roundToInt (v)); };
    auto ratioText = [] (float v, int) { return String (donk::kRatios[jlimit (0, donk::kNumRatios - 1, roundToInt (v))], 2); };
    auto fromTxt   = [] (const String& t) { return t.getFloatValue(); };
    auto hzFrom    = [] (const String& t) { const float v = t.getFloatValue(); return t.containsIgnoreCase ("k") ? v * 1000.0f : v; };
    auto ratioFrom = [] (const String& t)
    {
        const float want = t.getFloatValue();
        int best = donk::kRatioOne;
        for (int i = 0; i < donk::kNumRatios; ++i)
            if (std::abs (donk::kRatios[i] - want) < std::abs (donk::kRatios[best] - want)) best = i;
        return (float) best;
    };
    auto attr = [&] (auto toText, auto fromText)
    {
        return AudioParameterFloatAttributes().withStringFromValueFunction (toText).withValueFromStringFunction (fromText);
    };
    auto skewed = [] (float lo, float hi, float step, float centre)
    {
        NormalisableRange<float> r (lo, hi, step);
        r.setSkewForCentre (centre);
        return r;
    };

    StringArray waveNames;
    for (auto* n : donk::kWaveNames) waveNames.add (n);

    AudioProcessorValueTreeState::ParameterLayout layout;
    auto addF = [&] (const String& id, const String& name, NormalisableRange<float> range, float def, AudioParameterFloatAttributes a)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, def, a));
    };
    auto addB = [&] (const String& id, const String& name, bool def)
    {
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };
    auto addC = [&] (const String& id, const String& name, StringArray items, int def)
    {
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def));
    };

    // ---- operators
    const char* opNames[donk::kOps] = { "Base (Carrier)", "Mod 1 Body", "Mod 2 Tone", "Mod 3 Click" };
    // INIT = CLASSIC DONK, from a classic FM patch: TONE (1.00, W2, 5) > BODY (1.00, W2, 80) > BASE (0.50, W2, 100).
    // Envelopes are in dB: straight lines = classic FM-rack fades.
    const donk::EnvSet defaults[donk::kOps] = {
        { 0.0f, 0.105f, 0.0f, 0.015f, 0.0f, 0.9f, 0.0f },    // BASE (F): full for ~90 ms, then a fast drop (decay bent up)
        { 0.0f, 0.11f,  0.0f, 0.03f,  0.0f, 0.0f, 0.0f },    // BODY (E): fast exponential-style decay, ~100 ms
        { 0.0f, 0.05f,  0.0f, 0.02f,  0.0f, 0.0f, 0.0f },    // TONE (C): even shorter, ~50 ms
        { 0.0f, 0.02f,  0.0f, 0.01f,  0.0f, 0.0f, 0.0f } };  // CLICK: short burst (off in INIT: level 0)
    const int defWave[donk::kOps]  = { 1, 1, 1, 0 };          // W2 on BASE, BODY, TONE
    const int defRatio[donk::kOps] = { donk::kRatioHalf, donk::kRatioOne, donk::kRatioOne, donk::kRatioOne };   // 0.50, 1.00, 1.00
    for (int op = 0; op < donk::kOps; ++op)
    {
        const String p = opPrefix (op), n = opNames[op];
        const float maxAD = donk::envMaxAD (op) * 1000.0f, maxR = donk::envMaxR (op) * 1000.0f;
        addC (p + "wave", n + " Wave", waveNames, defWave[op]);
        addF (p + "ratio", n + " Ratio", { 0.0f, (float) (donk::kNumRatios - 1), 1.0f }, (float) defRatio[op], attr (ratioText, ratioFrom));
        addF (p + "fine", n + " Fine", { -100.0f, 100.0f, 1.0f }, 0.0f, attr (ctText, fromTxt));
        addF (p + "fb", n + " Feedback", { 0.0f, 100.0f, 1.0f }, 0.0f, attr (pctText, fromTxt));
        addF (p + "a",  n + " Attack",  { 0.0f, maxAD, 0.1f }, defaults[op].a * 1000.0f, attr (msText, fromTxt));
        addF (p + "d",  n + " Decay",   { 0.0f, maxAD, 0.1f }, defaults[op].d * 1000.0f, attr (msText, fromTxt));
        addF (p + "s",  n + " Sustain", { 0.0f, 100.0f, 0.1f }, defaults[op].s * 100.0f,
              attr (susText, [] (const String& t) { return jlimit (0.0f, 100.0f, (1.0f + t.getFloatValue() / donk::kEnvRangeDb) * 100.0f); }));
        addF (p + "r",  n + " Release", { 0.0f, maxR, 0.1f },  defaults[op].r * 1000.0f, attr (msText, fromTxt));
        addF (p + "ca", n + " Attack Curve",  { -1.0f, 1.0f, 0.01f }, defaults[op].ca, attr (curveText, fromTxt));
        addF (p + "cd", n + " Decay Curve",   { -1.0f, 1.0f, 0.01f }, defaults[op].cd, attr (curveText, fromTxt));
        addF (p + "cr", n + " Release Curve", { -1.0f, 1.0f, 0.01f }, defaults[op].cr, attr (curveText, fromTxt));
    }
    addF ("donk",  "Donk Level (Mod 1 > Base)",  { 0.0f, 99.0f, 1.0f }, 80.0f, attr (lvlText, fromTxt));   // BODY > BASE: 80
    addF ("tone",  "Tone Level (Mod 2 > Mod 1)", { 0.0f, 99.0f, 1.0f }, 5.0f, attr (lvlText, fromTxt));    // TONE > BODY: 5
    addF ("click", "Click Level (Mod 3)",        { 0.0f, 99.0f, 1.0f }, 0.0f, attr (lvlText, fromTxt));
    addC ("click_route", "Click Route", StringArray { "MOD 1 + BASE", "BASE", "MOD 1", "MOD 2" }, 0);
    addC ("octave", "Octave", StringArray { "-4", "-3", "-2", "-1", "0", "+1", "+2" }, 4);   // -4..-3: room for NEW DONK to compensate
    addB ("sub_on", "Sub On", false);
    addF ("sub_level", "Sub Level", { 0.0f, 100.0f, 1.0f }, 75.0f, attr (pctText, fromTxt));

    // ---- MORE page
    addF ("vel_bright", "Velocity > Brightness", { 0.0f, 100.0f, 1.0f }, 0.0f, attr (pctText, fromTxt));
    addF ("key_scale",  "Key Scaling",           { 0.0f, 100.0f, 1.0f }, 0.0f, attr (pctText, fromTxt));
    addF ("pitch_amt",  "Pitch Env Amount",      { -24.0f, 24.0f, 0.1f }, 0.0f, attr (stText, fromTxt));
    addF ("pitch_time", "Pitch Env Time",        skewed (1.0f, 500.0f, 0.1f, 60.0f), 60.0f, attr (msText, fromTxt));
    addF ("glide",      "Glide",                 skewed (0.0f, 1000.0f, 0.1f, 100.0f), 0.0f, attr (msText, fromTxt));
    addB ("legato",     "Legato", false);
    addF ("flt_cut",    "Filter Cutoff",         skewed (20.0f, 20000.0f, 1.0f, 1000.0f), 20000.0f, attr (hzText, hzFrom));
    addF ("flt_res",    "Filter Resonance",      { 0.0f, 100.0f, 1.0f }, 0.0f, attr (pctText, fromTxt));
    addF ("flt_env",    "Filter Env Amount",     { -100.0f, 100.0f, 1.0f }, 0.0f, attr (bipText, fromTxt));
    addF ("flt_dec",    "Filter Env Decay",      skewed (5.0f, 2000.0f, 0.1f, 250.0f), 300.0f, attr (msText, fromTxt));
    addB ("env_sync",   "Envelope Tempo Sync", false);

    // ---- FX page
    addB ("eq_on", "EQ On", false);
    addF ("eq_lowcut", "EQ Low Cut",   skewed (20.0f, 300.0f, 1.0f, 80.0f), 20.0f, attr (hzText, hzFrom));
    addF ("eq_low",    "EQ Low",       { -12.0f, 12.0f, 0.1f }, 0.0f, attr (dbText, fromTxt));
    addF ("eq_midhz",  "EQ Mid Freq",  skewed (150.0f, 8000.0f, 1.0f, 1000.0f), 1000.0f, attr (hzText, hzFrom));
    addF ("eq_mid",    "EQ Mid",       { -12.0f, 12.0f, 0.1f }, 0.0f, attr (dbText, fromTxt));
    addF ("eq_high",   "EQ High",      { -12.0f, 12.0f, 0.1f }, 0.0f, attr (dbText, fromTxt));
    addB ("comp_on", "Comp On", false);
    addF ("comp_thr",   "Comp Threshold", { -48.0f, 0.0f, 0.1f }, -18.0f, attr (dbText, fromTxt));
    addF ("comp_ratio", "Comp Ratio",     skewed (1.0f, 20.0f, 0.1f, 4.0f), 4.0f, attr (ratText, fromTxt));
    addF ("comp_atk",   "Comp Attack",    skewed (0.1f, 100.0f, 0.1f, 10.0f), 5.0f, attr (msText, fromTxt));
    addF ("comp_rel",   "Comp Release",   skewed (10.0f, 1000.0f, 1.0f, 150.0f), 120.0f, attr (msText, fromTxt));
    addF ("comp_mix",   "Comp Mix",       { 0.0f, 100.0f, 1.0f }, 100.0f, attr (pctText, fromTxt));
    addC ("comp_mode",  "Comp Mode",      StringArray { "NORMAL", "OTT" }, 0);
    addB ("fx_on",      "FX On",          true);
    addB ("drv_on", "Drive On", false);
    addF ("drv_amt",  "Drive Amount", { 0.0f, 100.0f, 1.0f }, 40.0f, attr (pctText, fromTxt));
    addC ("drv_type", "Drive Type", StringArray (kDriveTypeNames, 10), 0);
    addF ("drv_tone", "Drive Tone",   { 0.0f, 100.0f, 1.0f }, 100.0f, attr (pctText, fromTxt));
    addF ("drv_mix",  "Drive Mix",    { 0.0f, 100.0f, 1.0f }, 100.0f, attr (pctText, fromTxt));
    addB ("ch_on", "Chorus On", false);
    addF ("ch_rate",  "Chorus Rate",  skewed (0.05f, 5.0f, 0.01f, 1.0f), 0.8f, attr (lfoText, fromTxt));
    addF ("ch_depth", "Chorus Depth", { 0.0f, 100.0f, 1.0f }, 50.0f, attr (pctText, fromTxt));
    addF ("ch_mix",   "Chorus Mix",   { 0.0f, 100.0f, 1.0f }, 50.0f, attr (pctText, fromTxt));
    addB ("dly_on", "Delay On", false);
    addC ("dly_div",  "Delay Division", StringArray (kDelayDivNames, 10), 5);
    addF ("dly_fb",   "Delay Feedback", { 0.0f, 95.0f, 1.0f }, 35.0f, attr (pctText, fromTxt));
    addF ("dly_tone", "Delay Tone",     { 0.0f, 100.0f, 1.0f }, 60.0f, attr (pctText, fromTxt));
    addF ("dly_mix",  "Delay Mix",      { 0.0f, 100.0f, 1.0f }, 30.0f, attr (pctText, fromTxt));
    addC ("dly_mode", "Delay Mode",     StringArray (kDelayModeNames, 5), 1);
    addF ("dly_duck", "Delay Ducking",  { 0.0f, 100.0f, 1.0f }, 0.0f, attr (pctText, fromTxt));

    addB ("width_on", "Width On", false);
    addF ("width",   "Width",            { 0.0f, 100.0f, 1.0f }, 50.0f, attr (pctText, fromTxt));
    addF ("haas",    "Haas Amount",      { 0.0f, 100.0f, 1.0f }, 0.0f, attr (pctText, fromTxt));
    addF ("haas_ms", "Haas Time",        { 1.0f, 30.0f, 0.1f }, 12.0f, attr (msText, fromTxt));
    addF ("width_lo", "Width Mono Below", skewed (60.0f, 300.0f, 1.0f, 150.0f), 150.0f, attr (hzText, hzFrom));   // 150 = as it always was
    addB ("rv_on", "Reverb On", false);
    addF ("reverb",  "Reverb Mix",       { 0.0f, 100.0f, 1.0f }, 25.0f, attr (pctText, fromTxt));
    addF ("rv_size", "Reverb Size",      { 0.0f, 100.0f, 1.0f }, 50.0f, attr (pctText, fromTxt));
    addF ("rv_damp", "Reverb Damp",      { 0.0f, 100.0f, 1.0f }, 40.0f, attr (pctText, fromTxt));
    addF ("rv_pre",  "Reverb Pre-Delay", { 0.0f, 100.0f, 0.1f }, 10.0f, attr (msText, fromTxt));
    addC ("rv_mode", "Reverb Mode",      StringArray (kVerbModeNames, 5), 1);
    addF ("rv_decay", "Reverb Decay",    skewed (0.2f, 10.0f, 0.01f, 1.5f), 1.2f,
          attr ([] (float v, int) { return String (v, v < 10.0f ? 2 : 1) + " s"; }, fromTxt));
    addF ("rv_lowcut", "Reverb Low Cut", skewed (20.0f, 1000.0f, 1.0f, 200.0f), 120.0f, attr (hzText, hzFrom));
    addF ("rv_duck", "Reverb Ducking",   { 0.0f, 100.0f, 1.0f }, 0.0f, attr (pctText, fromTxt));
    addB ("clip_on", "Brickwall On", false);
    addF ("clip",    "Brickwall",        { 0.0f, 100.0f, 1.0f }, 30.0f, attr (pctText, fromTxt));
    addF ("output",  "Output",           { -24.0f, 24.0f, 0.1f }, 0.0f, attr (dbText, fromTxt));
    addF ("weirdness", "Weirdness", { 0.0f, 100.0f, 1.0f }, 0.0f, attr (pctText, fromTxt));   // NEW DONK: 50 % wider rolls at 100

    // ---- ADV tone shaping
    addF ("m1_soft", "Mod 1 Body Soft",  { 0.0f, 100.0f, 1.0f }, 0.0f, attr (pctText, fromTxt));
    addF ("m2_soft", "Mod 2 Tone Soft",  { 0.0f, 100.0f, 1.0f }, 0.0f, attr (pctText, fromTxt));
    addF ("m3_soft", "Mod 3 Click Soft", { 0.0f, 100.0f, 1.0f }, 0.0f, attr (pctText, fromTxt));
    const StringArray phases { "0", "90", "180", "270" };
    addC ("car_phase", "Base Start Phase",  phases, 0);
    addC ("m1_phase",  "Body Start Phase",  phases, 0);
    addC ("m2_phase",  "Tone Start Phase",  phases, 0);
    addC ("m3_phase",  "Click Start Phase", phases, 0);
    addB ("click_fixed", "Click Fixed Pitch", false);
    addC ("tone_route", "Tone Route", StringArray { "BODY", "BASE", "BODY + BASE" }, 0);
    addB ("tame", "Tame", true);
    // ---- MORE: LFO (tempo-synced, restarts on every note)
    const StringArray divs { "1/1", "1/2", "1/4", "1/8", "1/16", "1/4T", "1/8T", "1/4.", "1/8." };
    addC ("lfo_div",  "LFO Rate",    divs, 2);
    addF ("lfo_tone", "LFO > Tone",   { 0.0f, 100.0f, 1.0f }, 0.0f, attr (pctText, fromTxt));
    addF ("lfo_vib",  "LFO > Pitch",  { 0.0f, 100.0f, 1.0f }, 0.0f, attr (pctText, fromTxt));
    addF ("lfo_cut",  "LFO > Filter", { 0.0f, 100.0f, 1.0f }, 0.0f, attr (pctText, fromTxt));
    // ---- OTT (COMP MODE = OTT)
    addF ("ott_depth", "OTT Depth",    { 0.0f, 100.0f, 1.0f }, 100.0f, attr (pctText, fromTxt));
    addF ("ott_time",  "OTT Time",     { 0.0f, 100.0f, 1.0f }, 40.0f, attr (pctText, fromTxt));
    addF ("ott_up",    "OTT Upward",   { 0.0f, 100.0f, 1.0f }, 60.0f, attr (pctText, fromTxt));
    addF ("ott_down",  "OTT Downward", { 0.0f, 100.0f, 1.0f }, 60.0f, attr (pctText, fromTxt));
    addF ("ott_low",   "OTT Low",      { -12.0f, 12.0f, 0.1f }, 0.0f, attr (dbText, fromTxt));
    addF ("ott_mid",   "OTT Mid",      { -12.0f, 12.0f, 0.1f }, 0.0f, attr (dbText, fromTxt));
    addF ("ott_high",  "OTT High",     { -12.0f, 12.0f, 0.1f }, 0.0f, attr (dbText, fromTxt));
    addF ("ott_out",   "OTT Out",      { -12.0f, 12.0f, 0.1f }, -3.0f, attr (dbText, fromTxt));
    // ---- PHASER
    addB ("ph_on", "Phaser On", false);
    addF ("ph_rate",  "Phaser Rate",     skewed (0.05f, 5.0f, 0.01f, 0.5f), 0.4f, attr (hzRateText, fromTxt));
    addF ("ph_depth", "Phaser Depth",    { 0.0f, 100.0f, 1.0f }, 60.0f, attr (pctText, fromTxt));
    addF ("ph_fb",    "Phaser Feedback", { 0.0f, 100.0f, 1.0f }, 40.0f, attr (pctText, fromTxt));
    addF ("ph_mix",   "Phaser Mix",      { 0.0f, 100.0f, 1.0f }, 50.0f, attr (pctText, fromTxt));
    // ---- FLANGER
    addB ("fl_on", "Flanger On", false);
    addF ("fl_rate",  "Flanger Rate",     skewed (0.05f, 5.0f, 0.01f, 0.5f), 0.25f, attr (hzRateText, fromTxt));
    addF ("fl_depth", "Flanger Depth",    { 0.0f, 100.0f, 1.0f }, 60.0f, attr (pctText, fromTxt));
    addF ("fl_fb",    "Flanger Feedback", { 0.0f, 100.0f, 1.0f }, 50.0f, attr (pctText, fromTxt));
    addF ("fl_mix",   "Flanger Mix",      { 0.0f, 100.0f, 1.0f }, 50.0f, attr (pctText, fromTxt));
    // ---- BITCRUSH
    addB ("bc_on", "Bitcrush On", false);
    addF ("bc_bits", "Bitcrush Bits", { 2.0f, 16.0f, 0.1f }, 8.0f, attr ([] (float v, int) { return String (v, 1) + " bit"; }, fromTxt));
    addF ("bc_rate", "Bitcrush Rate", skewed (500.0f, 48000.0f, 1.0f, 8000.0f), 12000.0f, attr (hzText, hzFrom));
    addF ("bc_mix",  "Bitcrush Mix",  { 0.0f, 100.0f, 1.0f }, 100.0f, attr (pctText, fromTxt));
    // ---- TRANSIENT
    addB ("tr_on", "Transient On", false);
    addF ("tr_attack",  "Transient Attack",  { -100.0f, 100.0f, 1.0f }, 0.0f, attr (bipText, fromTxt));
    addF ("tr_sustain", "Transient Sustain", { -100.0f, 100.0f, 1.0f }, 0.0f, attr (bipText, fromTxt));
    // ---- FREQ SHIFT
    addB ("fs_on", "Freq Shift On", false);
    addC ("fs_mode", "Freq Shift Mode", StringArray { "SHIFT UP", "SHIFT DOWN", "RING" }, 0);
    addF ("fs_hz",  "Freq Shift Hz",  skewed (1.0f, 2000.0f, 0.1f, 100.0f), 50.0f, attr (hzText, hzFrom));
    addF ("fs_mix", "Freq Shift Mix", { 0.0f, 100.0f, 1.0f }, 50.0f, attr (pctText, fromTxt));
    // ---- MORE: NOISE layer
    addF ("noise_level",  "Noise Level",  { 0.0f, 100.0f, 1.0f }, 0.0f, attr (pctText, fromTxt));
    addF ("noise_colour", "Noise Colour", { -100.0f, 100.0f, 1.0f }, 0.0f, attr (bipText, fromTxt));
    addC ("noise_follow", "Noise Follows", StringArray { "BASE", "CLICK" }, 0);
    // ---- MORE: UNISON (a second copy of the whole FM voice, on / off; the low end stays mono)
    addB ("uni_on", "Unison On", false);
    addF ("uni_detune", "Unison Detune", { 0.0f, 100.0f, 1.0f }, 25.0f, attr (pctText, fromTxt));
    addF ("uni_spread", "Unison Spread", { 0.0f, 100.0f, 1.0f }, 60.0f, attr (pctText, fromTxt));

    // ---- 2026-12: more sound shaping. Every default = how the plugin sounded before, so old presets are unchanged
    // (anything a preset doesn't have is filled in with these defaults when it loads, see fillMissingParams).
    {
        StringArray shapeNames { "CLASSIC" };                                  // CLASSIC = the WAVE list as it always was
        for (auto* n : donk::kShapeNames) shapeNames.add (n);
        for (int op = 0; op < donk::kOps; ++op)
        {
            const String p = opPrefix (op), n = opNames[op];
            addC (p + "shape", n + " Shape", shapeNames, 0);
            addF (p + "fold",  n + " Fold", { 0.0f, 100.0f, 1.0f }, 0.0f, attr (pctText, fromTxt));
            addB (p + "fixed", n + " Fixed Hz", false);
            addF (p + "hz",    n + " Fixed Frequency", skewed (10.0f, 5000.0f, 0.1f, 440.0f), 440.0f, attr (hzText, hzFrom));
        }
    }
    addC ("algorithm", "Algorithm", StringArray (donk::kAlgoNames, donk::kNumAlgos), 0);
    addC ("flt_mode", "Filter Mode", StringArray (donk::kFltModeNames, 5), 0);
    addF ("pitch_curve",  "Pitch Env Curve",  { -100.0f, 100.0f, 1.0f }, 0.0f, attr (bipText, fromTxt));
    addF ("pitch_bounce", "Pitch Env Bounce", { 0.0f, 100.0f, 1.0f }, 0.0f, attr (pctText, fromTxt));
    // ROUTING cables (the ALGORITHM editor). 0 = no cables drawn yet: ALGORITHM + TONE / CLICK route decide (older presets)
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "routing", 1 }, "Routing", 0, donk::kRtMax, 0,
                                                     AudioParameterIntAttributes().withAutomatable (false)));
    // where the BODY / TONE / CLICK blocks sit on the ALGORITHM editor's grid (looks only, never the sound).
    // 0 = the automatic layout (the TX81Z card's for ALG 1-8); else kLayoutOn + a 5-bit cell per block (see routing:: in the editor)
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "rt_layout", 1 }, "Routing Layout", 0, (1 << 16) - 1, 0,
                                                     AudioParameterIntAttributes().withAutomatable (false)));
    // ---- COMB (FX)
    addB ("comb_on", "Comb On", false);
    addF ("comb_tune", "Comb Tune",     { -24.0f, 24.0f, 1.0f }, 0.0f, attr ([] (float v, int) { return (v > 0.0f ? "+" : "") + String (roundToInt (v)) + " st"; }, fromTxt));
    addF ("comb_fb",   "Comb Feedback", { 0.0f, 95.0f, 1.0f }, 60.0f, attr (pctText, fromTxt));
    addF ("comb_damp", "Comb Damp",     { 0.0f, 100.0f, 1.0f }, 30.0f, attr (pctText, fromTxt));
    addF ("comb_mix",  "Comb Mix",      { 0.0f, 100.0f, 1.0f }, 40.0f, attr (pctText, fromTxt));
    // ---- SHAPER (FX)
    addB ("shp_on", "Shaper On", false);
    addC ("shp_type",  "Shaper Type",  StringArray { "TUBE", "HARD CLIP", "FOLD", "RECTIFY" }, 0);
    addF ("shp_drive", "Shaper Drive", { 0.0f, 100.0f, 1.0f }, 40.0f, attr (pctText, fromTxt));
    addF ("shp_mix",   "Shaper Mix",   { 0.0f, 100.0f, 1.0f }, 100.0f, attr (pctText, fromTxt));
    return layout;
}

DonkBassProcessor::DonkBassProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undo, "STATE", createLayout())
{
    donk::waveBank();                                       // build the wave tables here, never on the audio thread
    presetFolder();                                         // creates the presets folder on first run
    for (int op = 0; op < donk::kOps; ++op)
    {
        const auto p = opPrefix (op);
        auto& o = ops[op];
        auto get = [&] (const char* id) { return apvts.getRawParameterValue (p + id); };
        o.wave = get ("wave"); o.ratio = get ("ratio"); o.fine = get ("fine"); o.fb = get ("fb");
        o.a = get ("a"); o.d = get ("d"); o.s = get ("s"); o.r = get ("r");
        o.ca = get ("ca"); o.cd = get ("cd"); o.cr = get ("cr");
        o.shape = get ("shape"); o.fold = get ("fold"); o.fixed = get ("fixed"); o.hz = get ("hz");
        dispActive[op].store (false);
        dispStage[op].store (0);
        dispElapsed[op].store (0.0f);
        dispValue[op].store (0.0f);
        dispScale[op].store (1.0f);
    }
    static_assert (kNumP <= 160, "p_ is too small");
    for (int i = 0; i < kNumP; ++i)
    {
        p_[i] = raw (kIds[i]);
        jassert (p_[i] != nullptr);
    }
    apvts.state.setProperty ("octVer", 2, nullptr);
    apvts.state.addListener (this);                        // FX order: property -> audio thread
    syncFxChain();
    syncAutoGain();
    {   // every parameter is at its INIT default here. Makeup: a fixed gain so INIT peaks at -1 dBFS (loud);
        // INIT's loudness is the target every generated donk is matched to.
        float pk = -6.0f;
        refLoudnessDb = measureLoudnessDb (&pk);
        const float makeupDb = juce::jlimit (0.0f, 24.0f, -1.0f - pk);
        makeupGain = juce::Decibels::decibelsToGain (makeupDb);
        makeupDbVal = makeupDb;
    }
    installFactoryPresets (false);                          // first launch: the factory presets into Presets\Factory
    loadFirstFactoryPreset();                               // a fresh instance starts on factory preset 01
}

bool DonkBassProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void DonkBassProcessor::readParams()
{
    donk::Params p;
    donk::FxParams f;
    buildParams (p, f, bpm.load (std::memory_order_relaxed));
    synth.setParams (p);
    fx.setParams (f);
}

void DonkBassProcessor::buildParams (donk::Params& p, donk::FxParams& f, double tempo)
{
    auto v = [this] (int id) { return p_[id]->load(); };
    auto on = [this] (int id) { return p_[id]->load() > 0.5f; };

    // SYNC: envelope times are stored as ms at 120 BPM and played at the host tempo
    const float syncScale = on (pSync) ? (float) (120.0 / juce::jlimit (20.0, 999.0, tempo)) : 1.0f;

    for (int op = 0; op < donk::kOps; ++op)
    {
        const auto& o = ops[op];
        p.wave[op]  = (int) o.wave->load();
        p.ratio[op] = (int) std::lround (o.ratio->load());
        p.fine[op]  = o.fine->load();
        p.fb[op]    = o.fb->load() * 0.01f;
        auto& e = p.env[op];
        e.a  = o.a->load() * 0.001f * syncScale;
        e.d  = o.d->load() * 0.001f * syncScale;
        e.s  = o.s->load() * 0.01f;
        e.r  = o.r->load() * 0.001f * syncScale;
        e.ca = o.ca->load();
        e.cd = o.cd->load();
        e.cr = o.cr->load();
        p.shape[op]   = (int) o.shape->load();
        p.fold[op]    = o.fold->load() * 0.01f;
        p.fixedHz[op] = o.fixed->load() > 0.5f;
        p.hz[op]      = o.hz->load();
        dispScale[op].store (syncScale, std::memory_order_relaxed);
    }
    p.donk  = v (pDonk);
    p.tone  = v (pTone);
    p.click = v (pClick);
    p.clickRoute = (int) v (pClickRoute);
    p.octave     = (int) v (pOctave) - 4;
    p.subMode    = on (pSubOn) ? 1 : 0;                   // SUB = pure sine one octave below BASE
    p.subLevel   = v (pSubLevel) * 0.01f;
    p.velBright  = v (pVelBright) * 0.01f;
    p.keyScale   = v (pKeyScale) * 0.01f;
    p.pitchAmt   = v (pPitchAmt);
    p.pitchTime  = v (pPitchTime) * 0.001f;
    p.glide      = v (pGlide) * 0.001f;
    p.legato     = on (pLegato);
    p.cutoff     = v (pCut);
    p.reso       = v (pRes) * 0.01f;
    p.fltEnv     = v (pFltEnv) * 0.01f;
    p.fltDecay   = v (pFltDec) * 0.001f * syncScale;
    p.soft[1] = v (pSoft1) * 0.01f; p.soft[2] = v (pSoft2) * 0.01f; p.soft[3] = v (pSoft3) * 0.01f;
    p.phase[0] = v (pPh0) * 0.25f; p.phase[1] = v (pPh1) * 0.25f; p.phase[2] = v (pPh2) * 0.25f; p.phase[3] = v (pPh3) * 0.25f;
    p.clickFixed = on (pClickFixed);
    p.toneRoute  = (int) v (pToneRoute);
    p.tame       = on (pTame);
    const float beatHz = (float) (juce::jlimit (20.0, 999.0, tempo) / 60.0);
    p.lfoHz   = beatHz / kLfoDivBeats[juce::jlimit (0, 8, (int) v (pLfoDiv))];
    p.lfoTone = v (pLfoTone) * 0.01f;
    p.lfoVib  = v (pLfoVib) * 0.005f;                       // up to half a semitone
    p.lfoCut  = v (pLfoCut) * 0.03f;                        // up to 3 octaves
    p.noiseLevel  = v (pNoiseLevel) * 0.01f;
    p.noiseColour = v (pNoiseColour) * 0.01f;
    p.noiseFollow = (int) v (pNoiseFollow);
    p.uniVoices   = on (pUniOn) ? 2 : 1;                     // UNISON: 2 voices, on / off
    p.uniDetune   = v (pUniDetune) * 0.01f;
    p.uniSpread   = v (pUniSpread) * 0.01f;
    p.uniBlend    = 1.0f;
    p.algorithm   = (int) v (pAlgorithm);
    p.routing     = juce::jlimit (0, (int) donk::kRtMax, (int) std::lround (v (pRouting)));
    p.fltMode     = (int) v (pFltMode);
    p.pitchCurve  = v (pPitchCurve) * 0.01f;
    p.pitchBounce = v (pPitchBounce) * 0.01f;

    // FX page: every module has ON; off = its amount fades to 0 (no clicks)
    f.eqOn = on (pEqOn); f.lowCut = v (pLowCut); f.lowDb = v (pLowDb); f.midHz = v (pMidHz); f.midDb = v (pMidDb); f.highDb = v (pHighDb);
    f.compOn = on (pCompOn); f.thrDb = v (pThr); f.ratio = v (pRatio); f.atkMs = v (pAtk); f.relMs = v (pRel); f.compMix = v (pCompMix) * 0.01f;
    f.compMode = (int) v (pCompMode); f.fxOn = on (pFxOn);
    f.makeup = makeupGain * autoGainLin.load (std::memory_order_relaxed);   // fixed boost x the level trim (auto on NEW DONK, TRIM bar on ADVANCED)
    f.driveOn = on (pDrvOn); f.drive = v (pDrvAmt) * 0.01f; f.driveType = (int) v (pDrvType);
    f.driveTone = v (pDrvTone) * 0.01f; f.driveMix = v (pDrvMix) * 0.01f;
    f.chorusOn = on (pChOn); f.chRate = v (pChRate); f.chDepth = v (pChDepth) * 0.01f; f.chMix = v (pChMix) * 0.01f;
    f.delayOn = on (pDlyOn);
    // delay time always follows the DAW tempo, in note lengths
    f.dlySec = kDelayDivBeats[juce::jlimit (0, 9, (int) v (pDlyDiv))] * (float) (60.0 / juce::jlimit (20.0, 999.0, tempo));
    f.dlyFb = v (pDlyFb) * 0.01f; f.dlyTone = v (pDlyTone) * 0.01f; f.dlyMix = v (pDlyMix) * 0.01f;
    f.dlyMode = (int) v (pDlyMode); f.dlyDuck = v (pDlyDuck) * 0.01f;
    const bool widthOn = on (pWidthOn);
    f.width   = widthOn ? v (pWidth) * 0.01f : 0.0f;
    f.haasMix = widthOn ? v (pHaas) * 0.01f : 0.0f;
    f.haasMs  = v (pHaasMs);
    f.monoHz  = v (pWidthLo);
    f.reverb  = on (pVerbOn) ? v (pVerb) * 0.01f : 0.0f;
    f.size    = v (pSize) * 0.01f;
    f.damp    = v (pDamp) * 0.01f;
    f.preMs   = v (pPre);
    f.verbMode = (int) v (pVerbMode); f.verbDecay = v (pVerbDecay); f.verbLowCut = v (pVerbLowCut); f.verbDuck = v (pVerbDuck) * 0.01f;
    {
        const auto packed = fxChainPacked.load (std::memory_order_relaxed);
        f.chainLen = (int) ((packed >> 60) & 0xF);
        for (int k = 0; k < f.chainLen; ++k) f.chain[k] = (int) ((packed >> (4 * k)) & 0xF);
    }
    f.ottDepth = v (pOttDepth) * 0.01f; f.ottTime = v (pOttTime) * 0.01f; f.ottUp = v (pOttUp) * 0.01f; f.ottDown = v (pOttDown) * 0.01f;
    f.ottLow = juce::Decibels::decibelsToGain (v (pOttLow)); f.ottMid = juce::Decibels::decibelsToGain (v (pOttMid));
    f.ottHigh = juce::Decibels::decibelsToGain (v (pOttHigh)); f.ottOut = juce::Decibels::decibelsToGain (v (pOttOut));
    f.phOn = on (pPhOn); f.phRate = v (pPhRate); f.phDepth = v (pPhDepth) * 0.01f; f.phFb = v (pPhFb) * 0.009f; f.phMix = v (pPhMix) * 0.01f;
    f.flOn = on (pFlOn); f.flRate = v (pFlRate); f.flDepth = v (pFlDepth) * 0.01f; f.flFb = v (pFlFb) * 0.009f; f.flMix = v (pFlMix) * 0.01f;
    f.bcOn = on (pBcOn); f.bcBits = v (pBcBits); f.bcRate = v (pBcRate); f.bcMix = v (pBcMix) * 0.01f;
    f.trOn = on (pTrOn); f.trAtk = v (pTrAtk) * 0.01f; f.trSus = v (pTrSus) * 0.01f;
    f.fsOn = on (pFsOn); f.fsMode = (int) v (pFsMode); f.fsHz = v (pFsHz); f.fsMix = v (pFsMix) * 0.01f;
    f.combOn = on (pCombOn); f.combTune = v (pCombTune); f.combFb = v (pCombFb) * 0.01f; f.combDamp = v (pCombDamp) * 0.01f;
    f.combMix = v (pCombMix) * 0.01f; f.combHz = combNoteHz.load (std::memory_order_relaxed);
    f.shpOn = on (pShpOn); f.shpType = (int) v (pShpType); f.shpDrive = v (pShpDrive) * 0.01f; f.shpMix = v (pShpMix) * 0.01f;
    f.clip    = on (pClipOn) ? v (pClip) * 0.01f : 0.0f;
    f.outGain = juce::Decibels::decibelsToGain (v (pOut));
}

void DonkBassProcessor::prepareToPlay (double sampleRate, int)
{
    synth.prepare (sampleRate);
    fx.prepare (sampleRate);
    readParams();
    flushLen = juce::jmax (1, (int) (0.005 * sampleRate));   // 5 ms
    flushLeft = -1;
    if (heldPreview >= 0) { previewReq.store (heldPreview); heldPreview = -1; }
    if (snapNext.exchange (false)) { synth.snapNow(); fx.snapNow(); }   // everything was just reset: simply jump
}

void DonkBassProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm())
                bpm.store (*b, std::memory_order_relaxed);
            hostPlaying.store (pos->getIsPlaying(), std::memory_order_relaxed);
        }
    readParams();
    // a new sound from NEW DONK & co: jump, don't glide. While the song plays a note, glide instead (no click).
    // If the last preview / its FX tail still rings: fade everything out over 5 ms, clear, then jump + play the new one
    // (snapping under a ringing reverb / delay made the buffers skip).
    if (snapNext.exchange (false) && (! hostPlaying.load (std::memory_order_relaxed) || synth.isSilent()))
    {
        if (synth.isSilent() && fx.isIdle()) { synth.snapNow(); fx.snapNow(); }
        else if (flushLeft < 0) flushLeft = flushLen;
    }

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0 || buffer.getNumChannels() <= 0) return;   // FL can send empty blocks: keep pad / preview events for the next one
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, numSamples);

    // PLAY pad in the editor
    const int padOff = uiNoteOff.exchange (-1), padOn = uiNoteOn.exchange (-1);
    if (padOn >= 0)  midi.addEvent (juce::MidiMessage::noteOn (1, padOn, (juce::uint8) 100), 0);
    if (padOff >= 0) midi.addEvent (juce::MidiMessage::noteOff (1, padOff), juce::jmin (1, numSamples - 1));
    // NEW DONK preview: C5 for a moment, released here (works even if the editor is closed meanwhile)
    int pv = previewReq.exchange (-1);
    if (pv >= 0 && flushLeft >= 0) { heldPreview = pv; pv = -1; }   // waits until the old tail has faded out
    if (pv >= 0)
    {
        if (previewLeft >= 0) midi.addEvent (juce::MidiMessage::noteOff (1, kPreviewNote), 0);
        midi.addEvent (juce::MidiMessage::noteOn (1, kPreviewNote, (juce::uint8) 100), 0);
        previewLeft = pv;
    }
    if (previewLeft >= 0)
    {
        if (previewLeft < numSamples)
        {
            midi.addEvent (juce::MidiMessage::noteOff (1, kPreviewNote), juce::jmax (pv >= 0 ? 1 : 0, juce::jmin (previewLeft, numSamples - 1)));
            previewLeft = -1;
        }
        else previewLeft -= numSamples;
    }

    const bool wasSilent = synth.isSilent();
    int pos = 0;
    for (const auto meta : midi)                           // sample-accurate: render up to each MIDI event
    {
        const int t = juce::jlimit (0, numSamples, meta.samplePosition);
        if (t > pos) { synth.render (L + pos, R != nullptr ? R + pos : nullptr, t - pos); pos = t; }
        const auto m = meta.getMessage();
        const int notesBefore = synth.newNotes;
        if (m.isNoteOn())                     synth.noteOn (m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff())               synth.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel())            synth.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f);
        else if (m.isAllNotesOff() || m.isAllSoundOff()) synth.allNotesOff();
        if (synth.newNotes != notesBefore)
        {
            fx.noteAt (t);                                     // TRANSIENT restarts with every note, like DRAG.wav
            noteSerial.fetch_add (1, std::memory_order_relaxed);
        }
    }
    if (numSamples > pos) synth.render (L + pos, R != nullptr ? R + pos : nullptr, numSamples - pos);

    const bool hadSound = ! wasSilent || ! synth.isSilent() || ! midi.isEmpty();
    if (! fx.process (L, R, numSamples, hadSound))           // nothing playing and every FX tail is gone: silence
    {
        buffer.clear (0, 0, numSamples);
        if (R != nullptr) buffer.clear (1, 0, numSamples);
    }
    if (flushLeft >= 0)                                       // NEW DONK over a ringing tail: 5 ms fade-out, then a clean slate
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float gf = flushLeft > 0 ? (float) flushLeft / (float) flushLen : 0.0f;
            L[i] *= gf;
            if (R != nullptr) R[i] *= gf;
            if (flushLeft > 0) --flushLeft;
        }
        if (flushLeft == 0)
        {
            synth.killAll();
            synth.snapNow();
            fx.flush();
            previewLeft = -1;
            flushLeft = -1;
            if (heldPreview >= 0) { previewReq.store (heldPreview); heldPreview = -1; }   // the new donk plays next block
        }
    }

    // feeds for the GUI: meter, scope, envelope playheads
    float pkL = 0.0f, pkR = 0.0f;
    int w = scopeWrite.load (std::memory_order_relaxed);
    for (int i = 0; i < numSamples; ++i)
    {
        const float l = L[i], r = R != nullptr ? R[i] : l;
        pkL = juce::jmax (pkL, std::abs (l));
        pkR = juce::jmax (pkR, std::abs (r));
        scope[w].store (0.5f * (l + r), std::memory_order_relaxed);
        w = (w + 1) & (kScopeSize - 1);
    }
    scopeWrite.store (w, std::memory_order_release);
    scopeHz.store (synth.currentHz(), std::memory_order_relaxed);
    if (const float nowHz = synth.currentHz(); nowHz > 0.0f) combNoteHz.store (nowHz, std::memory_order_relaxed);   // COMB tuning
    if (pkL > meterL.load (std::memory_order_relaxed)) meterL.store (pkL, std::memory_order_relaxed);
    if (pkR > meterR.load (std::memory_order_relaxed)) meterR.store (pkR, std::memory_order_relaxed);

    for (int op = 0; op < donk::kOps; ++op)
    {
        const auto d = synth.display (op);
        dispStage[op].store (d.stage, std::memory_order_relaxed);
        dispElapsed[op].store (d.elapsed, std::memory_order_relaxed);
        dispValue[op].store (d.value, std::memory_order_relaxed);
        dispActive[op].store (d.active, std::memory_order_release);
    }
}

//==============================================================================
juce::File DonkBassProcessor::renderFolder()
{
    // Windows: C:\Users\<you>\AppData\Roaming\Donk\Donk Bass\Renders  (the WAVs you drag out of PLAY C5)
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("Donk").getChildFile ("Donk Bass").getChildFile ("Renders");
    if (! dir.isDirectory()) dir.createDirectory();
    return dir;
}

juce::File DonkBassProcessor::renderDonkWav (juce::File dest)
{
    // One donk as a WAV: C5 (velocity 100), exactly one beat at the song tempo, held for the whole beat, the last
    // 10 ms faded out. Same synth + FX + OUTPUT + safety limiter as you hear. Starts at sample 0 (on the grid).
    // 24-bit at the DAW's sample rate; the root note (C5) is written into the file so FL's Sampler knows it.
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    const double tempo = juce::jlimit (20.0, 999.0, bpm.load (std::memory_order_relaxed));
    const int len = juce::jmax (64, (int) std::lround (60.0 / tempo * sr));
    donk::Params p;
    donk::FxParams f;
    buildParams (p, f, tempo);
    // a brand-new synth + FX for every drag (it's rare): nothing left over from the hidden checks, the WAV = what you hear
    auto s = std::make_unique<donk::Synth>();
    auto x = std::make_unique<donk::Fx>();
    s->setParams (p); s->prepare (sr); s->setParams (p);
    x->setParams (f); x->prepare (sr); x->setParams (f);
    juce::AudioBuffer<float> buf (2, len);
    buf.clear();
    s->noteOn (kPreviewNote, 100.0f / 127.0f);
    for (int pos = 0; pos < len; pos += 256)
    {
        const int n = juce::jmin (256, len - pos);
        float* L = buf.getWritePointer (0, pos);
        float* R = buf.getWritePointer (1, pos);
        s->render (L, R, n);
        x->process (L, R, n, true);
    }
    const int fade = juce::jmin (len, (int) (0.010 * sr));                 // cut + short fade: no click at the end
    for (int i = 0; i < fade; ++i)
    {
        const float g = 0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * (float) (i + 1) / (float) fade);
        for (int c = 0; c < 2; ++c) buf.getWritePointer (c)[len - fade + i] *= g;
    }

    if (dest == juce::File())
    {
        auto base = juce::File::createLegalFileName (currentPresetName.isEmpty() ? juce::String ("DONK") : currentPresetName)
                    + " C5 " + juce::String ((int) std::lround (tempo)) + "bpm";
        const auto dir = renderFolder();
        for (int k = 1; k < 10000; ++k)                                       // never overwrite: FL links to the file
        {
            dest = dir.getChildFile (base + " " + juce::String (k).paddedLeft ('0', 3) + ".wav");
            if (! dest.exists()) break;
        }
    }
    dest.deleteFile();
    std::unique_ptr<juce::OutputStream> os (dest.createOutputStream());
    if (os == nullptr) return {};
    const auto opts = juce::AudioFormatWriterOptions{}.withSampleRate (sr).withNumChannels (2).withBitsPerSample (24)
                          .withMetadataValues ({ { "MidiUnityNote", "60" },              // root note C5 (FL numbering)
                                                 { "MidiPitchFraction", "0" },
                                                 { "NumSampleLoops", "0" } });
    juce::WavAudioFormat wav;
    auto w = wav.createWriterFor (os, opts);                                  // takes the stream over on success
    if (w == nullptr) return {};
    w->writeFromAudioSampleBuffer (buf, 0, len);
    w.reset();
    return dest;
}

juce::File DonkBassProcessor::presetFolder()
{
    // Windows: C:\Users\<you>\AppData\Roaming\Donk\Donk Bass\Presets   (macOS: ~/Library/Donk/Donk Bass/Presets)
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("Donk").getChildFile ("Donk Bass").getChildFile ("Presets");
    if (! dir.isDirectory()) dir.createDirectory();
    return dir;
}

juce::Array<juce::File> DonkBassProcessor::presetFiles()
{
    // FACTORY first (in their 01..10 order), then everything else by folder / name
    auto files = presetFolder().findChildFiles (juce::File::findFiles, true, "*.donkbass");
    struct ByPath
    {
        static juce::String key (const juce::File& f) { return (isFactoryFile (f) ? "0" : "1") + f.getFullPathName(); }
        static int compareElements (const juce::File& a, const juce::File& b) { return key (a).compareNatural (key (b)); }
    } sorter;
    files.sort (sorter);
    return files;
}

bool DonkBassProcessor::isFactoryFile (const juce::File& f)
{
    return f.getParentDirectory() == presetFolder().getChildFile ("Factory");
}

juce::String DonkBassProcessor::presetDisplayName (const juce::File& f)
{
    return stripFactoryNumber (f.getFileNameWithoutExtension(), isFactoryFile (f));
}

juce::String DonkBassProcessor::stripFactoryNumber (const juce::String& name, bool factory)
{
    // "01 Rave Donk" -> "Rave Donk": the number only sets the order of the factory presets
    if (factory && name.length() > 3 && juce::CharacterFunctions::isDigit (name[0]) && juce::CharacterFunctions::isDigit (name[1])
        && name[2] == ' ')
        return name.substring (3).trim();
    return name;
}

// ---- factory presets: every Factory/*.donkbass of the project is baked into the plugin (BinaryData)
std::vector<DonkBassProcessor::FactoryPreset> DonkBassProcessor::factoryPresets()
{
    std::vector<FactoryPreset> list;
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const juce::String file (BinaryData::originalFilenames[i]);
        if (! file.endsWithIgnoreCase (".donkbass")) continue;
        int size = 0;
        if (auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
            list.push_back ({ file, data, size });
    }
    std::sort (list.begin(), list.end(), [] (const FactoryPreset& a, const FactoryPreset& b) { return a.fileName.compareNatural (b.fileName) < 0; });
    return list;
}

int DonkBassProcessor::installFactoryPresets (bool restoreAll)
{
    // First launch (and new ones in an update): copy the factory presets into Presets\Factory, once. After that they are
    // normal presets: renamed or deleted ones stay that way. RESTORE copies back the missing ones (never overwrites).
    const auto list = factoryPresets();
    if (list.empty()) return 0;
    const auto dir = presetFolder().getChildFile ("Factory");
    const auto record = presetFolder().getParentDirectory().getChildFile ("factory_installed.txt");
    juce::StringArray installed;
    installed.addLines (record.loadFileAsString());
    int copied = 0;
    for (auto& fp : list)
    {
        if (! restoreAll && installed.contains (fp.fileName)) continue;
        const auto dest = dir.getChildFile (fp.fileName);
        if (! dest.existsAsFile())
        {
            dir.createDirectory();
            if (dest.replaceWithData (fp.data, (size_t) fp.size)) ++copied;
        }
        installed.addIfNotAlreadyThere (fp.fileName);
    }
    record.replaceWithText (installed.joinIntoString ("\n"));
    return copied;
}

void DonkBassProcessor::loadFirstFactoryPreset()
{
    // A fresh instance starts on factory preset 01 (from the copy inside the plugin, so it works even if the file
    // was deleted). A saved project overrides this in setStateInformation.
    const auto list = factoryPresets();
    if (list.empty()) return;
    const auto& fp = list.front();
    if (auto xml = juce::XmlDocument::parse (juce::String::createStringFromData (fp.data, fp.size)))
    {
        const auto file = presetFolder().getChildFile ("Factory").getChildFile (fp.fileName);
        applyPresetXml (*xml, stripFactoryNumber (juce::File (fp.fileName).getFileNameWithoutExtension(), true),
                        file.existsAsFile() ? file : juce::File());
        undo.clearUndoHistory();
    }
}

bool DonkBassProcessor::savePreset (const juce::String& name, bool overwrite)
{
    const auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    auto file = presetFolder().getChildFile (clean + ".donkbass");
    if (file.existsAsFile() && ! overwrite) return false;
    auto state = apvts.copyState();
    for (auto* prop : { "presetFile", "easyStyle", "rollCount", "taste", "uiSerious", "lockFx", "lockAdv", "lockMore", "lockEasy", "uiZoom" })   // project-only: never in a preset
        state.removeProperty (prop, nullptr);
    state.setProperty ("presetName", clean, nullptr);
    if (auto xml = state.createXml())
        if (xml->writeTo (file))
        {
            currentPresetName = clean;
            currentPresetFile = file;
            markPresetClean();
            return true;
        }
    return false;
}

bool DonkBassProcessor::loadPreset (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    return xml != nullptr && applyPresetXml (*xml, presetDisplayName (file), file);
}

bool DonkBassProcessor::applyPresetXml (const juce::XmlElement& xml, const juce::String& name, const juce::File& file)
{
    if (! xml.hasTagName (apvts.state.getType())) return false;
    undo.beginNewTransaction ("Load preset");
    auto tree = fillMissingParams (upgradeState (juce::ValueTree::fromXml (xml)));
    tree.setProperty ("octComp", 0, nullptr);
    for (auto* prop : { "presetFile", "easyStyle", "rollCount", "taste", "uiSerious", "lockFx", "lockAdv", "lockMore", "lockEasy", "uiZoom" })   // older presets may carry these
        tree.removeProperty (prop, nullptr);
    if (apvts.state.hasProperty ("uiZoom")) tree.setProperty ("uiZoom", apvts.state.getProperty ("uiZoom"), nullptr);   // the window keeps its size
    apvts.replaceState (tree);
    currentPresetName = name;
    currentPresetFile = file;
    markPresetClean();
    return true;
}

void DonkBassProcessor::applyPatch (int)
{
    // INIT: every parameter back to its neutral default (plain sine BASE, everything else off, output 0 dB)
    undo.beginNewTransaction ("Reset");
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (rp->getDefaultValue());
            rp->endChangeGesture();
        }
    apvts.state.setProperty ("octComp", 0, &undo);
    setFxChain ({});
    apvts.state.setProperty ("autoGain", 0.0f, &undo);
    currentPresetName = "INIT";
    currentPresetFile = juce::File();
    markPresetClean();
}

juce::ValueTree DonkBassProcessor::fillMissingParams (juce::ValueTree tree) const
{
    // A preset / song from before a parameter existed doesn't mention it. JUCE would then keep whatever value that
    // knob has right now, so the old sound could change. Instead: every missing parameter is added at its default,
    // which is always how the plugin sounded before that parameter was added.
    if (! tree.isValid()) return tree;
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            const auto id = rp->getParameterID();
            if (tree.getChildWithProperty ("id", id).isValid()) continue;
            juce::ValueTree child ("PARAM");
            child.setProperty ("id", id, nullptr);
            child.setProperty ("value", rp->convertFrom0to1 (rp->getDefaultValue()), nullptr);
            tree.appendChild (child, nullptr);
        }
    return tree;
}

juce::ValueTree DonkBassProcessor::upgradeState (juce::ValueTree tree)
{
    // OCTAVE used to be -2..+2 (index 2 = 0); now -4..+2 (index 4 = 0). Old songs / presets: shift the index by 2.
    if (! tree.hasProperty ("octVer"))
    {
        for (auto child : tree)
            if (child.getProperty ("id").toString() == "octave")
                child.setProperty ("value", (float) child.getProperty ("value", 2.0f) + 2.0f, nullptr);
        tree.setProperty ("octVer", 2, nullptr);
    }
    return tree;
}

float DonkBassProcessor::measureLoudnessDb (float* peakDbOut)
{
    // Plays C5 (velocity 100) through a private copy of the synth + FX, faster than real time and silently, and
    // returns its loudness: K-weighted (ITU BS.1770 filters at 48 kHz), loudest 150 ms window, OUTPUT ignored.
    constexpr double kSr = 48000.0;
    constexpr int kBlock = 256, kPre = 10 * kBlock, kHold = 75 * kBlock, kTotal = 170 * kBlock;
    donk::Params p;
    donk::FxParams f;
    buildParams (p, f, bpm.load (std::memory_order_relaxed));
    f.outGain = 1.0f;
    f.makeup = 1.0f;
    f.limiter = false;
    // a fresh offline synth + FX for every measurement: no LFO / modulation state carried over, so the same sound
    // always measures the same (the old reuse could differ by ~3 dB). Message thread only; freed again after 5 s.
    offSynth.reset(); offFx.reset();
    auto* s = &offlineSynth();
    auto* x = &offlineFx();
    s->setParams (p); s->prepare (kSr); s->setParams (p);
    x->setParams (f); x->prepare (kSr); x->setParams (f);
    x->flush();                                                   // reused: no leftover tails, chain switched at once
    auto& L = offL;
    auto& R = offR;
    L.assign ((size_t) kTotal, 0.0f);
    R.assign ((size_t) kTotal, 0.0f);
    for (int pos = 0; pos < kTotal; pos += kBlock)
    {
        if (pos == kPre)         s->noteOn (kPreviewNote, 100.0f / 127.0f);
        if (pos == kPre + kHold) s->noteOff (kPreviewNote);
        s->render (L.data() + pos, R.data() + pos, kBlock);
        x->process (L.data() + pos, R.data() + pos, kBlock, true);
    }
    if (peakDbOut != nullptr)
    {
        float pk = 1.0e-9f;
        for (int i = 0; i < kTotal; ++i) pk = std::max ({ pk, std::abs (L[(size_t) i]), std::abs (R[(size_t) i]) });
        *peakDbOut = 20.0f * std::log10 (pk);
    }
    // K-weighting: high shelf + high pass (BS.1770 coefficients for 48 kHz)
    struct BQ { double b0, b1, b2, a1, a2, z1 = 0, z2 = 0;
                double run (double in) { const double o = b0 * in + z1; z1 = b1 * in - a1 * o + z2; z2 = b2 * in - a2 * o; return o; } };
    BQ shelf[2], hp[2];
    for (int c = 0; c < 2; ++c)
    {
        shelf[c] = { 1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585 };
        hp[c]    = { 1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621 };
    }
    std::vector<double> e ((size_t) kTotal, 0.0);
    for (int i = 0; i < kTotal; ++i)
    {
        const double l = hp[0].run (shelf[0].run (L[(size_t) i])), r = hp[1].run (shelf[1].run (R[(size_t) i]));
        e[(size_t) i] = l * l + r * r;
    }
    constexpr int kWin = 7200, kHop = 480;                    // 150 ms window, 10 ms hop
    double sum = 0.0, best = 0.0;
    for (int i = kPre; i < kTotal; ++i)
    {
        sum += e[(size_t) i];
        if (i - kPre >= kWin) sum -= e[(size_t) (i - kWin)];
        if ((i - kPre) % kHop == 0) best = std::max (best, sum / (double) kWin);
    }
    return best > 1.0e-12 ? (float) (-0.691 + 10.0 * std::log10 (best)) : -120.0f;
}

//==============================================================================
// NEW DONK / MORPH / history

void DonkBassProcessor::setP (const juce::String& id, float value)
{
    // locked pages during NEW DONK / MORPH: never touched at all (so nothing to undo or put back)
    if (! lockedIds.empty() && std::find (lockedIds.begin(), lockedIds.end(), id) != lockedIds.end()) return;
    if (! std::isfinite (value)) { jassertfalse; return; }                // never let a NaN / inf into a parameter
    if (auto* prm = apvts.getParameter (id))
    {
        const float v = prm->convertTo0to1 (value);
        if (std::abs (v - prm->getValue()) < 1.0e-6f) return;           // unchanged: no undo step, no host message
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (v);
        prm->endChangeGesture();
    }
}

float DonkBassProcessor::getP (const juce::String& id) const
{
    return apvts.getRawParameterValue (id)->load();
}

float DonkBassProcessor::detectPitchHz (float& clarity)
{
    // C5 through a private copy of the synth only (SUB off, no FX), silently. YIN pitch detection on a window
    // after the pitch envelope has settled. clarity: 1 = perfectly clear pitch, 0 = none.
    constexpr double kSr = 48000.0;
    constexpr int kBlock = 256, kPre = 2 * kBlock, kLen = kPre + 80 * kBlock;
    donk::Params p;
    donk::FxParams f;
    buildParams (p, f, bpm.load (std::memory_order_relaxed));
    offSynth.reset();                                             // fresh: the same sound always measures the same
    p.subMode = 0;
    auto* s = &offlineSynth();
    s->setParams (p); s->prepare (kSr); s->setParams (p);
    auto& L = offL;
    auto& R = offR;
    L.assign ((size_t) kLen, 0.0f);
    R.assign ((size_t) kLen, 0.0f);
    for (int pos = 0; pos < kLen; pos += kBlock)
    {
        if (pos == kPre) s->noteOn (kPreviewNote, 100.0f / 127.0f);
        s->render (L.data() + pos, R.data() + pos, kBlock);
    }
    constexpr int W = 1024, tauMin = 32, tauMax = 1600;          // 30 Hz .. 1.5 kHz
    const float settle = juce::jlimit (0.03f, 0.15f, p.pitchAmt != 0.0f ? p.pitchTime * 2.5f : 0.03f);
    const int start = juce::jmin (kPre + (int) (settle * (float) kSr), kLen - W - tauMax - 1);
    double energy = 0.0;
    for (int j = 0; j < W; ++j) energy += (double) L[(size_t) (start + j)] * L[(size_t) (start + j)];
    clarity = 0.0f;
    if (energy < 1.0e-9) return 0.0f;
    auto& dn = offDn;
    dn.assign ((size_t) tauMax + 2, 1.0f);
    double running = 0.0;
    for (int tau = 1; tau <= tauMax + 1; ++tau)
    {
        double d = 0.0;
        for (int j = 0; j < W; ++j)
        {
            const double x = (double) L[(size_t) (start + j)] - (double) L[(size_t) (start + j + tau)];
            d += x * x;
        }
        running += d;
        dn[(size_t) tau] = running > 0.0 ? (float) (d * (double) tau / running) : 1.0f;
    }
    int best = -1;
    for (int tau = tauMin; tau <= tauMax; ++tau)                   // first dip under the threshold
        if (dn[(size_t) tau] < 0.2f)
        {
            while (tau + 1 <= tauMax && dn[(size_t) tau + 1] < dn[(size_t) tau]) ++tau;
            best = tau;
            break;
        }
    if (best < 0)                                                 // none: the deepest dip
    {
        best = tauMin;
        for (int tau = tauMin; tau <= tauMax; ++tau) if (dn[(size_t) tau] < dn[(size_t) best]) best = tau;
    }
    const float a = dn[(size_t) best - 1], b = dn[(size_t) best], c = dn[(size_t) best + 1];
    const float den = a - 2.0f * b + c;
    const float t = (float) best + (std::abs (den) > 1.0e-9f ? 0.5f * (a - c) / den : 0.0f);
    clarity = juce::jlimit (0.0f, 1.0f, 1.0f - b);
    return (float) kSr / t;
}

bool DonkBassProcessor::isMetalNow() const
{
    const float base = donk::kRatios[juce::jlimit (0, donk::kNumRatios - 1, (int) getP ("car_ratio"))];
    const float body = donk::kRatios[juce::jlimit (0, donk::kNumRatios - 1, (int) getP ("m1_ratio"))];
    const float r = body / base;
    return std::abs (r - std::round (r)) > 0.05f;
}

void DonkBassProcessor::rollAdv (int style, int userIdx)
{
    // ADV section: waves, ratios (+ OCTAVE compensation), feedback, envelope shapes (not BASE / BODY decay: those
    // are LENGTH / DECAY on EASY), click route.
    //   CLASSIC: 81FM waves only (W1-W8), click = high sine + feedback (as on classic FM racks).
    //   MODERN : every wave; vowel / PD / metallic bodies for future-house talk, long TONE sweeps.
    //   HEAVY  : strange heavy waves (FOLD, LOG SAW, SOFT SQUARE, PD PULSE, 4-BIT, SAW / SQUARE, peaky W-waves), more feedback.
    for (int op = 0; op < donk::kOps; ++op)                           // always: plucky, in tune
    {
        const auto pf = opPrefix (op);
        setP (pf + "a", 0.0f);
        setP (pf + "ca", 0.0f);
        setP (pf + "cr", 0.0f);
        setP (pf + "fine", 0.0f);
    }
    setP ("m2_s", 0.0f);
    setP ("m3_s", 0.0f);
    // ADV tone shaping: CLASSIC stays 81FM-pure; MODERN / HEAVY sometimes round a wave, change the attack phase,
    // fix the click pitch or route TONE into BASE. (TAME + the cables are rolled below.)
    for (auto* id : { "m1_soft", "m2_soft", "m3_soft", "car_phase", "m1_phase", "m2_phase", "m3_phase", "click_fixed", "tone_route" })
        setP (id, 0.0f);
    if (style != 0)
    {
        if (ch (0.35f)) setP ("m1_soft", rr (10.0f, 45.0f));
        if (ch (0.3f))  setP ("m2_soft", rr (10.0f, 50.0f));
        if (ch (0.3f))  setP ("m1_phase", pk ({ 1, 2, 3 }));
        if (ch (style == 1 ? 0.6f : 0.4f)) setP ("click_fixed", 1.0f);
        if (style == 1 && ch (0.25f)) setP ("tone_route", pk ({ 1, 2 }));
    }
    // 2026-12 shaping, by style: CLASSIC stays closest to the classic donk (81FM, sometimes a card ALGORITHM),
    // MODERN talks (SINC / BUZZ / SHARK FIN shapes, a fixed high click, its own cables), HEAVY folds, stacks and
    // patches cables upwards. BODY always reaches BASE (the pitch check + the DONK knob need it).
    setP ("algorithm", 0.0f);
    setP ("routing", (float) rollRouting (style));
    setP ("rt_layout", 0.0f);                                         // the blocks: the card / tidy layout for that routing
    setP ("tame", 1.0f);
    if ((style == 2 && ch (0.25f)) || (style == 1 && ch (0.08f))) setP ("tame", 0.0f);   // untamed: harsher, louder edges
    for (int op = 0; op < donk::kOps; ++op)
    {
        const auto pf = opPrefix (op);
        setP (pf + "shape", 0.0f); setP (pf + "fold", 0.0f); setP (pf + "fixed", 0.0f); setP (pf + "hz", 440.0f);
    }
    if (style == 0)
    {
        if (ch (0.06f)) setP ("m1_fold", rr (5.0f, 20.0f));
    }
    else if (style == 1)
    {
        if (ch (0.1f))  setP ("m3_shape", pk ({ 4, 5 }));                // (BODY / TONE shapes: in their wave picks below)
        if (ch (0.2f))  { setP ("m3_fixed", 1.0f); setP ("m3_hz", rr (1800.0f, 4200.0f)); }
        if (ch (0.12f)) setP ("m2_fold", rr (10.0f, 35.0f));
    }
    else
    {
        if (ch (0.45f)) setP ("m1_fold", rr (10.0f, 45.0f));
        if (ch (0.25f)) setP ("car_fold", rr (5.0f, 25.0f));
        if (ch (0.12f)) { setP ("m3_fixed", 1.0f); setP ("m3_hz", rr (900.0f, 3200.0f)); }
    }

    struct Pair { float base, body; };
    static const Pair harmC[] = { { 0.5f, 1.0f }, { 0.5f, 1.0f }, { 0.5f, 1.0f }, { 0.5f, 1.0f }, { 0.5f, 2.0f }, { 0.5f, 2.0f }, { 0.5f, 0.5f }, { 1.0f, 3.0f } };
    static const Pair harmM[] = { { 0.5f, 1.0f }, { 0.5f, 2.0f }, { 0.5f, 3.0f }, { 0.5f, 4.0f }, { 1.0f, 3.0f }, { 1.0f, 5.0f }, { 0.5f, 0.5f } };
    static const Pair harmH[] = { { 0.5f, 1.0f }, { 0.5f, 1.0f }, { 0.5f, 0.5f }, { 0.5f, 0.5f }, { 0.5f, 2.0f }, { 1.0f, 3.0f },
                                  { 0.5f, 5.0f }, { 0.5f, 6.0f }, { 1.0f, 7.0f } };
    static const Pair metal[] = { { 0.5f, 1.41f }, { 1.0f, 1.73f }, { 1.0f, 1.41f }, { 1.0f, 1.57f }, { 2.0f, 2.82f }, { 2.0f, 6.28f },
                                  { 0.5f, 1.73f }, { 0.5f, 2.82f } };
    const float metalChance = style == 0 ? 0.0f : (style == 1 ? 0.2f : 0.3f);
    const bool isMetal = ch (metalChance);
    Pair pr;
    if (isMetal)         pr = metal[rng.nextInt ((int) std::size (metal))];
    else if (style == 0) pr = harmC[rng.nextInt ((int) std::size (harmC))];
    else if (style == 1) pr = harmM[rng.nextInt ((int) std::size (harmM))];
    else                 pr = harmH[rng.nextInt ((int) std::size (harmH))];
    const float mult = pr.base / 0.5f;
    const int shift = pr.base > 1.5f ? -2 : (pr.base > 0.75f ? -1 : 0);
    setP ("car_ratio", ratioIndex (pr.base));
    setP ("m1_ratio",  ratioIndex (pr.body));
    if (weird > 0.0f && ch (0.35f * weird))                               // WEIRDNESS: any BODY ratio up to 8 (the pitch check
        setP ("m1_ratio", (float) rng.nextInt ((int) ratioIndex (8.0f) + 1));   // still keeps it in tune or rolls again)
    {
        const int target = juce::jlimit (0, 6, userIdx + shift);
        setP ("octave", (float) target);
        apvts.state.setProperty ("octComp", target - userIdx, &undo);
    }
    auto scaled = [&] (std::initializer_list<float> eff, bool exact)   // TONE / CLICK ratios scale with BASE
    {
        for (int t = 0; t < 12; ++t)
        {
            const float want = juce::jmin (donk::kRatios[donk::kNumRatios - 1], *(eff.begin() + rng.nextInt ((int) eff.size())) * mult);
            const float idx = ratioIndex (want);
            if (! exact || std::abs (donk::kRatios[(int) idx] - want) < 0.011f) return idx;
        }
        return ratioIndex (pr.base);
    };

    // wave indices: 0-7 81FM, 8 HOLLOW, 9 WOOD, 10 TRI, 11 SAW, 12 SQUARE, 13 PULSE, 14 NOISE, 15 CHIP QUARTER, 16 CHIP LOG SAW,
    // 17 PD SAW, 18 PD RESO, 19 PD PULSE, 20 SINE+OCT, 21 SINE+5TH, 22 ORGAN, 23 SOFT SQUARE, 24 FOLD, 25 VOX AH, 26 VOX OO,
    // 27 8-BIT, 28 4-BIT, 29 METAL NOISE
    if (style == 0)                                                       // ---------------- CLASSIC (81FM only)
    {
        setP ("car_wave", ch (0.6f) ? 0.0f : 1.0f);
        pickWave (1, { 0, 1, 2, 3, 4, 5, 6, 7 }, {});                     // 81FM only, each equally likely
        pickWave (2, { 0, 1, 2 }, {});
        setP ("m3_wave",  0.0f);
        setP ("car_fb",   0.0f);
        setP ("m1_fb",    ch (0.7f) ? 0.0f : rr (5.0f, 20.0f));
        setP ("m2_fb",    0.0f);
        setP ("m3_fb",    ch (0.4f) ? rr (40.0f, 75.0f) : rr (0.0f, 30.0f));  // high feedback = the classic noise click
        setP ("m2_ratio", scaled ({ 1.0f, 1.0f, 2.0f }, true));
        setP ("m3_ratio", scaled ({ 7.0f, 12.56f, 14.0f }, false));
        setP ("click_route", pk ({ 0, 1 }));
        setP ("car_cd", rr (0.4f, 0.9f));  setP ("car_s", 0.0f);  setP ("car_r", rr (15.0f, 40.0f));
        setP ("m1_cd", rr (-0.2f, 0.3f));  setP ("m1_s", 0.0f);   setP ("m1_r", rr (20.0f, 50.0f));
        setP ("m2_d", rr (30.0f, 120.0f));  setP ("m2_r", 20.0f);
        setP ("m3_d", rr (8.0f, 25.0f));    setP ("m3_r", 10.0f);
    }
    else if (style == 1)                                                  // ---------------- MODERN (future house)
    {
        setP ("car_wave",  pk ({ 0, 0, 1, 10, 20 }));
        pickWave (1, { 25, 26, 18, 8, 13, 17, 19, 20, 21, 22, 1, 9, 10, 12 }, { 4, 6, 7, 9, 10, 11, 12, 13, 14 });
        pickWave (2, { 0, 1, 8, 10, 12, 20, 21, 22, 17, 25 }, { 1, 4, 8, 9, 10, 11, 12, 13, 14 });
        setP ("m3_wave",   0.0f);                                         // click: a sine with feedback = a clean snap
        setP ("car_fb",    ch (0.75f) ? 0.0f : rr (5.0f, 20.0f));
        setP ("m1_fb",     ch (0.5f) ? 0.0f : rr (5.0f, 35.0f));
        setP ("m2_fb",     ch (0.6f) ? 0.0f : rr (5.0f, 30.0f));
        setP ("m3_fb",     rr (15.0f, 50.0f));
        setP ("m2_ratio",  scaled ({ 1.0f, 2.0f, 3.0f, 4.0f, 5.0f }, true));
        setP ("m3_ratio",  scaled ({ 5.19f, 7.0f, 7.07f, 9.42f, 12.56f, 14.0f }, false));
        setP ("click_route", pk ({ 0, 0, 1 }));                           // to BOTH or BASE: where it's heard
        const bool held = ch (0.3f);
        setP ("car_cd", rr (-0.2f, 0.8f));
        setP ("car_s", held ? rr (40.0f, 70.0f) : 0.0f);  setP ("car_r", held ? rr (40.0f, 120.0f) : rr (20.0f, 60.0f));
        setP ("m1_cd", rr (-0.3f, 0.4f));
        setP ("m1_s", ch (0.25f) ? rr (30.0f, 55.0f) : 0.0f);  setP ("m1_r", rr (25.0f, 90.0f));
        setP ("m2_d", rr (150.0f, 450.0f));  setP ("m2_cd", rr (-0.3f, 0.3f));  setP ("m2_r", rr (30.0f, 80.0f));   // long TONE sweep
        setP ("m3_d", rr (5.0f, 35.0f));  setP ("m3_r", rr (5.0f, 20.0f));
    }
    else                                                                  // ---------------- HEAVY (strange + distorted)
    {
        setP ("car_wave",  pk ({ 0, 0, 1, 2, 23 }));
        pickWave (1, { 24, 16, 23, 19, 11, 12, 28, 3, 5, 13 }, { 2, 3, 8, 9, 10, 11, 12, 13, 14 });
        pickWave (2, { 11, 12, 16, 24, 1, 23 }, { 2, 6, 7, 8, 9, 10, 11, 12, 13, 14 });
        setP ("m3_wave",   pk ({ 0, 14, 29 }));
        setP ("car_fb",    ch (0.5f) ? 0.0f : rr (5.0f, 30.0f));
        setP ("m1_fb",     rr (30.0f, 75.0f));
        setP ("m2_fb",     rr (0.0f, 50.0f));
        setP ("m3_fb",     rr (20.0f, 85.0f));
        setP ("m2_ratio",  scaled ({ 0.5f, 1.0f, 2.0f, 3.0f }, ! isMetal));
        setP ("m3_ratio",  scaled ({ 7.0f, 12.56f, 14.0f }, false));
        setP ("click_route", ch (0.7f) ? 0.0f : (float) rng.nextInt (4));
        const bool held = ch (0.4f);
        setP ("car_cd", rr (0.3f, 0.8f));
        setP ("car_s", held ? rr (50.0f, 75.0f) : 0.0f);  setP ("car_r", held ? rr (40.0f, 100.0f) : rr (20.0f, 50.0f));
        setP ("m1_cd", rr (-0.2f, 0.4f));
        setP ("m1_s", ch (0.35f) ? rr (30.0f, 60.0f) : 0.0f);  setP ("m1_r", rr (30.0f, 90.0f));
        setP ("m2_d", rr (60.0f, 300.0f));  setP ("m2_r", 40.0f);
        setP ("m3_d", rr (8.0f, 30.0f));    setP ("m3_r", 10.0f);
        if (ch (0.4f)) setP ("m3_fine", rr (-50.0f, 50.0f));
    }
}

int DonkBassProcessor::rollRouting (int style)
{
    // NEW DONK's ROUTING: 0 = the classic stack (ALGORITHM 0 + the rolled CLICK / TONE routes), else cables.
    // CLASSIC: sometimes TX81Z ALG 1-3. MODERN / HEAVY: card algorithms or their own cables, HEAVY also upwards
    // (BODY > TONE, BODY > CLICK, TONE > CLICK). Never a loop; BODY always into BASE.
    if (weird > 0.0f && style < 2 && ch (0.5f * weird)) style = 2;        // WEIRDNESS: HEAVY's wilder cables (upwards too)
    const float cables = style == 0 ? 0.25f : (style == 1 ? 0.5f : 0.6f);
    if (! ch (cables)) return 0;
    if (style == 0 || ch (0.45f))
    {
        const int alg = style == 0 ? (int) pk ({ 0, 1, 2 }) : (int) pk ({ 0, 1, 2, 3, 4 });   // ALG 1-5 keep BODY > BASE
        return donk::kTxAlg[alg];
    }
    int m = donk::kRtOn | donk::kRtBodyBase;
    struct Cand { int src, dst; float p; };
    const float up = style == 2 ? 0.3f : 0.15f;
    const Cand cand[] = { { 3, 1, 0.55f }, { 3, 0, 0.45f }, { 3, 2, 0.3f }, { 2, 1, 0.6f }, { 2, 0, 0.35f },
                          { 1, 2, up }, { 1, 3, up * 0.7f }, { 2, 3, up },
                          { 2, 4, style == 1 ? 0.08f : 0.04f } };
    constexpr int nCand = 9;
    static_assert (sizeof (cand) / sizeof (cand[0]) == nCand);
    int order[nCand];
    for (int i = 0; i < nCand; ++i) order[i] = i;
    for (int i = nCand - 1; i > 0; --i) std::swap (order[i], order[rng.nextInt (i + 1)]);
    for (int i : order)
    {
        const auto& c = cand[i];
        if (ch (c.p) && donk::rtCanAdd (m, c.src, c.dst)) m |= donk::rtBit (c.src, c.dst);
    }
    for (int o = 2; o <= 3; ++o)                                         // TONE and CLICK always hit something
    {
        bool any = false;
        for (int t = 0; t <= 4; ++t) if (t != o && (m & donk::rtBit (o, t))) any = true;
        if (! any) m |= donk::rtBit (o, rtCanAdd1 (m, o));
    }
    return m;
}

int DonkBassProcessor::rtCanAdd1 (int m, int o)
{
    // a target for op o that makes no loop: BODY if possible, else BASE
    return donk::rtCanAdd (m, o, 1) ? 1 : 0;
}

void DonkBassProcessor::rollEasyMore (int style)
{
    // EASY knobs (DONK, TONE, CLICK, DECAY, LENGTH, BOING) + MORE (pitch time, filter). Always rolled by NEW DONK.
    const bool metalNow = isMetalNow();
    bool fltBp = false;
    for (auto* id : { "lfo_tone", "lfo_vib", "lfo_cut", "noise_level", "noise_colour", "noise_follow" }) setP (id, 0.0f);
    // UNISON (= WIDE on EASY): as often as GRIT is non-zero in that style. CLASSIC never (a mono 81FM donk),
    // MODERN ~60 % (BODY feedback or DRIVE), HEAVY always (DRIVE is always on there). Width: a random WIDE value.
    setP ("uni_on", 0.0f); setP ("uni_detune", 25.0f); setP ("uni_spread", 60.0f);
    if ((style == 1 && ch (0.6f)) || style == 2)
    {
        const float w = std::pow (rr (0.3f, 1.0f), 1.5f);                // a WIDE knob value (30-100 %), same curve as the knob
        setP ("uni_on", 1.0f);
        setP ("uni_detune", 50.0f * w);
        setP ("uni_spread", 85.0f * w);
    }
    // NOISE, subtle: MODERN sometimes a crisp burst on the attack, HEAVY sometimes a burst or a little grit
    if (style == 1 && ch (0.25f))
    {
        setP ("noise_follow", 1.0f); setP ("noise_colour", rr (30.0f, 80.0f)); setP ("noise_level", rr (15.0f, 35.0f));
    }
    else if (style == 2 && ch (0.35f))
    {
        const bool burst = ch (0.7f);
        setP ("noise_follow", burst ? 1.0f : 0.0f);
        setP ("noise_colour", rr (-20.0f, 70.0f));
        setP ("noise_level", burst ? rr (15.0f, 35.0f) : rr (8.0f, 18.0f));
    }
    setP ("glide", 0.0f);
    setP ("flt_cut", 20000.0f);
    setP ("flt_env", 0.0f);
    setP ("flt_res", 0.0f);                                               // no leftover resonance from the last sweep
    if (style == 0)
    {
        setP ("donk",  rr (74.0f, 86.0f));
        setP ("tone",  ch (0.5f) ? rr (0.0f, 10.0f) : rr (15.0f, 35.0f));
        setP ("click", rr (45.0f, 70.0f));                                // always a classic FM click
        setP ("car_d", rr (100.0f, 300.0f));
        setP ("m1_d",  rr (70.0f, 220.0f));
        setP ("pitch_amt", ch (0.85f) ? 0.0f : rr (2.0f, 5.0f));
        setP ("pitch_time", rr (20.0f, 60.0f));
    }
    else if (style == 1)
    {
        setP ("donk",  rr (66.0f, metalNow ? 76.0f : 86.0f));            // metallic at a modest level: an edge, not a bell
        setP ("tone",  rr (45.0f, 75.0f));
        setP ("click", rr (55.0f, 80.0f));                                // always a click: the attack
        setP ("car_d", rr (150.0f, 500.0f));
        setP ("m1_d",  rr (80.0f, 350.0f));
        setP ("pitch_amt", ch (0.3f) ? 0.0f : rr (5.0f, 12.0f));          // the future-house drop
        setP ("pitch_time", rr (30.0f, 90.0f));
        const bool sweep = ch (0.5f);
        if (sweep)                                                        // filter sweep: each note opens and closes
        {
            setP ("flt_cut", rr (2000.0f, 6000.0f));                     // high enough that the click survives
            setP ("flt_res", rr (10.0f, 45.0f));
            setP ("flt_env", rr (40.0f, 80.0f));
            setP ("flt_dec", rr (120.0f, 400.0f));
            if (ch (0.15f)) { fltBp = true; setP ("flt_cut", rr (250.0f, 700.0f)); setP ("flt_res", rr (20.0f, 50.0f)); }   // BAND-PASS sweep low down: honky talk
        }
        if (ch (0.7f))                                                    // movement: a tempo-synced LFO on TONE (+ filter)
        {
            setP ("lfo_div",  pk ({ 1, 2, 3, 5, 7 }));
            setP ("lfo_tone", rr (20.0f, 60.0f));
            setP ("lfo_vib",  ch (0.4f) ? rr (5.0f, 20.0f) : 0.0f);
            if (sweep && ch (0.5f)) setP ("lfo_cut", rr (15.0f, 40.0f));
        }
    }
    else
    {
        setP ("donk",  rr (metalNow ? 74.0f : 82.0f, metalNow ? 88.0f : 96.0f));
        setP ("tone",  rr (25.0f, 75.0f));
        setP ("click", rr (60.0f, 90.0f));                                // always a hard click
        setP ("car_d", rr (180.0f, 600.0f));
        setP ("m1_d",  rr (100.0f, 400.0f));
        setP ("pitch_amt", ch (0.5f) ? 0.0f : (ch (0.8f) ? rr (3.0f, 14.0f) : rr (-8.0f, -3.0f)));
        setP ("pitch_time", rr (20.0f, 120.0f));
    }
    // 2026-12: FILTER MODE + the BOING curve, sparingly. MODERN sometimes talks (VOWEL), any style may bend the drop.
    setP ("flt_mode", 0.0f); setP ("pitch_curve", 0.0f); setP ("pitch_bounce", 0.0f);
    if (fltBp) setP ("flt_mode", 2.0f);
    if (style == 1 && ch (0.2f))
    {
        setP ("flt_mode", 4.0f);                                        // VOWEL: CUTOFF = which vowel, the filter env sweeps it
        setP ("flt_cut", rr (250.0f, 1500.0f)); setP ("flt_res", rr (30.0f, 70.0f));
        setP ("flt_env", rr (20.0f, 60.0f));    setP ("flt_dec", rr (80.0f, 300.0f));
    }
    if (style != 0 && getP ("pitch_amt") != 0.0f)
    {
        if (ch (0.35f)) setP ("pitch_curve", rr (-60.0f, 60.0f));
        if (ch (0.25f)) setP ("pitch_bounce", rr (20.0f, 70.0f));
    }
}

void DonkBassProcessor::rollFx (int style)
{
    // FX fitted to the style; the chain is then built from what got switched on (chainFromGenerated).
    for (int m = 0; m < kNumFx; ++m) resetFxModule (m);                  // every module starts from its defaults
    auto on = [this] (const char* id) { setP (id, 1.0f); };
    if (style == 0)                                                       // CLASSIC: nearly dry
    {
        if (ch (0.3f))  { on ("eq_on"); setP ("eq_lowcut", rr (20.0f, 40.0f)); setP ("eq_low", rr (0.0f, 2.0f));
                          setP ("eq_midhz", rr (600.0f, 1500.0f)); setP ("eq_mid", rr (-2.0f, 2.0f)); setP ("eq_high", rr (-3.0f, 0.0f)); }
        if (ch (0.25f)) { on ("comp_on"); setP ("comp_thr", rr (-18.0f, -10.0f)); setP ("comp_ratio", rr (2.0f, 3.0f));
                          setP ("comp_atk", rr (10.0f, 25.0f)); setP ("comp_rel", rr (100.0f, 200.0f)); setP ("comp_mix", rr (60.0f, 100.0f)); }
        if (ch (0.15f)) { on ("rv_on"); setP ("rv_mode", ch (0.3f) ? 3.0f : 0.0f); setP ("reverb", rr (8.0f, 15.0f)); setP ("rv_size", rr (20.0f, 45.0f));
                          setP ("rv_decay", rr (0.3f, 0.7f)); setP ("rv_damp", rr (50.0f, 70.0f)); setP ("rv_pre", rr (5.0f, 15.0f));
                          setP ("rv_lowcut", rr (150.0f, 300.0f)); }
        if (ch (0.1f))  { on ("clip_on"); setP ("clip", rr (5.0f, 20.0f)); }
        rollExtraFx (0.08f);
        rollNewFx (style);
        chainFromGenerated (ch (0.15f));
    }
    else if (style == 1)                                                  // MODERN: lush chorus, OTT, width, space
    {
        if (ch (0.85f)) { on ("ch_on"); setP ("ch_rate", rr (0.3f, 1.5f)); setP ("ch_depth", rr (50.0f, 85.0f)); setP ("ch_mix", rr (40.0f, 65.0f)); }
        if (ch (0.7f))  { on ("comp_on"); setP ("comp_mode", 1.0f); setP ("ott_depth", rr (35.0f, 70.0f)); setP ("ott_time", rr (20.0f, 50.0f));
                          setP ("ott_up", rr (40.0f, 80.0f)); setP ("ott_down", rr (40.0f, 80.0f)); setP ("ott_out", rr (-6.0f, -2.0f)); }
        on ("width_on");  setP ("width", rr (35.0f, 75.0f));
        setP ("haas", ch (0.75f) ? 0.0f : rr (8.0f, 20.0f));  setP ("haas_ms", rr (6.0f, 14.0f));
        if (ch (0.6f))  { on ("tr_on"); setP ("tr_attack", rr (20.0f, 60.0f)); setP ("tr_sustain", rr (-20.0f, 10.0f)); }   // punch back
        if (ch (0.4f))  { on ("eq_on"); setP ("eq_lowcut", rr (25.0f, 45.0f)); setP ("eq_low", rr (-1.0f, 2.0f));
                          setP ("eq_midhz", rr (400.0f, 900.0f)); setP ("eq_mid", rr (-5.0f, -1.0f)); setP ("eq_high", rr (0.0f, 3.0f)); }
        if (ch (0.25f)) { on ("drv_on"); setP ("drv_type", pk ({ 0, 1, 8 })); setP ("drv_amt", rr (10.0f, 30.0f));
                          setP ("drv_tone", rr (60.0f, 95.0f)); setP ("drv_mix", rr (60.0f, 100.0f)); }
        if (ch (0.25f)) { on ("dly_on"); setP ("dly_mode", ch (0.6f) ? 1.0f : pk ({ 0, 3, 4 })); setP ("dly_div", pk ({ 1, 2, 3, 4, 5, 6, 7 }));
                          setP ("dly_fb", rr (10.0f, 25.0f)); setP ("dly_tone", rr (30.0f, 70.0f)); setP ("dly_mix", rr (8.0f, 18.0f));
                          setP ("dly_duck", rr (50.0f, 85.0f)); }
        if (ch (0.4f))  { on ("rv_on"); setP ("rv_mode", pk ({ 1, 1, 2, 0, 3, 4 })); setP ("reverb", rr (10.0f, 25.0f));
                          setP ("rv_size", rr (25.0f, 70.0f)); setP ("rv_decay", rr (0.6f, 2.5f)); setP ("rv_damp", rr (30.0f, 65.0f));
                          setP ("rv_pre", rr (5.0f, 30.0f)); setP ("rv_lowcut", rr (150.0f, 400.0f));
                          setP ("rv_duck", ch (0.6f) ? rr (30.0f, 70.0f) : 0.0f); }
        if (ch (0.2f))  { on ("clip_on"); setP ("clip", rr (10.0f, 25.0f)); }
        rollExtraFx (0.15f);
        rollNewFx (style);
        chainFromGenerated (ch (0.3f));
    }
    else                                                                  // HEAVY: MODERN's space + distortion first
    {
        on ("drv_on");  setP ("drv_type", ch (0.15f) ? 6.0f : pk ({ 1, 2, 3, 4, 5, 7, 8, 9 }));   // always; DESTROY 15%
        setP ("drv_amt", rr (45.0f, 85.0f));  setP ("drv_tone", rr (45.0f, 90.0f));  setP ("drv_mix", rr (85.0f, 100.0f));
        on ("clip_on");  setP ("clip", rr (15.0f, 55.0f));               // always, at least a bit
        if (ch (0.5f))  { on ("ch_on"); setP ("ch_rate", rr (0.3f, 1.5f)); setP ("ch_depth", rr (40.0f, 80.0f)); setP ("ch_mix", rr (30.0f, 55.0f)); }
        if (ch (0.6f))
        {
            on ("comp_on");
            if (ch (0.6f)) { setP ("comp_mode", 1.0f); setP ("ott_depth", rr (35.0f, 70.0f)); setP ("ott_time", rr (15.0f, 45.0f));
                             setP ("ott_up", rr (40.0f, 80.0f)); setP ("ott_down", rr (50.0f, 90.0f)); setP ("ott_out", rr (-6.0f, -2.0f)); }
            else           { setP ("comp_thr", rr (-26.0f, -12.0f)); setP ("comp_ratio", rr (3.0f, 10.0f)); setP ("comp_atk", rr (1.0f, 12.0f));
                             setP ("comp_rel", rr (60.0f, 200.0f)); setP ("comp_mix", rr (80.0f, 100.0f)); }
        }
        if (ch (0.6f))  { on ("width_on"); setP ("width", rr (30.0f, 65.0f));
                          setP ("haas", ch (0.6f) ? 0.0f : rr (10.0f, 30.0f)); setP ("haas_ms", rr (6.0f, 18.0f)); }
        if (ch (0.4f))  { on ("eq_on"); setP ("eq_lowcut", rr (25.0f, 40.0f)); setP ("eq_low", rr (0.0f, 3.0f));
                          setP ("eq_midhz", rr (700.0f, 2500.0f)); setP ("eq_mid", rr (0.0f, 4.0f)); setP ("eq_high", rr (-2.0f, 3.0f)); }
        if (ch (0.25f)) { on ("dly_on"); setP ("dly_mode", ch (0.6f) ? 1.0f : pk ({ 0, 3, 4 })); setP ("dly_div", pk ({ 1, 2, 3, 4, 5, 6, 7 }));
                          setP ("dly_fb", rr (10.0f, 25.0f)); setP ("dly_tone", rr (30.0f, 70.0f)); setP ("dly_mix", rr (8.0f, 18.0f));
                          setP ("dly_duck", rr (50.0f, 85.0f)); }
        if (ch (0.4f))  { on ("rv_on"); setP ("rv_mode", pk ({ 1, 1, 2, 0, 3, 4 })); setP ("reverb", rr (10.0f, 25.0f));
                          setP ("rv_size", rr (25.0f, 70.0f)); setP ("rv_decay", rr (0.6f, 2.5f)); setP ("rv_damp", rr (30.0f, 65.0f));
                          setP ("rv_pre", rr (5.0f, 30.0f)); setP ("rv_lowcut", rr (150.0f, 400.0f));
                          setP ("rv_duck", ch (0.6f) ? rr (30.0f, 70.0f) : 0.0f); }
        if (ch (0.3f))  { on ("bc_on"); setP ("bc_bits", rr (6.0f, 12.0f)); setP ("bc_rate", rr (6000.0f, 22000.0f)); setP ("bc_mix", rr (25.0f, 60.0f)); }
        if (ch (0.35f)) { on ("tr_on"); setP ("tr_attack", rr (20.0f, 70.0f)); setP ("tr_sustain", rr (-30.0f, 20.0f)); }
        rollExtraFx (0.1f);
        rollNewFx (style);
        chainFromGenerated (ch (0.4f));                                   // mostly the default order: DRIVE before the space
    }
}

bool DonkBassProcessor::pitchCheck (int userIdx, bool& retry)
{
    // C5 should sound at the root of the octave you chose. Wrong octave: OCTAVE is fixed. No clear pitch: retry = true.
    retry = false;
    const float expectHz = 130.8128f * std::exp2 ((float) (userIdx - 4));
    if (expectHz < 35.0f || expectHz > 1400.0f) return true;
    float clarity = 0.0f;
    const float hz = detectPitchHz (clarity);
    const float need = easyStyle == 2 ? 0.55f : 0.68f;                  // HEAVY may be a bit rougher
    if (hz <= 0.0f || clarity < need) { retry = true; return false; }
    const float octs = std::log2 (hz / expectHz);
    const int k = (int) std::lround (octs);
    if (std::abs (octs - (float) k) > 0.0333f) { retry = true; return false; }   // within ~40 cents of the note (was 120)
    if (k == 0) return true;
    auto* oct = apvts.getParameter ("octave");
    const int fixedIdx = (int) std::lround (oct->convertFrom0to1 (oct->getValue())) - k;
    if (fixedIdx < 0 || fixedIdx > 6) { retry = true; return false; }
    setP ("octave", (float) fixedIdx);
    apvts.state.setProperty ("octComp", fixedIdx - userIdx, &undo);
    return true;
}

int DonkBassProcessor::userOctaveIndex()
{
    auto* oct = apvts.getParameter ("octave");
    const int cur = (int) std::lround (oct->convertFrom0to1 (oct->getValue()));
    return juce::jlimit (0, 6, cur - (int) apvts.state.getProperty ("octComp", 0));
}

void DonkBassProcessor::finishNewSound (const juce::String& name, bool addToHistory)
{
    // level trim (measured silently), jump to it, C5 once if the DAW is stopped, history
    // the level trim: every new donk as loud as INIT (which peaks at -1 dBFS). A spiky one may peak at most
    // +1 dBFS into the safety limiter (-0.3 dBFS). OUTPUT is not touched: it's your fader. TRIM on ADVANCED shows / edits it.
    float pk = -60.0f;
    const float loud = measureLoudnessDb (&pk);
    const bool heavy = easyStyle == 2;                               // HEAVY starts +3 dB louder (and may hit the limiter harder)
    float g = refLoudnessDb + (heavy ? 3.0f : 0.0f) - loud;
    g = std::min (g, (easyStyle >= 1 ? 3.0f : 1.0f) - (pk + makeupDbVal));   // MODERN's spiky clicks get HEAVY's headroom
    g = juce::jlimit (-24.0f, 24.0f, std::round (g * 10.0f) * 0.1f);
    apvts.state.setProperty ("autoGain", g, &undo);
    currentPresetName = name;
    currentPresetFile = juce::File();
    markPresetClean();
    snapNext.store (true);
    previewIfStopped();
    if (! addToHistory) { morphedSinceHistory = histPos >= 0; return; }   // MORPH: UNDO can undo it, the arrows skip it
    morphedSinceHistory = false;
    auto snap = apvts.copyState();
    snap.setProperty ("presetName", currentPresetName, nullptr);
    if (histPos + 1 < (int) history.size()) history.erase (history.begin() + histPos + 1, history.end());
    history.push_back (snap);
    while (history.size() > 21) history.erase (history.begin());
    histPos = (int) history.size() - 1;
    undo.clearUndoHistory();                                             // UNDO / REDO skip rolls: only your own edits of this donk
}
void DonkBassProcessor::historyKeepEdits()
{
    // your knob edits on the donk you're leaving: written into its history entry, so < > walk back to it as you left it
    if (histPos < 0 || histPos >= (int) history.size()) return;
    auto snap = apvts.copyState();
    snap.setProperty ("presetName", currentPresetName, nullptr);
    history[(size_t) histPos] = snap;
}

void DonkBassProcessor::historySeed()
{
    if (! history.empty()) return;
    auto snap = apvts.copyState();
    snap.setProperty ("presetName", currentPresetName, nullptr);
    history.push_back (snap);
    histPos = 0;
}

void DonkBassProcessor::previewIfStopped()
{
    if (hostPlaying.load (std::memory_order_relaxed) || getSampleRate() <= 0.0) return;
    const float holdMs = getP ("car_s") > 0.0f ? 350.0f : juce::jlimit (120.0f, 600.0f, getP ("car_d"));
    previewReq.store ((int) (holdMs * 0.001 * getSampleRate()));
}

std::vector<std::pair<juce::String, float>> DonkBassProcessor::lockedValues() const
{
    // what a lock keeps: MORE = everything on the MORE page (incl. BOING = pitch amount), ADV = also DECAY / LENGTH,
    // (the BODY / BASE decays the EASY knobs show). FX is handled by not rolling it at all.
    static const char* const moreIds[] = { "pitch_amt", "pitch_time", "glide", "legato", "flt_cut", "flt_res", "flt_env", "flt_dec",
                                           "lfo_div", "lfo_tone", "lfo_vib", "lfo_cut", "vel_bright", "key_scale",
                                           "car_fine", "m1_fine", "m2_fine", "m3_fine", "noise_level", "noise_colour", "noise_follow",
                                           "uni_on", "uni_detune", "uni_spread", "flt_mode", "pitch_curve", "pitch_bounce" };
    std::vector<std::pair<juce::String, float>> v;
    if (lockMore) for (auto* id : moreIds) v.push_back ({ id, getP (id) });
    if (lockAdv)  for (auto* id : { "car_d", "m1_d" }) v.push_back ({ id, getP (id) });
    // EASY: its eight knobs, incl. what GRIT moves (BODY feedback + DRIVE on / amount / type)
    // ... and what WIDE moves (UNISON on / detune / spread)
    if (lockEasy) for (auto* id : { "donk", "tone", "click", "car_d", "m1_d", "pitch_amt", "m1_fb", "drv_on", "drv_amt", "drv_type",
                                    "uni_on", "uni_detune", "uni_spread" })
                      v.push_back ({ id, getP (id) });
    return v;
}

void DonkBassProcessor::keepDriveInChain (bool on)
{
    constexpr int kDrive = 2;
    auto c = getFxChain();
    const bool in = std::find (c.begin(), c.end(), kDrive) != c.end();
    if (on && ! in) { c.insert (c.begin(), kDrive); setFxChain (c); }       // first in line, like the generators place it
    if (! on && in) { c.erase (std::remove (c.begin(), c.end(), kDrive), c.end()); setFxChain (c); }
}

void DonkBassProcessor::restoreLocked (const std::vector<std::pair<juce::String, float>>& kept)
{
    // safety net: put back anything that changed some other way (setP itself skips locked ids while rolling)
    std::vector<juce::String> saved;
    std::swap (saved, lockedIds);
    for (auto& [id, value] : kept) setP (id, value);                    // unchanged values: no-op, no undo step
    std::swap (saved, lockedIds);
}

void DonkBassProcessor::generateDonk (int style)
{
    // NEW DONK: a new donk in the lit style. Usable, plucky, same pitch and loudness every time.
    //  - ADV (waves, ratios, feedback, envelopes), MORE and FX unless locked (a lock follows its page: ADV locked keeps
    //    DECAY / LENGTH, MORE locked keeps BOING); EASY knobs unless EASY is locked (also keeps GRIT's feedback + DRIVE)
    //  - silent pitch check: wrong octave = OCTAVE fixed, no clear pitch = rolled again (a few tries)
    //  - SUB switched off (unless DONK BASS is locked); a level trim makes it as loud as INIT (TRIM on ADVANCED); preview; history
    style = juce::jlimit (0, 2, style);
    easyStyle = style;
    if (allLocked()) return;                                             // every page locked: nothing to roll
    historyKeepEdits();                                                  // the donk you leave stays as you left it (< brings it back)
    undo.beginNewTransaction ("New Donk");
    weird = juce::jlimit (0.0f, 1.0f, getP ("weirdness") * 0.01f);       // WEIRDNESS: wider rolls, for this NEW DONK only
    historySeed();
    const int userIdx = userOctaveIndex();
    const auto kept = lockedValues();                                     // locked pages never change
    for (auto& kv : kept) lockedIds.push_back (kv.first);                 // setP skips them while rolling
    std::vector<float> print;
    for (int attempt = 0; attempt < 14; ++attempt)                       // (tighter tuning + no near-repeats: more tries)
    {
        if (! lockAdv) rollAdv (style, userIdx);
        rollEasyMore (style);
        restoreLocked (kept);
        bool retry = false;
        const bool inTune = pitchCheck (userIdx, retry);
        if (! inTune && retry) continue;
        print = rollPrint();
        if (attempt < 12 && ! (lockAdv && lockEasy) && tooSimilar (print)) continue;  // no near-repeats of the last 10
        break;
    }
    if (print.empty()) print = rollPrint();
    recentPrints.push_back (print);
    while (recentPrints.size() > 10) recentPrints.erase (recentPrints.begin());
    if (! lockFx)
    {
        rollFx (style);
        if (weird > 0.5f) deepFry ((weird - 0.5f) * 2.0f);               // CHERNOBYL DEEP FRYER past 50 %: filth
        restoreLocked (kept);                                             // EASY lock: GRIT's DRIVE survives the FX roll
        if (lockEasy) keepDriveInChain (getP ("drv_on") > 0.5f);
    }
    if (! lockEasy) setP ("sub_on", 0.0f);                              // a new donk starts without SUB (DONK BASS lock keeps it)
    weird = 0.0f;                                                        // MORPH & co roll normally
    lockedIds.clear();
    finishNewSound (juce::String ("NEW DONK ") + kStyleNames[style]);
}

void DonkBassProcessor::pickWave (int op, std::initializer_list<int> waves, std::initializer_list<int> shapes)
{
    // one draw over every candidate (WAVE entries and SHAPE entries alike, each once): none has an advantage.
    // WEIRDNESS: sometimes any wave or shape at all.
    std::vector<int> c;                                                  // >= 0: a WAVE, < 0: SHAPE -n
    if (weird > 0.0f && ch (0.5f * weird))
    {
        for (int w = 0; w < donk::kNumWaves; ++w) if (! donk::isNoiseWave (w)) c.push_back (w);
        for (int s = 1; s <= donk::kNumShapes; ++s) c.push_back (-s);
    }
    else
    {
        for (int w : waves)  if (std::find (c.begin(), c.end(), w) == c.end())  c.push_back (w);
        for (int s : shapes) if (std::find (c.begin(), c.end(), -s) == c.end()) c.push_back (-s);
    }
    if (c.empty()) return;
    const int v = c[(size_t) rng.nextInt ((int) c.size())];
    const auto pf = opPrefix (op);
    if (v >= 0) { setP (pf + "wave", (float) v); setP (pf + "shape", 0.0f); }
    else        { setP (pf + "wave", 0.0f);      setP (pf + "shape", (float) -v); }   // SHAPE overrides WAVE
}

std::vector<float> DonkBassProcessor::rollPrint() const
{
    // what makes two donks sound alike: waves, shapes, ratios, feedback, decays, routing and the EASY knobs (0..1 each)
    std::vector<float> v;
    auto add = [this, &v] (const juce::String& id)
    {
        if (auto* prm = apvts.getParameter (id)) v.push_back (prm->getValue());
    };
    for (int op = 0; op < donk::kOps; ++op)
        for (auto* k : { "wave", "shape", "ratio", "fb", "d" }) add (opPrefix (op) + k);
    for (auto* k : { "routing", "donk", "tone", "click", "pitch_amt" }) add (k);
    return v;
}

bool DonkBassProcessor::tooSimilar (const std::vector<float>& a) const
{
    for (const auto& b : recentPrints)
    {
        if (b.size() != a.size() || a.empty()) continue;
        float d = 0.0f;
        for (size_t i = 0; i < a.size(); ++i) d += std::abs (a[i] - b[i]);
        if (d / (float) a.size() < 0.035f) return true;                    // nearly the same sound as one of the last 10
    }
    return false;
}

void DonkBassProcessor::varyDonk()
{
    // MORPH: small changes to the sound you have. Ratios and waves stay, so the character stays.
    // Locked pages (ADV, MORE, FX) don't move at all. SUB is never touched.
    if (allLocked()) return;
    undo.beginNewTransaction ("Morph");
    const auto kept = lockedValues();
    for (auto& kv : kept) lockedIds.push_back (kv.first);
    auto nudge = [this] (const juce::String& id, float amt, float lo, float hi) { setP (id, juce::jlimit (lo, hi, getP (id) + rr (-amt, amt))); };
    auto scale = [this] (const juce::String& id, float lo, float hi, float mn, float mx) { setP (id, juce::jlimit (mn, mx, getP (id) * rr (lo, hi))); };
    scale ("car_d", 0.8f, 1.25f, 2.0f, donk::envMaxAD (0) * 1000.0f);    // LENGTH
    scale ("m1_d",  0.8f, 1.25f, 2.0f, donk::envMaxAD (1) * 1000.0f);    // DECAY
    if (! lockAdv)
        for (int op = 0; op < donk::kOps; ++op)
        {
            const auto pf = opPrefix (op);
            if (op >= 2) scale (pf + "d", 0.8f, 1.25f, 2.0f, donk::envMaxAD (op) * 1000.0f);
            if (getP (pf + "s") > 0.0f) nudge (pf + "s", 8.0f, 0.0f, 100.0f);
            scale (pf + "r", 0.85f, 1.2f, 2.0f, donk::envMaxR (op) * 1000.0f);
            nudge (pf + "cd", 0.12f, -1.0f, 1.0f);
            if (getP (pf + "fb") > 0.0f) nudge (pf + "fb", 5.0f, 0.0f, 85.0f);
        }
    nudge ("donk", 4.0f, 40.0f, 97.0f);
    if (getP ("tone") > 3.0f)  nudge ("tone", 6.0f, 0.0f, 90.0f);
    if (getP ("click") > 3.0f) nudge ("click", 6.0f, 20.0f, 92.0f);
    if (getP ("pitch_amt") != 0.0f) nudge ("pitch_amt", 1.5f, -24.0f, 24.0f);
    if (! lockFx)
    {
        auto isOn = [this] (const char* id) { return getP (id) > 0.5f; };
        if (isOn ("eq_on"))    { nudge ("eq_low", 1.0f, -12.0f, 12.0f); nudge ("eq_mid", 1.0f, -12.0f, 12.0f); nudge ("eq_high", 1.0f, -12.0f, 12.0f); }
        if (isOn ("comp_on"))  { nudge ("comp_thr", 2.0f, -48.0f, 0.0f); }
        if (isOn ("drv_on"))   { nudge ("drv_amt", 6.0f, 0.0f, 100.0f); nudge ("drv_tone", 5.0f, 0.0f, 100.0f); }
        if (isOn ("ch_on"))    { nudge ("ch_mix", 5.0f, 0.0f, 100.0f); nudge ("ch_depth", 6.0f, 0.0f, 100.0f); }
        if (isOn ("dly_on"))   { nudge ("dly_mix", 4.0f, 0.0f, 100.0f); nudge ("dly_fb", 5.0f, 0.0f, 95.0f); }
        if (isOn ("width_on")) { nudge ("width", 8.0f, 0.0f, 100.0f); }
        if (isOn ("rv_on"))    { nudge ("reverb", 4.0f, 0.0f, 100.0f); scale ("rv_decay", 0.85f, 1.2f, 0.2f, 10.0f); nudge ("rv_size", 6.0f, 0.0f, 100.0f); }
        if (isOn ("clip_on"))  { nudge ("clip", 5.0f, 0.0f, 100.0f); }
        if (isOn ("shp_on"))   { nudge ("shp_drive", 6.0f, 0.0f, 100.0f); }
        if (isOn ("comb_on"))  { nudge ("comb_fb", 5.0f, 0.0f, 95.0f); nudge ("comb_damp", 6.0f, 0.0f, 100.0f); }
    }
    lockedIds.clear();
    restoreLocked (kept);
    const auto base = currentPresetName.upToFirstOccurrenceOf (" ~", false, false);
    finishNewSound (base + " ~", false);
}

bool DonkBassProcessor::deletePreset (const juce::File& f)
{
    if (! f.existsAsFile()) return false;
    const bool ok = f.moveToTrash();
    if (ok && f == currentPresetFile) currentPresetFile = juce::File();
    return ok;
}

bool DonkBassProcessor::renamePreset (const juce::File& f, const juce::String& newName)
{
    const auto clean = juce::File::createLegalFileName (newName.trim());
    if (clean.isEmpty() || ! f.existsAsFile()) return false;
    const auto dest = f.getParentDirectory().getChildFile (clean + ".donkbass");
    if (dest.exists()) return false;
    if (! f.moveFileTo (dest)) return false;
    if (f == currentPresetFile) { currentPresetFile = dest; currentPresetName = clean; }
    return true;
}

bool DonkBassProcessor::canStepHistory (int delta) const
{
    if (delta < 0 && morphedSinceHistory && histPos >= 0) return true;   // < first undoes the MORPH: back to the donk as rolled
    const int p = histPos + delta;
    return histPos >= 0 && p >= 0 && p < (int) history.size();
}

void DonkBassProcessor::stepHistory (int delta)
{
    if (! canStepHistory (delta)) return;
    if (delta < 0 && morphedSinceHistory) delta = 0;                    // stay on this donk, just drop the MORPH
    else historyKeepEdits();                                             // walking away keeps your edits of this one
    morphedSinceHistory = false;
    histPos += delta;
    const auto zoom = apvts.state.getProperty ("uiZoom");
    apvts.replaceState (history[(size_t) histPos].createCopy());
    if (! zoom.isVoid()) apvts.state.setProperty ("uiZoom", zoom, nullptr);   // the window keeps its size
    currentPresetName = apvts.state.getProperty ("presetName", "NEW DONK").toString();
    currentPresetFile = juce::File();
    markPresetClean();
    undo.clearUndoHistory();                                             // UNDO only covers edits made on the donk you're on
    snapNext.store (true);
    previewIfStopped();
}

//==============================================================================
// FX chain (state property "fxChain": one hex digit per module in chain order, "" = empty; mirrored in an atomic
// for the audio thread). One of each module. Removing a module forgets its settings (back to defaults).

const char* const DonkBassProcessor::kFxNames[kNumFx] = { "EQ", "COMP", "DRIVE", "CHORUS", "DELAY", "WIDTH", "REVERB", "BRICKWALL",
                                                          "PHASER", "FLANGER", "BITCRUSH", "TRANSIENT", "FREQ SHIFT", "COMB", "SHAPER" };

static const std::vector<const char*>& fxParamIds (int m)
{
    static const std::vector<const char*> ids[DonkBassProcessor::kNumFx] = {
        { "eq_on", "eq_lowcut", "eq_low", "eq_midhz", "eq_mid", "eq_high" },
        { "comp_on", "comp_thr", "comp_ratio", "comp_atk", "comp_rel", "comp_mix", "comp_mode",
          "ott_depth", "ott_time", "ott_up", "ott_down", "ott_low", "ott_mid", "ott_high", "ott_out" },
        { "drv_on", "drv_amt", "drv_type", "drv_tone", "drv_mix" },
        { "ch_on", "ch_rate", "ch_depth", "ch_mix" },
        { "dly_on", "dly_div", "dly_fb", "dly_tone", "dly_mix", "dly_mode", "dly_duck" },
        { "width_on", "width", "haas", "haas_ms", "width_lo" },
        { "rv_on", "reverb", "rv_size", "rv_damp", "rv_pre", "rv_mode", "rv_decay", "rv_lowcut", "rv_duck" },
        { "clip_on", "clip" },
        { "ph_on", "ph_rate", "ph_depth", "ph_fb", "ph_mix" },
        { "fl_on", "fl_rate", "fl_depth", "fl_fb", "fl_mix" },
        { "bc_on", "bc_bits", "bc_rate", "bc_mix" },
        { "tr_on", "tr_attack", "tr_sustain" },
        { "fs_on", "fs_mode", "fs_hz", "fs_mix" },
        { "comb_on", "comb_tune", "comb_fb", "comb_damp", "comb_mix" },
        { "shp_on", "shp_type", "shp_drive", "shp_mix" } };
    return ids[juce::jlimit (0, DonkBassProcessor::kNumFx - 1, m)];
}

const char* DonkBassProcessor::fxOnId (int m) { return fxParamIds (m)[0]; }

std::vector<int> DonkBassProcessor::getFxChain() const
{
    std::vector<int> c;
    const auto packed = fxChainPacked.load();
    const int n = (int) ((packed >> 60) & 0xF);
    for (int k = 0; k < n; ++k) c.push_back ((int) ((packed >> (4 * k)) & 0xF));
    return c;
}

bool DonkBassProcessor::isInChain (int m) const
{
    const auto c = getFxChain();
    return std::find (c.begin(), c.end(), m) != c.end();
}

void DonkBassProcessor::setFxChain (const std::vector<int>& in)
{
    juce::String s;
    bool seen[kNumFx] {};
    for (int m : in)
        if (juce::isPositiveAndBelow (m, kNumFx) && ! seen[m]) { seen[m] = true; s << juce::String::toHexString (m); }
    apvts.state.setProperty ("fxChain", s, &undo);
}

void DonkBassProcessor::resetFxModule (int m)
{
    for (auto* id : fxParamIds (m))
        if (auto* prm = apvts.getParameter (id))
        {
            if (std::find (lockedIds.begin(), lockedIds.end(), juce::String (id)) != lockedIds.end()) continue;   // locked (EASY: GRIT's drive)
            if (std::abs (prm->getValue() - prm->getDefaultValue()) < 1.0e-6f) continue;                       // already default
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->getDefaultValue());
            prm->endChangeGesture();
        }
}

void DonkBassProcessor::addFx (int m)
{
    if (! juce::isPositiveAndBelow (m, kNumFx) || isInChain (m)) return;
    resetFxModule (m);                                                   // a fresh module, at its defaults, switched on
    setP (fxOnId (m), 1.0f);
    auto c = getFxChain();
    c.push_back (m);
    setFxChain (c);
}

void DonkBassProcessor::removeFx (int m)
{
    auto c = getFxChain();
    c.erase (std::remove (c.begin(), c.end(), m), c.end());
    setFxChain (c);
    resetFxModule (m);                                                   // forgets its settings
}

void DonkBassProcessor::moveFx (int module, int toSlot)
{
    auto c = getFxChain();
    const auto it = std::find (c.begin(), c.end(), module);
    if (it == c.end()) return;
    c.erase (it);
    toSlot = juce::jlimit (0, (int) c.size(), toSlot);
    c.insert (c.begin() + toSlot, module);
    setFxChain (c);
}

void DonkBassProcessor::syncAutoGain()
{
    const float db = juce::jlimit (-24.0f, 24.0f, (float) apvts.state.getProperty ("autoGain", 0.0f));
    autoGainLin.store (juce::Decibels::decibelsToGain (db));
}

void DonkBassProcessor::syncFxChain()
{
    const auto s = apvts.state.getProperty ("fxChain", "").toString();
    juce::uint64 packed = 0;
    bool seen[kNumFx] {};
    int n = 0;
    for (int k = 0; k < s.length() && n < kNumFx; ++k)
    {
        const int m = juce::CharacterFunctions::getHexDigitValue (s[k]);
        if (m < 0 || m >= kNumFx || seen[m]) continue;
        seen[m] = true;
        packed |= (juce::uint64) m << (4 * n);
        ++n;
    }
    packed |= (juce::uint64) n << 60;                                    // 15 modules x 4 bits, the count on top
    fx.ensureBuffers (seen[4], seen[6]);                                 // RAM: DELAY / REVERB buffers only once they're used
    fxChainPacked.store (packed);
}

void DonkBassProcessor::deepFry (float fry)
{
    // fry 0..1 (DEEP FRYER 50..100 %): more and harder DRIVE (DESTROY a lot more often), BITCRUSH, BRICKWALL and BODY
    // feedback. Modules it switches on join the chain you have (DRIVE first, CRUSH after it); BRICKWALL always ends up last.
    auto chain = getFxChain();
    auto has = [&chain] (int m) { return std::find (chain.begin(), chain.end(), m) != chain.end(); };
    auto pos = [&chain] (int m) { return (int) (std::find (chain.begin(), chain.end(), m) - chain.begin()); };
    constexpr int kDrive = 2, kClip = 7, kCrush = 10;
    if (ch (0.3f + 0.7f * fry))
    {
        if (! has (kDrive)) { resetFxModule (kDrive); chain.insert (chain.begin(), kDrive); }
        setP ("drv_on", 1.0f);
        setP ("drv_type", ch (0.1f + 0.2f * fry) ? 6.0f : pk ({ 2, 3, 4, 5, 7, 8, 9 }));   // DESTROY less often, every type in play
        setP ("drv_amt", juce::jmin (100.0f, rr (50.0f, 80.0f) + 20.0f * fry));
        setP ("drv_mix", 100.0f);
    }
    if (ch (0.15f + 0.5f * fry))
    {
        if (! has (kCrush)) { resetFxModule (kCrush); chain.insert (chain.begin() + (has (kDrive) ? pos (kDrive) + 1 : 0), kCrush); }
        setP ("bc_on", 1.0f);
        setP ("bc_bits", rr (5.0f, 10.0f) - 2.0f * fry);
        setP ("bc_rate", rr (4000.0f, 14000.0f));
        setP ("bc_mix", rr (40.0f, 80.0f));
    }
    if (ch (0.2f + 0.6f * fry))
    {
        if (! has (kClip)) resetFxModule (kClip);
        chain.erase (std::remove (chain.begin(), chain.end(), kClip), chain.end());
        chain.push_back (kClip);                                         // BRICKWALL last, always
        setP ("clip_on", 1.0f);
        setP ("clip", rr (20.0f, 45.0f) + 20.0f * fry);
    }
    if (! lockAdv) setP ("m1_fb", juce::jmin (100.0f, getP ("m1_fb") + rr (10.0f, 30.0f) * fry));
    if (has (kClip) && chain.back() != kClip)                           // BRICKWALL already in, not touched above: still last
    {
        chain.erase (std::remove (chain.begin(), chain.end(), kClip), chain.end());
        chain.push_back (kClip);
    }
    setFxChain (chain);
}

void DonkBassProcessor::chainFromGenerated (bool shuffle)
{
    // after a generator switched modules on / off: the chain = the modules that are on. Modules that are off are
    // forgotten (defaults). BRICKWALL, when on, always goes last (it's the ceiling).
    static const int defaultOrder[] = { 14, 0, 1, 11, 2, 10, 8, 9, 3, 13, 12, 4, 5, 6 };   // SHAPER EQ COMP TRANS DRIVE CRUSH PHASER FLANGER CHORUS COMB SHIFT DELAY WIDTH REVERB
    std::vector<int> c;
    for (int m : defaultOrder)
    {
        if (getP (fxOnId (m)) > 0.5f) c.push_back (m);
        else resetFxModule (m);
    }
    if (shuffle && c.size() > 1)
    {
        // a different order, within safe rules: REVERB stays the last space (then BRICKWALL), the rest may swap
        const auto rv = std::find (c.begin(), c.end(), 6);
        const bool hasRv = rv != c.end();
        if (hasRv) c.erase (rv);
        if (c.size() > 1)
            for (int sw = 0, n = 1 + rng.nextInt (3); sw < n; ++sw)
                std::swap (c[(size_t) rng.nextInt ((int) c.size())], c[(size_t) rng.nextInt ((int) c.size())]);
        if (hasRv) c.push_back (6);
    }
    if (getP ("clip_on") > 0.5f) c.push_back (7);
    else resetFxModule (7);
    setFxChain (c);
}

void DonkBassProcessor::rollExtraFx (float chance)
{
    // the five extra effects, purely random, at usable amounts (WEIRDNESS: more of them)
    chance += 0.25f * weird;
    auto on = [this] (const char* id) { setP (id, 1.0f); };
    if (ch (chance)) { on ("ph_on"); setP ("ph_rate", rr (0.1f, 1.5f)); setP ("ph_depth", rr (40.0f, 90.0f)); setP ("ph_fb", rr (20.0f, 70.0f)); setP ("ph_mix", rr (30.0f, 60.0f)); }
    if (ch (chance)) { on ("fl_on"); setP ("fl_rate", rr (0.1f, 1.0f)); setP ("fl_depth", rr (30.0f, 80.0f)); setP ("fl_fb", rr (20.0f, 70.0f)); setP ("fl_mix", rr (25.0f, 50.0f)); }
    if (ch (chance)) { on ("bc_on"); setP ("bc_bits", rr (5.0f, 12.0f)); setP ("bc_rate", rr (4000.0f, 22000.0f)); setP ("bc_mix", rr (30.0f, 80.0f)); }
    if (ch (chance)) { on ("tr_on"); setP ("tr_attack", rr (10.0f, 70.0f)); setP ("tr_sustain", rr (-40.0f, 30.0f)); }
    if (ch (chance)) { on ("fs_on"); setP ("fs_mode", pk ({ 0, 1, 2 })); setP ("fs_hz", rr (5.0f, 300.0f)); setP ("fs_mix", rr (15.0f, 40.0f)); }
}

void DonkBassProcessor::rollNewFx (int style)
{
    // COMB + SHAPER (2026-12): HEAVY likes the shaper, MODERN rings a comb; CLASSIC almost never
    const float shp = style == 2 ? 0.4f : (style == 1 ? 0.15f : 0.03f), comb = style == 1 ? 0.2f : (style == 2 ? 0.12f : 0.03f);
    if (ch (shp))  { setP ("shp_on", 1.0f); setP ("shp_type", pk ({ 0, 0, 1, 2, 3 })); setP ("shp_drive", rr (25.0f, 70.0f)); setP ("shp_mix", rr (60.0f, 100.0f)); }
    if (ch (comb)) { setP ("comb_on", 1.0f); setP ("comb_tune", pk ({ 0, 12, 19, 24 })); setP ("comb_fb", rr (40.0f, 80.0f));
                     setP ("comb_damp", rr (20.0f, 60.0f)); setP ("comb_mix", rr (15.0f, 40.0f)); }
}

int DonkBassProcessor::getUserOctave()
{
    return userOctaveIndex();
}

void DonkBassProcessor::setUserOctave (int idx)
{
    // OCT on EASY: your octave. The hidden shift (BASE 1.00 / 2.00, pitch fix) stays on top.
    idx = juce::jlimit (0, 6, idx);
    const int comp = (int) apvts.state.getProperty ("octComp", 0);
    const int real = juce::jlimit (0, 6, idx + comp);
    undo.beginNewTransaction ("Octave");
    setP ("octave", (float) real);
    apvts.state.setProperty ("octComp", real - idx, &undo);
}

void DonkBassProcessor::markPresetClean()
{
    // the preset "changed" mark (*): what the sound was when it was loaded / saved / rolled
    const auto& prms = getParameters();
    cleanValues.resize ((size_t) prms.size());
    for (int i = 0; i < prms.size(); ++i) cleanValues[(size_t) i] = prms[i]->getValue();
    cleanGain = (float) apvts.state.getProperty ("autoGain", 0.0f);
    cleanChain = apvts.state.getProperty ("fxChain", {}).toString();
}

bool DonkBassProcessor::presetChanged() const
{
    const auto& prms = getParameters();
    if (cleanValues.size() != (size_t) prms.size()) return false;           // never marked: nothing to compare with
    for (int i = 0; i < prms.size(); ++i)
        if (std::abs (prms[i]->getValue() - cleanValues[(size_t) i]) > 1.0e-5f) return true;
    if (std::abs ((float) apvts.state.getProperty ("autoGain", 0.0f) - cleanGain) > 0.01f) return true;
    return apvts.state.getProperty ("fxChain", {}).toString() != cleanChain;
}

void DonkBassProcessor::valueTreePropertyChanged (juce::ValueTree& t, const juce::Identifier& id)
{
    if (t == apvts.state && id.toString() == "fxChain")  syncFxChain();
    if (t == apvts.state && id.toString() == "autoGain") syncAutoGain();
}

void DonkBassProcessor::switchAB (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == abCurrent) return;
    abSlots[abCurrent] = apvts.copyState();
    if (! abSlots[slot].isValid()) abSlots[slot] = apvts.copyState();      // first visit: B starts as a copy of A
    undo.beginNewTransaction ("A/B");
    apvts.replaceState (abSlots[slot].createCopy());
    abCurrent = slot;
}

void DonkBassProcessor::copyToOtherSlot()
{
    abSlots[1 - abCurrent] = apvts.copyState();
}

juce::AudioProcessorEditor* DonkBassProcessor::createEditor() { return new DonkBassEditor (*this); }

void DonkBassProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", currentPresetName, nullptr);
    state.setProperty ("presetFile", currentPresetFile.getFullPathName(), nullptr);
    state.setProperty ("easyStyle", easyStyle, nullptr);
    state.setProperty ("rollCount", rollCount, nullptr);    // project only (older projects: no property, counts from 0)
    if (uiSerious >= 0) state.setProperty ("uiSerious", uiSerious, nullptr);   // project only, like the zoom
    state.setProperty ("lockFx", lockFx, nullptr);          // project only: presets don't carry these
    state.setProperty ("lockAdv", lockAdv, nullptr);
    state.setProperty ("lockMore", lockMore, nullptr);
    state.setProperty ("lockEasy", lockEasy, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void DonkBassProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (fillMissingParams (upgradeState (juce::ValueTree::fromXml (*xml))));
            currentPresetName = apvts.state.getProperty ("presetName", "INIT").toString();
            markPresetClean();
            const auto path = apvts.state.getProperty ("presetFile", {}).toString();
            currentPresetFile = juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
            easyStyle = juce::jlimit (0, 2, (int) apvts.state.getProperty ("easyStyle", 0));
            rollCount = juce::jlimit (0, 99999, (int) apvts.state.getProperty ("rollCount", 0));
            apvts.state.removeProperty ("rollCount", nullptr);   // lives in rollCount, not in the state (undo / A-B never touch it)
            apvts.state.removeProperty ("taste", nullptr);       // (an old experiment: projects that carry it just drop it)
            uiSerious = apvts.state.hasProperty ("uiSerious") ? ((int) apvts.state.getProperty ("uiSerious") != 0 ? 1 : 0) : -1;
            apvts.state.removeProperty ("uiSerious", nullptr);
            lockFx  = (bool) apvts.state.getProperty ("lockFx", false);
            lockAdv = (bool) apvts.state.getProperty ("lockAdv", false);
            lockMore = (bool) apvts.state.getProperty ("lockMore", false);
            lockEasy = (bool) apvts.state.getProperty ("lockEasy", false);
            syncFxChain();
            syncAutoGain();
            undo.clearUndoHistory();
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DonkBassProcessor(); }
