#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include <atomic>

// All DSP for DONK BASS lives here (no JUCE dependency, so it can be tested with plain g++).
//
// 3-operator FM (phase modulation, the way classic 4-op FM racks do it):
//
//      OP BASE (carrier, what you hear)      + SUB: pure sine 0.5x / 0.25x of the BASE pitch, BASE volume envelope
//          ^ DONK level                ^
//      MOD 1 BODY (modulator)          |
//          ^ TONE level                |
//      MOD 2 TONE (modulator)          |
//                                      |
//      MOD 3 CLICK (modulator) --------+   CLICK route: MOD 1 + BASE (default), BASE, MOD 1 or MOD 2
//
// All four are operators. BASE is the one you hear; the three modulators only bend phases.
// Every operator has: a wave (8 classic 81FM waves + custom ones), a frequency ratio (the classic FM ratio table) and its own
// envelope. Like classic FM racks, envelopes run in DECIBELS: a straight line on the grid is a straight dB slope, i.e. an
// exponential fade (fast drop, long soft tail). The carrier envelope is the volume, a modulator envelope is its
// modulation depth. DONK / CLICK use the classic 4-op output level scale 0..99 (8 steps = 6 dB).
// Every operator also has self-feedback (sine -> saw -> noise), the classic way to get grit and a noisy click.
// Mono only, always velocity sensitive. After the synth: FX strip  DRIVE > WIDTH > REVERB > CLIP > OUTPUT.
namespace donk
{
    inline constexpr float kPi = 3.14159265358979f, kTwoPi = 6.28318530717959f;
    inline constexpr int   kTable     = 2048;   // samples per wave cycle (+1 guard point)
    inline constexpr int   kNumWaves  = 30;     // the WAVE list (never reordered / extended: presets + automation keep working)
    inline constexpr int   kNumShapes = 14;     // the SHAPE bank: extra tables after the waves (op SHAPE 1..14 overrides WAVE; 9-14 added 2026-12, appended)
    inline constexpr int   kNumTables = kNumWaves + kNumShapes;
    inline constexpr int   kNumAlgos  = 6;      // ALGORITHM: 0 = the classic stack (with CLICK / TONE ROUTE), 1..5 other routings
    inline constexpr int   kNumRatios = 64;
    inline constexpr int   kSlots     = 4;      // mono: 1 sounding note + fading ones (fast retriggers never click)
    inline constexpr float kMaxIndex  = 12.566f; // modulation index (radians, 4 pi) at level 99
    inline constexpr float kEnvRangeDb = 48.0f;  // envelope grid: 8 rows x 6 dB

    // classic 4-op output level 0..99 -> modulation index: 0.75 dB per step, 0 = off.
    inline float levelToIndex (float level) noexcept
    {
        return level <= 0.0f ? 0.0f : kMaxIndex * std::exp2 ((std::min (level, 99.0f) - 99.0f) / 8.0f);
    }
    // envelope position 0..1 (what you draw) -> gain. Linear in dB over 48 dB, reaching exactly 0 at the bottom.
    inline float envToGain (float e) noexcept
    {
        constexpr float k = kEnvRangeDb / 20.0f * 2.302585093f, floorG = 0.003981072f;   // 10^(-48/20)
        return e <= 0.0f ? 0.0f : std::exp ((e - 1.0f) * k) - floorG * (1.0f - e);
    }
    inline constexpr float kMaxFb     = 1.8f;   // feedback (radians) at 100 %
    inline constexpr float kVoiceGain = 0.5f;   // -6 dB per voice, headroom for chords
    enum Op { Car = 0, Mod1 = 1, Mod2 = 2, Mod3 = 3 };     // BASE, BODY, TONE, CLICK
    inline constexpr int kOps = 4;

    // classic FM frequency ratios (coarse x fine combinations), in the order the synth steps through them.
    inline constexpr float kRatios[kNumRatios] = {
        0.50f, 0.71f, 0.78f, 0.87f, 1.00f, 1.41f, 1.57f, 1.73f, 2.00f, 2.82f, 3.00f, 3.14f, 3.46f, 4.00f, 4.24f, 4.71f,
        5.00f, 5.19f, 5.65f, 6.00f, 6.28f, 6.92f, 7.00f, 7.07f, 7.85f, 8.00f, 8.48f, 8.65f, 9.00f, 9.42f, 9.89f, 10.00f,
        10.38f, 10.99f, 11.00f, 11.30f, 12.00f, 12.11f, 12.56f, 12.72f, 13.00f, 13.84f, 14.00f, 14.10f, 14.13f, 15.00f,
        15.55f, 15.57f, 15.70f, 16.96f, 17.27f, 17.30f, 18.37f, 18.84f, 19.03f, 19.78f, 20.41f, 20.76f, 21.20f, 21.98f,
        22.49f, 23.55f, 24.22f, 25.95f };
    inline constexpr int kRatioOne = 4;          // index of 1.00
    inline constexpr int kRatioHalf = 0;         // 0.50: BASE default (CLASSIC DONK)
    inline constexpr int kRatioTwo = 8;          // 2.00

    inline const char* const kWaveNames[kNumWaves] = {
        "W1 SINE", "W2 PEAK", "W3 HALF", "W4 HALF PEAK", "W5 DOUBLE", "W6 DBL PEAK", "W7 CAMEL", "W8 CAMEL PEAK",
        "HOLLOW", "WOOD", "TRI", "SAW", "SQUARE", "PULSE", "NOISE",
        "CHIP QUARTER", "CHIP LOG SAW", "PD SAW", "PD RESO", "PD PULSE",
        "SINE+OCT", "SINE+5TH", "ORGAN", "SOFT SQUARE",
        "FOLD", "VOX AH", "VOX OO", "8-BIT SINE", "4-BIT SINE", "METAL NOISE" };   // 30
    // Section headers for the wave menus (index of the first wave in each group) and menu column starts
    inline constexpr int kWaveGroupStart[9] = { 0, 8, 10, 14, 15, 17, 20, 24, 29 };
    inline const char* const kWaveGroupName[9] = { "81FM", "DONK CUSTOM", "BASIC", "NOISE", "CHIP FM", "PHASE DIST.", "HARMONIC", "CHARACTER", "METAL" };
    inline bool isNoiseWave (int w) { return w == 14 || w == 29; }
    inline const char* const kShapeNames[kNumShapes] = { "SINE CUBED", "STAIRS 4", "STAIRS 8", "SINC", "THIN PULSE", "SHARK FIN", "BUZZ", "SYNC SAW",
                                                         "VOX EE", "VOX EH", "HOLLOW SQUARE", "STACK SAW", "BELL", "SYNC SQUARE" };
    inline const char* const kAlgoNames[kNumAlgos] = { "STACK", "2 INTO 1", "3 INTO 1", "CHAIN", "2 STACKS", "ADDITIVE" };

    // ---- ROUTING (the cable editor). Any operator can feed any other (BASE only receives) or OUT, as long as there's
    // no loop (each operator's own FEEDBACK is separate). One bit per cable; BASE is always heard.
    // kRtOn marks "cables in use" (0 = an older preset: ALGORITHM + routes). Bits 10..12 = the "upward" cables (2026-12).
    enum : int
    {
        kRtClickTone = 1 << 0, kRtClickBody = 1 << 1, kRtClickBase = 1 << 2, kRtClickOut = 1 << 3,
        kRtToneBody  = 1 << 4, kRtToneBase  = 1 << 5, kRtToneOut  = 1 << 6,
        kRtBodyBase  = 1 << 7, kRtBodyOut   = 1 << 8,
        kRtOn        = 1 << 9,
        kRtBodyTone  = 1 << 10, kRtBodyClick = 1 << 11, kRtToneClick = 1 << 12,
        kRtMax = (1 << 13) - 1
    };
    // the cable bit from op src to op dst (dst 4 = OUT), 0 if that cable can't exist
    inline constexpr int rtBit (int src, int dst) noexcept
    {
        if (src == 3) return dst == 2 ? kRtClickTone : dst == 1 ? kRtClickBody : dst == 0 ? kRtClickBase : dst == 4 ? kRtClickOut : 0;
        if (src == 2) return dst == 1 ? kRtToneBody : dst == 0 ? kRtToneBase : dst == 4 ? kRtToneOut : dst == 3 ? kRtToneClick : 0;
        if (src == 1) return dst == 0 ? kRtBodyBase : dst == 4 ? kRtBodyOut : dst == 2 ? kRtBodyTone : dst == 3 ? kRtBodyClick : 0;
        return 0;
    }
    // can op a's signal reach op b through the cables? (a == b: true)
    inline bool rtReaches (int mask, int a, int b) noexcept
    {
        if (a == b) return true;
        int seen = 1 << a, todo = 1 << a;
        while (todo != 0)
        {
            int next = 0;
            for (int s = 1; s < 4; ++s)
                if ((todo >> s) & 1)
                    for (int t = 0; t < 4; ++t)
                        if (t != s && (mask & rtBit (s, t)) && ! ((seen >> t) & 1)) { seen |= 1 << t; next |= 1 << t; }
            todo = next;
        }
        return (seen >> b) & 1;
    }
    // may a cable src > dst be added without making a loop?
    inline bool rtCanAdd (int mask, int src, int dst) noexcept
    {
        if (rtBit (src, dst) == 0) return false;
        return dst == 4 || ! rtReaches (mask, dst, src);
    }
    // the order the modulators run in: every source before what it feeds. With only downward cables this is
    // CLICK, TONE, BODY (exactly as before, so older sounds render identically).
    inline void rtOrder (int mask, int out[3]) noexcept
    {
        int placed = 0, n = 0;
        while (n < 3)
        {
            int pick = -1;
            for (int o = 3; o >= 1 && pick < 0; --o)
            {
                if ((placed >> o) & 1) continue;
                bool ready = true;                                       // nothing unplaced feeds o
                for (int s = 1; s < 4; ++s)
                    if (s != o && ! ((placed >> s) & 1) && (mask & rtBit (s, o))) ready = false;
                if (ready) pick = o;
            }
            if (pick < 0) for (int o = 3; o >= 1; --o) if (! ((placed >> o) & 1)) { pick = o; break; }   // (a loop: can't happen)
            placed |= 1 << pick;
            out[n++] = pick;
        }
    }
    // the eight TX81Z algorithms (op1 = BASE, op2 = BODY, op3 = TONE, op4 = CLICK), as cables
    inline constexpr int kNumTxAlgs = 8;
    inline constexpr int kTxAlg[kNumTxAlgs] =
    {
        kRtOn | kRtClickTone | kRtToneBody | kRtBodyBase,                                   // 1: 4 > 3 > 2 > 1 (CHAIN)
        kRtOn | kRtClickBody | kRtToneBody | kRtBodyBase,                                   // 2: (3 + 4) > 2 > 1
        kRtOn | kRtToneBody  | kRtBodyBase | kRtClickBase,                                  // 3: 3 > 2 > 1, 4 > 1
        kRtOn | kRtClickTone | kRtToneBase | kRtBodyBase,                                   // 4: 4 > 3 > 1, 2 > 1
        kRtOn | kRtBodyBase  | kRtClickTone | kRtToneOut,                                   // 5: 2 > 1, 4 > 3
        kRtOn | kRtClickTone | kRtClickBody | kRtClickBase | kRtToneOut | kRtBodyOut,       // 6: 4 > 1, 2, 3
        kRtOn | kRtClickTone | kRtToneOut  | kRtBodyOut,                                    // 7: 4 > 3, 2 and 1 heard
        kRtOn | kRtClickOut  | kRtToneOut  | kRtBodyOut                                     // 8: all four heard
    };
    // what an older preset's ALGORITHM + TONE / CLICK route look like as cables (TONE "BODY + BASE" sent half into BASE)
    inline constexpr int legacyRouting (int alg, int toneRoute, int clickRoute) noexcept
    {
        switch (alg)
        {
            case 1:  return kRtOn | kRtClickBody | kRtBodyBase | kRtToneBase;
            case 2:  return kRtOn | kRtBodyBase | kRtToneBase | kRtClickBase;
            case 3:  return kTxAlg[0];
            case 4:  return kRtOn | kRtToneBody | kRtBodyOut | kRtClickBase;
            case 5:  return kRtOn | kRtBodyOut | kRtToneOut | kRtClickOut;
            default: break;
        }
        int m = kRtOn | kRtBodyBase;
        if (toneRoute == 0 || toneRoute == 2) m |= kRtToneBody;
        if (toneRoute == 1 || toneRoute == 2) m |= kRtToneBase;
        if (clickRoute == 0 || clickRoute == 2) m |= kRtClickBody;
        if (clickRoute == 0 || clickRoute == 1) m |= kRtClickBase;
        if (clickRoute == 3) m |= kRtClickTone;
        return m;
    }

    inline const char* const kFltModeNames[5] = { "LP", "HP", "BP", "NOTCH", "VOWEL" };

    // Envelope editor geometry, shared by the parameter ranges and the GUI: a 16 x 8 grid of square cells.
    // Columns 0..10 hold attack + decay, the note-off marker sits on column 10, columns 10..16 hold the release.
    inline constexpr int   kEnvCols = 16, kEnvRows = 8, kEnvOffCol = 10;
    // Cell sizes are musical at 120 BPM: BASE 1/16 note (125 ms), BODY + TONE 1/32 (62.5 ms), CLICK 1/128 (15.6 ms).
    // With SYNC on, times are stored as "ms at 120 BPM" and scaled to the host tempo.
    inline constexpr float kEnvViewSec[kOps] = { 2.0f, 1.0f, 1.0f, 0.25f };
    inline float envMaxAD (int op) { return kEnvViewSec[op] * (float) kEnvOffCol / (float) kEnvCols; }
    inline float envMaxR  (int op) { return kEnvViewSec[op] * (float) (kEnvCols - kEnvOffCol) / (float) kEnvCols; }

    // Segment curve. "bulge" -1..+1 = how far the segment bends down / up (what you drag in the editor).
    inline constexpr float kCurveK = 6.0f;
    inline float segK (float bulge, bool rising) { return (rising ? -bulge : bulge) * kCurveK; }
    inline float curveShape (float x, float k)
    {
        if (std::abs (k) < 1.0e-3f) return x;
        return (std::exp (k * x) - 1.0f) / (std::exp (k) - 1.0f);
    }

    //==========================================================================================================
    struct WaveBank
    {
        float t[kNumTables][kTable + 1];

        WaveBank()
        {
            for (int i = 0; i < kTable; ++i)
            {
                const double x = 2.0 * 3.14159265358979 * (double) i / kTable;
                const double s = std::sin (x), s2 = std::sin (2.0 * x);
                const bool first = i < kTable / 2;
                t[0][i] = (float) s;                                           // W1 sine
                t[1][i] = (float) (s * std::abs (s));                          // W2 sine with sharpened peaks
                t[2][i] = (float) (s > 0.0 ? s : 0.0);                         // W3 half sine
                t[3][i] = (float) (s > 0.0 ? s * s : 0.0);                     // W4 half sine, sharpened
                t[4][i] = (float) (first ? s2 : 0.0);                          // W5 double-speed sine, then silence
                t[5][i] = (float) (first ? s2 * std::abs (s2) : 0.0);          // W6 same, sharpened
                t[6][i] = (float) (first ? std::abs (s2) : 0.0);               // W7 two positive humps (camel)
                t[7][i] = (float) (first ? s2 * s2 : 0.0);                     // W8 camel, sharpened
                t[8][i] = (float) (s + 0.33 * std::sin (3.0 * x) + 0.12 * std::sin (5.0 * x));             // HOLLOW: odd partials
                t[9][i] = (float) (s + 0.5 * s2 + 0.22 * std::sin (3.0 * x) + 0.1 * std::sin (4.0 * x));   // WOOD: woody knock
                double saw = 0.0, sq = 0.0, pulse = 0.0, tri = 0.0;
                for (int n = 1; n <= 24; ++n)                                  // band-limited, Lanczos-smoothed
                {
                    const double sig = n == 0 ? 1.0 : std::sin (3.14159265358979 * n / 25.0) / (3.14159265358979 * n / 25.0);
                    saw += ((n & 1) ? 1.0 : -1.0) * std::sin (n * x) / n * sig;
                    if (n & 1) sq += std::sin (n * x) / n * sig;
                    if (n & 1) tri += ((((n - 1) / 2) & 1) ? -1.0 : 1.0) * std::sin (n * x) / ((double) n * n);   // TRI: soft, hollow
                    pulse += std::sin (3.14159265358979 * n * 0.25) / n * std::cos (n * x) * sig;   // 25 % pulse
                }
                t[10][i] = (float) tri;
                t[11][i] = (float) saw;
                t[12][i] = (float) sq;
                t[13][i] = (float) pulse;
            }

            uint32_t seed = 0x0D0B0A55u;                                       // NOISE: fixed random cycle, softened
            for (int i = 0; i < kTable; ++i)
            {
                seed = seed * 1664525u + 1013904223u;
                t[14][i] = (float) ((seed >> 8) & 0xffff) / 32767.5f - 1.0f;
            }
            for (int pass = 0; pass < 2; ++pass)
            {
                float prev = t[14][kTable - 1];
                for (int i = 0; i < kTable; ++i) { prev += 0.6f * (t[14][i] - prev); t[14][i] = prev; }
            }
            removeDc (13);
            removeDc (14);
            buildExtraWaves();
            buildShapes();
            for (int w = 15; w < kNumTables; ++w) removeDc (w);
            for (int w : { 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29 })
                rotateToZeroCrossing (w);                                      // every wave starts at 0: clean note starts
            for (int w = kNumWaves; w < kNumTables; ++w) rotateToZeroCrossing (w);

            for (int w = 0; w < kNumTables; ++w)                               // peak 1.0, guard point
            {
                float pk = 1.0e-9f;
                for (int i = 0; i < kTable; ++i) pk = std::max (pk, std::abs (t[w][i]));
                for (int i = 0; i < kTable; ++i) t[w][i] /= pk;
                t[w][kTable] = t[w][0];
            }
        }


        // chip FM, phase distortion, harmonic recipes, character waves, metal noise (indices 15..29)
        void buildExtraWaves()
        {
            constexpr double tp = 2.0 * 3.14159265358979;
            for (int i = 0; i < kTable; ++i)
            {
                const double ph = (double) i / kTable, x = tp * ph, s = std::sin (x);
                const int q = (int) (ph * 4.0);
                // 15 CHIP QUARTER: |sine| in the 1st and 3rd quarter, silence between ('pulse sine')
                t[15][i] = (float) ((q == 0 || q == 2) ? std::abs (s) : 0.0);
                // 16 CHIP LOG SAW: exponential ramps, + then - ('derived square')
                t[16][i] = (float) (ph < 0.5 ? std::exp (-12.0 * ph) : -std::exp (-12.0 * (ph - 0.5)));
                // 17 PD SAW: phase distortion, a cosine with a warped phase
                const double p17 = ph < 0.12 ? ph * 0.5 / 0.12 : 0.5 + (ph - 0.12) * 0.5 / 0.88;
                t[17][i] = (float) -std::cos (tp * p17);
                // 18 PD RESO: a 'resonance' at the 6th harmonic under a falling saw window (the phase-distortion wow)
                t[18][i] = (float) ((1.0 - ph) * std::sin (tp * 6.0 * ph));
                // 19 PD PULSE: flat tops from a stalled phase
                const double p19 = ph < 0.25 ? ph * 2.0 : (ph < 0.5 ? 0.5 : (ph < 0.75 ? 0.5 + (ph - 0.5) * 2.0 : 1.0));
                t[19][i] = (float) -std::cos (tp * p19);
                t[20][i] = (float) (s + 0.5 * std::sin (2.0 * x));                                     // 20 SINE+OCT
                t[21][i] = (float) (s + 0.5 * std::sin (3.0 * x));                                     // 21 SINE+5TH (octave + fifth)
                t[22][i] = (float) (s + 0.6 * std::sin (2.0 * x) + 0.4 * std::sin (3.0 * x)          // 22 ORGAN: drawbar-ish
                                    + 0.25 * std::sin (4.0 * x) + 0.15 * std::sin (6.0 * x));
                t[23][i] = (float) (std::tanh (3.0 * s) / std::tanh (3.0));                            // 23 SOFT SQUARE
                t[24][i] = (float) std::sin (3.5 * s);                                                 // 24 FOLD: folded sine
                // 27 8-BIT / 28 4-BIT: stepped in time and level (chiptune)
                const double st8 = (std::floor (ph * 32.0) + 0.5) / 32.0, st4 = (std::floor (ph * 16.0) + 0.5) / 16.0;
                t[27][i] = (float) (std::round (std::sin (tp * st8) * 7.0) / 7.0);
                t[28][i] = (float) (std::round (std::sin (tp * st4) * 3.0) / 3.0);
                t[25][i] = t[26][i] = t[29][i] = 0.0f;
            }
            // 25 VOX AH / 26 VOX OO: harmonics shaped by vowel formants (set for a ~130 Hz note)
            auto vox = [&] (int w, const double* fHz, const double* gain, const double* bw)
            {
                for (int n = 1; n <= 30; ++n)
                {
                    const double hz = 130.0 * n;
                    double amp = 0.15 / n;
                    for (int k = 0; k < 3; ++k) amp += gain[k] * std::exp (-std::pow ((hz - fHz[k]) / bw[k], 2.0));
                    for (int i = 0; i < kTable; ++i) t[w][i] += (float) (amp * std::sin (tp * n * (double) i / kTable));
                }
            };
            const double ahF[3] = { 730.0, 1090.0, 2440.0 }, ahG[3] = { 1.0, 0.7, 0.35 }, ahB[3] = { 130.0, 150.0, 250.0 };
            const double ooF[3] = { 300.0, 870.0, 2240.0 },  ooG[3] = { 1.0, 0.45, 0.15 }, ooB[3] = { 110.0, 140.0, 250.0 };
            vox (25, ahF, ahG, ahB);
            vox (26, ooF, ooG, ooB);
            // 29 METAL NOISE: a handful of high, sparse harmonics with fixed random phases: ringing, inharmonic-sounding
            uint32_t seed = 0x5EEDBA55u;
            auto rnd = [&seed] { seed = seed * 1664525u + 1013904223u; return (double) ((seed >> 8) & 0xffff) / 65535.0; };
            for (int k = 0; k < 16; ++k)
            {
                const int n = 9 + (int) (rnd() * 80.0);
                const double amp = 0.3 + 0.7 * rnd(), phs = tp * rnd();
                for (int i = 0; i < kTable; ++i) t[29][i] += (float) (amp * std::sin (tp * n * (double) i / kTable + phs));
            }
            // soften the hard edges a little (less aliasing on high notes, still bright)
            for (int w : { 15, 16, 27, 28 }) smoothCircular (w, 0.55f, 2);
        }

        // the SHAPE bank (tables kNumWaves.. ): new single cycles that the 30 waves don't cover
        void buildShapes()
        {
            constexpr double tp = 2.0 * 3.14159265358979;
            const int b = kNumWaves;
            for (int i = 0; i < kTable; ++i)
            {
                const double ph = (double) i / kTable, x = tp * ph, s = std::sin (x);
                t[b + 0][i] = (float) (s * s * s);                                                    // SINE CUBED: thin, peaky
                t[b + 1][i] = (float) (std::floor (ph * 4.0) / 3.0 * 2.0 - 1.0);                      // STAIRS 4: stepped ramp
                t[b + 2][i] = (float) (std::floor (ph * 8.0) / 7.0 * 2.0 - 1.0);                      // STAIRS 8
                double sinc = 0.0, buzz = 0.0, thin = 0.0;
                for (int n = 1; n <= 24; ++n)
                {
                    const double sig = std::sin (3.14159265358979 * n / 25.0) / (3.14159265358979 * n / 25.0);   // Lanczos
                    if (n <= 8) sinc += (1.0 - (double) (n - 1) / 8.0) * std::cos (n * x);                // SINC: a soft impulse
                    if (n <= 16) buzz += std::cos (n * x) * sig;                                          // BUZZ: equal harmonics
                    thin += std::sin (3.14159265358979 * n * 0.1) / n * std::cos (n * x) * sig;           // THIN PULSE: 10 %
                }
                t[b + 3][i] = (float) sinc;
                t[b + 4][i] = (float) thin;
                t[b + 6][i] = (float) buzz;
                const double up = ph < 0.5 ? (1.0 - std::exp (-6.0 * ph * 2.0)) / (1.0 - std::exp (-6.0))      // SHARK FIN: a curved
                                           : -(1.0 - std::exp (-6.0 * (ph - 0.5) * 2.0)) / (1.0 - std::exp (-6.0));   // rise, a drop
                t[b + 5][i] = (float) up;
                const double sp = ph * 2.5 - std::floor (ph * 2.5);                                   // SYNC SAW: hard-synced saw
                t[b + 7][i] = (float) ((2.0 * sp - 1.0) * (1.0 - ph * 0.6));
            }
            for (int w : { b + 1, b + 2, b + 7 }) smoothCircular (w, 0.5f, 2);                     // soften the steps (aliasing)

            // 2026-12 shapes (9-14), appended: the tables above stay exactly as they were
            auto vox = [&] (int w, const double* fHz, const double* gain, const double* bw)   // vowel formants (~130 Hz note)
            {
                for (int i = 0; i < kTable; ++i) t[w][i] = 0.0f;
                for (int n = 1; n <= 30; ++n)
                {
                    const double hz = 130.0 * n;
                    double amp = 0.15 / n;
                    for (int k = 0; k < 3; ++k) amp += gain[k] * std::exp (-std::pow ((hz - fHz[k]) / bw[k], 2.0));
                    for (int i = 0; i < kTable; ++i) t[w][i] += (float) (amp * std::sin (tp * n * (double) i / kTable));
                }
            };
            const double eeF[3] = { 270.0, 2290.0, 3010.0 }, eeG[3] = { 1.0, 0.55, 0.3 }, eeB[3] = { 100.0, 220.0, 260.0 };
            const double ehF[3] = { 530.0, 1840.0, 2480.0 }, ehG[3] = { 1.0, 0.6, 0.3 },  ehB[3] = { 120.0, 190.0, 250.0 };
            vox (b + 8, eeF, eeG, eeB);                                                               // VOX EE
            vox (b + 9, ehF, ehG, ehB);                                                               // VOX EH
            for (int i = 0; i < kTable; ++i)
            {
                const double ph = (double) i / kTable, x = tp * ph;
                double hollow = 0.0, stack = 0.0, bell = 0.0;
                for (int n = 1; n <= 31; ++n)
                {
                    const double sig = std::sin (3.14159265358979 * n / 32.0) / (3.14159265358979 * n / 32.0);   // Lanczos
                    if ((n & 1) && n % 3 != 0) hollow += std::sin (n * x) / n * sig;                    // HOLLOW SQUARE: no 3rd / 9th..
                    // STACK SAW: a saw plus a quieter saw an octave up, half a cycle apart (thick, buzzy)
                    stack += (std::sin (n * x) / n + ((n % 2 == 0) ? 0.6 * std::sin (n * x + 1.3) / n : 0.0)) * sig;
                }
                static constexpr int bellN[6]   = { 1, 2, 3, 5, 7, 11 };                               // BELL: sparse, odd partials
                static constexpr double bellA[6] = { 1.0, 0.55, 0.42, 0.33, 0.25, 0.18 };
                for (int k = 0; k < 6; ++k) bell += bellA[k] * std::sin (bellN[k] * x + 0.7 * k);
                t[b + 10][i] = (float) hollow;
                t[b + 11][i] = (float) stack;
                t[b + 12][i] = (float) bell;
                const double sp = ph * 2.5 - std::floor (ph * 2.5);                                   // SYNC SQUARE: hard-synced square
                t[b + 13][i] = (float) ((sp < 0.5 ? 1.0 : -1.0) * (1.0 - ph * 0.5));
            }
            {   // SYNC SQUARE band-limited: keep its first 32 harmonics (Lanczos-smoothed), drop the hard edges that alias
                constexpr int H = 32;
                double re[H + 1] {}, im[H + 1] {};
                for (int i = 0; i < kTable; ++i)
                    for (int n = 1; n <= H; ++n)
                    {
                        const double x = tp * n * (double) i / kTable;
                        re[n] += t[b + 13][i] * std::cos (x);
                        im[n] += t[b + 13][i] * std::sin (x);
                    }
                for (int i = 0; i < kTable; ++i)
                {
                    double v = 0.0;
                    for (int n = 1; n <= H; ++n)
                    {
                        const double sig = std::sin (3.14159265358979 * n / (H + 1)) / (3.14159265358979 * n / (H + 1));
                        const double x = tp * n * (double) i / kTable;
                        v += sig * (re[n] * std::cos (x) + im[n] * std::sin (x));
                    }
                    t[b + 13][i] = (float) (v * 2.0 / kTable);
                }
            }
        }

        void smoothCircular (int w, float coef, int passes)
        {
            for (int p = 0; p < passes; ++p)
            {
                float prev = t[w][kTable - 1];
                for (int i = 0; i < kTable; ++i) { prev += coef * (t[w][i] - prev); t[w][i] = prev; }
            }
        }

        void removeDc (int w)
        {
            double m = 0.0;
            for (int i = 0; i < kTable; ++i) m += t[w][i];
            m /= kTable;
            for (int i = 0; i < kTable; ++i) t[w][i] -= (float) m;
        }

        void rotateToZeroCrossing (int w)
        {
            int z = 0;
            for (int i = 1; i < kTable; ++i)
                if (t[w][i - 1] < 0.0f && t[w][i] >= 0.0f) { z = i; break; }
            float tmp[kTable];
            for (int i = 0; i < kTable; ++i) tmp[i] = t[w][(i + z) % kTable];
            const float off = tmp[0];
            for (int i = 0; i < kTable; ++i) t[w][i] = tmp[i] - (i == 0 ? off : 0.0f);
        }

        inline float read (int w, float ph) const noexcept
        {
            if (! std::isfinite (ph)) ph = 0.0f;                       // safety net: a NaN phase must never index the table
            ph -= std::floor (ph);
            const float fi = ph * (float) kTable;
            int i = (int) fi;
            if (i >= kTable) i = kTable - 1;
            const float f = fi - (float) i;
            const float* tw = t[w];
            return tw[i] + f * (tw[i + 1] - tw[i]);
        }
    };

    inline const WaveBank& waveBank() { static const WaveBank b; return b; }   // built once (on the message thread)

    //==========================================================================================================
    struct Smooth      // linear, ~20 ms
    {
        float cur = 0.0f, target = 0.0f, step = 0.0f;
        int left = 0, len = 960;
        void prepare (double sr, float sec = 0.02f) { len = std::max (1, (int) (sr * sec)); left = 0; cur = target; }
        void snap (float v) noexcept { cur = target = v; left = 0; }
        void set (float v) noexcept { if (v != target) { target = v; step = (target - cur) / (float) len; left = len; } }
        inline float next() noexcept { if (left > 0) { cur += step; if (--left == 0) cur = target; } return cur; }
    };

    struct Dc
    {
        float x = 0.0f, y = 0.0f, R = 0.9995f;
        void prepare (double sr) { R = 1.0f - (kTwoPi * 5.0f / (float) sr); x = y = 0.0f; }
        inline float process (float in) noexcept { const float out = in - x + R * y; x = in; y = out; return out; }
    };

    struct EnvSet { float a = 0.0f, d = 0.2f, s = 1.0f, r = 0.02f, ca = 0.0f, cd = 0.0f, cr = 0.0f; };

    // ADSR with a curve per segment. Attack starts from wherever the envelope is (no jumps), the decay heads for
    // the live (smoothed) sustain level, release starts from the current value.
    struct Env
    {
        enum Stage { Idle, Attack, Decay, Sustain, Release };
        Stage stage = Idle;
        float v = 0.0f, start = 0.0f, E = 1.0f, m = 1.0f, denom = 1.0f;
        int n = 0, N = 1;
        bool lin = true;
        EnvSet set;
        float sr = 48000.0f, minAtk = 0.0f, minSeg = 0.0003f, minRel = 0.0003f;

        void begin (float from, float secs, float bulge, bool rising, float minSec) noexcept
        {
            start = from;
            N = std::max (1, (int) (std::max (secs, minSec) * sr));
            n = 0;
            const float k = segK (bulge, rising);
            lin = std::abs (k) < 1.0e-3f;
            if (! lin) { m = std::exp (k / (float) N); E = 1.0f; denom = std::exp (k) - 1.0f; }
        }
        inline float shape() const noexcept { return lin ? (float) n / (float) N : (E - 1.0f) / denom; }
        inline void tick() noexcept { ++n; if (! lin) E *= m; }

        void noteOn (const EnvSet& s) noexcept
        {
            set = s;
            stage = Attack;
            begin (v, set.a, set.ca, true, minAtk);
        }
        void noteOff() noexcept
        {
            if (stage == Idle || stage == Release) return;
            stage = Release;
            begin (v, set.r, set.cr, false, minRel);
        }
        inline float next (float sus) noexcept
        {
            switch (stage)
            {
                case Attack:
                    tick();
                    v = start + (1.0f - start) * shape();
                    if (n >= N) { v = 1.0f; stage = Decay; begin (1.0f, set.d, set.cd, false, minSeg); }
                    break;
                case Decay:
                    tick();
                    v = start + (sus - start) * shape();
                    if (n >= N) { v = sus; stage = Sustain; n = 0; }
                    break;
                case Sustain:
                    v = sus; ++n;
                    break;
                case Release:
                    tick();
                    v = start * (1.0f - shape());
                    if (n >= N) { v = 0.0f; stage = Idle; n = 0; }
                    break;
                case Idle: default:
                    v = 0.0f;
                    break;
            }
            return v;
        }
    };

    struct Params
    {
        int    wave[kOps]  { 0, 0, 0, 0 };
        int    ratio[kOps] { kRatioHalf, kRatioOne, kRatioOne, kRatioOne };
        float  fine[kOps]  { 0.0f, 0.0f, 0.0f, 0.0f };   // cents
        float  fb[kOps]    { 0.0f, 0.0f, 0.0f, 0.0f };   // 0..1
        EnvSet env[kOps];                                // seconds, already scaled by SYNC
        float  donk = 0.0f, tone = 0.0f, click = 0.0f;   // output levels 0..99 (classic 4-op scale)
        int    clickRoute = 0;                           // 0 = MOD 1 + BASE, 1 = BASE, 2 = MOD 1, 3 = MOD 2
        int    octave = 0;                               // -4..+2
        int    subMode = 0;                              // 0 off, 1 SUB (0.5x BASE pitch), 2 LOW SUB (0.25x)
        float  subLevel = 0.0f;                          // 0..1
        float  velBright = 0.0f, keyScale = 0.0f;        // 0..1
        float  pitchAmt = 0.0f, pitchTime = 0.06f;       // semitones at the note start, seconds to settle
        float  glide = 0.0f;                             // seconds
        bool   legato = false;
        float  cutoff = 20000.0f, reso = 0.0f, fltEnv = 0.0f, fltDecay = 0.3f;   // Hz, 0..1, -1..1 (x8 oct), s
        float  soft[kOps]  { 0.0f, 0.0f, 0.0f, 0.0f };   // 0..1: the wave rounded towards a sine (1 = pure sine)
        float  phase[kOps] { 0.0f, 0.0f, 0.0f, 0.0f };   // start phase (cycles: 0, .25, .5, .75) on every note
        bool   clickFixed = false;                       // CLICK at a fixed pitch (as if C5 at OCT 0) on every note
        int    toneRoute = 0;                            // TONE modulates 0 BODY, 1 BASE, 2 BODY + BASE
        bool   tame = true;                              // soft limit on the total modulation: no harsh noise blow-ups
        float  noiseLevel = 0.0f, noiseColour = 0.0f;    // NOISE layer: level 0..1, colour -1 dark .. 0 .. +1 bright
        int    noiseFollow = 0;                          // NOISE follows the 0 BASE or 1 CLICK envelope
        float  lfoHz = 2.0f, lfoTone = 0.0f, lfoVib = 0.0f, lfoCut = 0.0f;   // LFO (tempo-synced): TONE wobble 0..1,
                                                                             // vibrato in semitones, filter in octaves
        int    shape[kOps]   { 0, 0, 0, 0 };             // SHAPE: 0 = use WAVE, 1..kNumShapes = a SHAPE bank table
        float  fold[kOps]    { 0.0f, 0.0f, 0.0f, 0.0f }; // FOLD 0..1: the wave folded back on itself (0 = untouched)
        bool   fixedHz[kOps] { false, false, false, false };   // FIXED Hz: the operator ignores the key (RATIO menu)
        float  hz[kOps]      { 440.0f, 440.0f, 440.0f, 440.0f };
        int    algorithm = 0;                            // ALGORITHM (see kAlgoNames); 0 = the classic stack
        int    routing = 0;                              // ROUTING cables (see kRt*); 0 = none drawn yet: ALGORITHM + routes above
        int    fltMode = 0;                              // FILTER: 0 LP, 1 HP, 2 BP, 3 NOTCH, 4 VOWEL
        float  pitchCurve = 0.0f, pitchBounce = 0.0f;    // BOING curve -1..1 + bounce 0..1; both 0 = the classic drop
        int    uniVoices = 1;                                // UNISON: 1 (off) .. 8 copies of the whole FM voice
        float  uniDetune = 0.0f, uniSpread = 0.0f, uniBlend = 1.0f;   // 0..1: detune (up to +-40 cents), stereo, side voices level
    };

    inline constexpr int kMaxUni = 8;
    // UNISON copy u of n: where it sits, -1 (left, lowest) .. +1 (right, highest). An odd count has a centre copy (u = 0).
    inline constexpr float uniPos (int u, int n) noexcept
    {
        if (n <= 1) return 0.0f;
        const int pairs = n / 2;
        const int step = (n % 2 == 1) ? (u + 1) / 2 : u / 2 + 1;
        const float sgn = (n % 2 == 1) ? ((u % 2 == 1) ? 1.0f : -1.0f) : ((u % 2 == 0) ? 1.0f : -1.0f);
        return u == 0 && n % 2 == 1 ? 0.0f : sgn * (float) step / (float) pairs;
    }
    // ... and its BASE start offset (cycles): turned by its position, so the copies differ from the first ms
    inline constexpr float kUniTurn = 0.18f;            // outermost copies: +-0.18 cycle (more cancels the BASE)
    inline float uniPhase (int u, int n) noexcept { const float p = kUniTurn * uniPos (u, n); return p < 0.0f ? p + 1.0f : p; }

    struct Display { bool active = false; int stage = 0; float elapsed = 0.0f, value = 0.0f; };

    //==========================================================================================================
    class Synth
    {
    public:
        void prepare (double sampleRate)
        {
            sr = (float) sampleRate;
            waveBank();
            for (auto* s : smooths()) s->prepare (sampleRate);
            xfStep = 1.0f / (0.02f * sr);
            killStep = 1.0f / (0.006f * sr);
            dc.prepare (sampleRate);
            for (auto& v : slots) v = Voice();
            stackSize = 0;
            ic1 = ic2 = 0.0f;
            fltEnvVal = 0.0f;
            first = true;
        }

        void setParams (const Params& p) noexcept
        {
            prm = p;
            sDonk.set (levelToIndex (p.donk));
            sTone.set (levelToIndex (p.tone));
            sClick.set (levelToIndex (p.click));
            sSubA.set (p.subMode == 1 ? p.subLevel : 0.0f);      // switching SUB / LOW SUB / off crossfades in 20 ms
            sSubB.set (p.subMode == 2 ? p.subLevel : 0.0f);
            for (int o = 0; o < kOps; ++o)
            {
                sFb[o].set (kMaxFb * p.fb[o]);
                sRatio[o].set (kRatios[std::clamp (p.ratio[o], 0, kNumRatios - 1)] * std::exp2 (p.fine[o] / 1200.0f));
                sSus[o].set (std::clamp (p.env[o].s, 0.0f, 1.0f));
                pendingWave[o] = p.shape[o] > 0 ? kNumWaves + std::clamp (p.shape[o] - 1, 0, kNumShapes - 1)
                                                : std::clamp (p.wave[o], 0, kNumWaves - 1);
                sFold[o].set (std::clamp (p.fold[o], 0.0f, 1.0f));
            }
            const bool fltOn = p.cutoff < 19990.0f || p.reso > 0.001f || std::abs (p.fltEnv) > 0.001f || p.lfoCut > 0.001f || p.fltMode != 0;
            if (p.fltMode != fltModeCur) { fltModeCur = p.fltMode; ic1 = ic2 = uic1 = uic2 = 0.0f; for (auto& a : vw) for (auto& b2 : a) b2[0] = b2[1] = 0.0f; }
            sCut.set (std::log2 (std::clamp (p.cutoff, 20.0f, 20000.0f)));
            sReso.set (std::clamp (p.reso, 0.0f, 1.0f));
            sFltEnv.set (std::clamp (p.fltEnv, -1.0f, 1.0f));
            sFltMix.set (fltOn ? 1.0f : 0.0f);                    // the filter fades in / out, never switches hard
            sOct.set ((float) std::clamp (p.octave, -4, 2));
            sUniDet.set (std::clamp (p.uniDetune, 0.0f, 1.0f));
            sUniSpr.set (std::clamp (p.uniSpread, 0.0f, 1.0f));
            sUniBlend.set (std::clamp (p.uniBlend, 0.0f, 1.0f));
            glideCoef = p.glide > 0.0005f ? 1.0f - std::exp (-3.0f / (p.glide * sr)) : 1.0f;
            pitchCoef = std::exp (-4.6f / (std::max (0.001f, p.pitchTime) * sr));   // 1 % left after PITCH TIME
            fltCoef   = std::exp (-6.9f / (std::max (0.005f, p.fltDecay) * sr));    // -60 dB after FILTER DECAY
            {   // NOISE COLOUR: left = low-pass (down to ~300 Hz), right = high-pass (up to ~10 kHz), middle = white
                const float c = std::clamp (p.noiseColour, -1.0f, 1.0f);
                const float lpHz = c < 0.0f ? 20000.0f * std::exp2 (c * 6.0f) : 20000.0f;
                const float hpHz = c > 0.0f ? 20.0f * std::exp2 (c * 9.0f) : 5.0f;
                nzLpA = 1.0f - std::exp (-kTwoPi * std::min (lpHz, 0.45f * sr) / sr);
                nzHpA = 1.0f - std::exp (-kTwoPi * hpHz / sr);
            }
            if (first)
            {
                first = false;
                for (auto* s : smooths()) s->snap (s->target);
                for (int o = 0; o < kOps; ++o) { curWave[o] = prevWave[o] = pendingWave[o]; xf[o] = 1.0f; }
            }
        }

        void pitchBend (float semitones) noexcept { sBend.set (semitones); }

        // jump to the current settings at once (no glides, no wave crossfade): used right after NEW DONK & co.
        void snapNow() noexcept
        {
            for (auto* s : smooths()) s->snap (s->target);
            for (int o = 0; o < kOps; ++o) { curWave[o] = prevWave[o] = pendingWave[o]; xf[o] = 1.0f; }
        }

        // Mono, last-note priority. A new note restarts everything and the old note fades out in 6 ms (no clicks).
        // GLIDE: when notes overlap, the new note slides from the old pitch. LEGATO: overlapping notes only change
        // pitch, the envelopes keep running. Velocity always sets the volume (and the brightness, if VEL > BRIGHT).
        int newNotes = 0;                                         // counts restarts, so the host can tell the FX where notes begin

        void noteOn (int note, float velocity) noexcept
        {
            const float vel = std::clamp (velocity, 0.0f, 1.0f);
            const bool overlap = stackSize > 0;
            removeFromStack (note);
            if (stackSize < (int) stack.size()) stack[(size_t) stackSize++] = { note, vel };
            playNote (note, vel, overlap);
        }

        void noteOff (int note) noexcept
        {
            const bool wasTop = stackSize > 0 && stack[(size_t) stackSize - 1].note == note;
            removeFromStack (note);
            if (wasTop && stackSize > 0)                         // back to the note still held
            {
                playNote (stack[(size_t) stackSize - 1].note, stack[(size_t) stackSize - 1].vel, true);
                return;
            }
            for (auto& v : slots)
                if (v.active && ! v.killing && v.held && v.note == note)
                {
                    v.held = false;
                    for (auto& e : v.env) e.noteOff();
                }
        }

        void killAll() noexcept                                   // instant silence (only under a fade-out): no voices, no state
        {
            stackSize = 0;
            for (auto& v : slots) v.active = false;
            dc.x = dc.y = 0.0f;
            ic1 = ic2 = 0.0f;
        }

        void allNotesOff() noexcept
        {
            stackSize = 0;
            for (auto& v : slots) if (v.active && ! v.killing) { v.held = false; for (auto& e : v.env) e.noteOff(); }
        }

        bool isSilent() const noexcept
        {
            for (auto& v : slots) if (v.active) return false;
            return std::abs (dc.y) < 1.0e-6f && std::abs (dc.x) < 1.0e-6f;
        }

        void render (float* L, float* R, int numSamples) noexcept
        {
            if (isSilent())                                      // nothing sounding: no work at all
            {
                for (auto* s : smooths()) s->snap (s->target);
                for (int o = 0; o < kOps; ++o) { curWave[o] = prevWave[o] = pendingWave[o]; xf[o] = 1.0f; }
                dc.x = dc.y = 0.0f;
                ic1 = ic2 = 0.0f;
                uic1 = uic2 = 0.0f;
                for (auto& a : vw) for (auto& b2 : a) b2[0] = b2[1] = 0.0f;
                for (auto& st : shp) st[0] = st[1] = 0.0f;
                std::fill (L, L + numSamples, 0.0f);
                if (R != nullptr) std::fill (R, R + numSamples, 0.0f);
                return;
            }

            const WaveBank& wb = waveBank();
            const float inv2Pi = 1.0f / kTwoPi, invSr = 1.0f / sr;
            const int route = prm.clickRoute;
            const bool clickToBase = route == 0 || route == 1, clickToBody = route == 0 || route == 2, clickToTone = route == 3;
            const int nUni = std::clamp (prm.uniVoices, 1, kMaxUni);
            const float hpG = std::tan (kPi * 160.0f * invSr), hpK = 1.41421356f;   // UNISON: side below ~160 Hz removed (24 dB/oct)
            const float hpA1 = 1.0f / (1.0f + hpG * (hpG + hpK)), hpA2 = hpG * hpA1, hpA3 = hpG * hpA2;
            float uRate[kMaxUni], uPan[kMaxUni], uGain[kMaxUni];
            float lastDet = -1.0f, lastSpr = -1.0f, lastBlend = -1.0f, uNorm = 1.0f;

            for (int i = 0; i < numSamples; ++i)
            {
                const float uDet = sUniDet.next(), uSpr = sUniSpr.next(), uBlend = sUniBlend.next();
                if (uDet != lastDet || uSpr != lastSpr || uBlend != lastBlend)
                {
                    // copy 0 sits in the centre; then pairs at +-1, +-2, ... steps, spread evenly up to +-40 cents and full width
                    for (int u = 0; u < nUni; ++u)
                    {
                        const float pos = uniPos (u, nUni);
                        const bool main = (nUni % 2 == 1) ? u == 0 : u < 2;   // the centre copy (or the inner pair) is always full level
                        uRate[u] = std::exp2 (pos * uDet * 40.0f / 1200.0f);
                        uPan[u]  = pos * uSpr * (nUni % 2 == 1 ? 2.5f : 1.25f);   // short notes: the side needs a push to be heard
                                                                            // (an even count has no centre copy: half the push)
                        uGain[u] = main ? 1.0f : uBlend;
                    }
                    float pc = 0.0f, ps = 0.0f;
                    for (int u = 0; u < nUni; ++u)
                    {
                        pc += uGain[u] * std::cos (kTwoPi * uniPhase (u, nUni));
                        ps += uGain[u] * std::sin (kTwoPi * uniPhase (u, nUni));
                    }
                    uNorm = 1.0f / std::max (0.7f, std::sqrt (pc * pc + ps * ps));
                    lastDet = uDet; lastSpr = uSpr; lastBlend = uBlend;
                }
                const float idxDonk = sDonk.next(), idxTone = sTone.next(), idxClick = sClick.next();
                const float subA = sSubA.next(), subB = sSubB.next();
                float fb[kOps], rt[kOps], sus[kOps];
                float fd[kOps];
                for (int o = 0; o < kOps; ++o) { fb[o] = sFb[o].next(); rt[o] = sRatio[o].next(); sus[o] = sSus[o].next(); fd[o] = sFold[o].next(); }
                const float bend = sBend.next() + 12.0f * sOct.next();
                lfoPh += prm.lfoHz * invSr;
                if (lfoPh >= 1.0f) lfoPh -= 1.0f;
                const float lfo = std::sin (kTwoPi * lfoPh);
                const float vib = prm.lfoVib * lfo, toneLfo = std::max (0.0f, 1.0f + prm.lfoTone * lfo);
                float nz = 0.0f;                                     // NOISE: one white noise, coloured, shared by the voices
                if (prm.noiseLevel > 0.0f)
                {
                    nzSeed = nzSeed * 1664525u + 1013904223u;
                    const float w = (float) (int) (nzSeed >> 9) * (1.0f / 4194304.0f) - 1.0f;
                    nzLp += nzLpA * (w - nzLp);
                    nzHp += nzHpA * (nzLp - nzHp);
                    nz = (nzLp - nzHp) * prm.noiseLevel * 0.6f;
                }

                for (int o = 0; o < kOps; ++o)                   // 20 ms crossfade whenever a wave is changed
                {
                    if (xf[o] < 1.0f) { xf[o] += xfStep; if (xf[o] >= 1.0f) xf[o] = 1.0f; }
                    if (xf[o] >= 1.0f && pendingWave[o] != curWave[o]) { prevWave[o] = curWave[o]; curWave[o] = pendingWave[o]; xf[o] = 0.0f; }
                }
                auto op = [&] (int o, float ph) noexcept
                {
                    const float c = wb.read (curWave[o], ph);
                    float y = xf[o] >= 1.0f ? c : wb.read (prevWave[o], ph) + xf[o] * (c - wb.read (prevWave[o], ph));
                    if (prm.soft[o] > 0.0f) y += prm.soft[o] * (wb.read (0, ph) - y);   // SOFT: rounded towards a sine
                    if (fd[o] > 0.0005f)                                       // FOLD: the wave folded back on itself
                        y += std::min (1.0f, fd[o] * 3.0f) * (std::sin (1.5707963f * y * (1.0f + 5.0f * fd[o])) - y);
                    return y;
                };
                auto tame = [this] (float x) noexcept                // TAME: at most ~3 pi of modulation, softly
                {
                    constexpr float k = 9.42f;
                    return prm.tame ? k * std::tanh (x / k) : x;
                };
                float sum = 0.0f, side = 0.0f;
                for (auto& v : slots)
                {
                    if (! v.active) continue;

                    // pitch: glide (log domain) + pitch envelope + pitch bend + octave
                    if (v.logHz != v.targetLogHz)
                    {
                        v.logHz += (v.targetLogHz - v.logHz) * glideCoef;
                        if (std::abs (v.targetLogHz - v.logHz) < 1.0e-5f) v.logHz = v.targetLogHz;
                    }
                    if (prm.pitchCurve == 0.0f && prm.pitchBounce == 0.0f)
                    {   // the classic drop (exactly as before)
                        if (v.pitchSemis != 0.0f)
                        {
                            v.pitchSemis *= pitchCoef;
                            if (std::abs (v.pitchSemis) < 1.0e-4f) v.pitchSemis = 0.0f;
                        }
                    }
                    else if (v.pitchAmt0 != 0.0f && v.pitchT < 4.5f)
                    {   // BOING curve: CURVE bends the drop (0 = the classic exponential shape), BOUNCE overshoots and wobbles back
                        v.pitchT += invSr / std::max (0.001f, prm.pitchTime);
                        const float x = v.pitchT, c = prm.pitchCurve;
                        const float k = c < 0.0f ? -4.6f + c * 7.4f : -4.6f + c * 8.6f;
                        float y = 0.0f;
                        if (x < 1.0f) y = 1.0f - curveShape (x, k);
                        else
                        {
                            const float xb = x - 1.0f;
                            y = -prm.pitchBounce * 0.35f * std::sin (kTwoPi * xb) * std::exp (-3.0f * xb);
                        }
                        v.pitchSemis = v.pitchAmt0 * y;
                    }
                    else v.pitchSemis = 0.0f;
                    const float inc = std::exp2 (v.logHz + (v.pitchSemis + bend + vib) / 12.0f) * invSr;
                    const float iDonk = idxDonk * v.modScale, iTone = idxTone * v.modScale * toneLfo, iClick = idxClick * v.modScale;

                    float e[kOps];
                    for (int o = 0; o < kOps; ++o) e[o] = envToGain (v.env[(size_t) o].next (sus[o]));

                    // UNISON: a copy switched on mid-note starts from the centre copy's state (no click)
                    if (nUni > v.uniLive)
                    {
                        for (int u = v.uniLive; u < nUni; ++u)
                        {
                            v.ph[(size_t) u] = v.ph[0];
                            for (int o = 0; o < kOps; ++o) { v.fbz[u][o][0] = v.fbz[0][o][0]; v.fbz[u][o][1] = v.fbz[0][o][1]; }
                        }
                    }
                    v.uniLive = nUni;

                    const int tr = prm.toneRoute, alg = std::clamp (prm.algorithm, 0, kNumAlgos - 1);
                    const int rtm = (prm.routing & kRtOn) ? prm.routing : 0;
                    // per source op: bit t = feeds op t, bit 4 = heard. rtHalf: TONE into BODY and BASE sends half into BASE (as the old TONE ROUTE "BODY + BASE")
                    int rtTo[kOps] { 0, 0, 0, 0 };
                    for (int o = 1; o < kOps; ++o)
                    {
                        for (int t = 0; t < kOps; ++t) if (t != o && (rtm & rtBit (o, t))) rtTo[o] |= 1 << t;
                        if (rtm & rtBit (o, 4)) rtTo[o] |= 16;
                    }
                    int rtSeq[3] { 3, 2, 1 };
                    if (rtm & (kRtBodyTone | kRtBodyClick | kRtToneClick)) rtOrder (rtm, rtSeq);
                    const bool rtHalf = (rtm & kRtToneBody) && (rtm & kRtToneBase);
                    float sM = 0.0f, sS = 0.0f, xM = 0.0f, xS = 0.0f;
                    for (int u = 0; u < nUni; ++u)
                    {
                        auto& ph = v.ph[(size_t) u];
                        auto& fz = v.fbz[u];
                        auto fbIn  = [&] (int o) noexcept { return (fz[o][0] + fz[o][1]) * 0.5f * fb[o]; };
                        auto store = [&] (int o, float out) noexcept { fz[o][1] = fz[o][0]; fz[o][0] = out; };

                        float o0, extra = 0.0f;                          // extra: other operators heard directly (ALGORITHM 4 / 5)
                        if (alg == 0 && rtm == 0)
                        {
                            // MOD 3 CLICK
                            float click = 0.0f;
                            if (iClick > 0.0f) { const float o3 = op (3, ph[3] + fbIn (3) * inv2Pi); store (3, o3); click = o3 * e[3] * iClick; }
                            // MOD 2 TONE: modulates MOD 1
                            float toneMod = 0.0f;
                            if (iTone > 0.0f)
                            {
                                const float o2 = op (2, ph[2] + (fbIn (2) + (clickToTone ? click : 0.0f)) * inv2Pi);
                                store (2, o2);
                                toneMod = o2 * e[2] * iTone;
                            }
                            // MOD 1 BODY: modulates BASE. TONE ROUTE: TONE into BODY, BASE or both
                            float mod = (clickToBase ? click : 0.0f) + (tr == 1 ? toneMod : (tr == 2 ? 0.5f * toneMod : 0.0f));
                            if (iDonk > 0.0f)
                            {
                                const float o1 = op (1, ph[1] + tame (fbIn (1) + (tr != 1 ? toneMod : 0.0f) + (clickToBody ? click : 0.0f)) * inv2Pi);
                                store (1, o1);
                                mod += o1 * e[1] * iDonk;
                            }
                            // OP BASE
                            o0 = op (0, ph[0] + tame (mod + fbIn (0)) * inv2Pi);
                            store (0, o0);
                        }
                        else
                        {
                            auto run = [&] (int o, float modIn) noexcept { const float y = op (o, ph[o] + modIn * inv2Pi); store (o, y); return y; };
                            float in0 = 0.0f;
                            if (rtm != 0)                                // ROUTING cables: CLICK, TONE, BODY in turn, each into what it's wired to
                            {
                                float in[kOps] { 0.0f, 0.0f, 0.0f, 0.0f };
                                bool  has[kOps] { false, false, false, false };
                                const float idx[kOps] { 0.0f, iDonk, iTone, iClick };
                                for (int k = 0; k < 3; ++k)
                                {
                                    const int o = rtSeq[k];
                                    const int tg = rtTo[o];
                                    if (tg == 0 || idx[o] <= 0.0f) continue;
                                    const float y = run (o, has[o] ? tame (fbIn (o) + in[o]) : fbIn (o)) * e[o];
                                    for (int t = 0; t < kOps; ++t)
                                        if ((tg >> t) & 1) { in[t] += y * idx[o] * (o == 2 && t == 0 && rtHalf ? 0.5f : 1.0f); has[t] = true; }
                                    if (tg & 16) extra += y * (idx[o] / kMaxIndex);
                                }
                                in0 = in[0];
                            }
                            else if (alg == 1)                                // 2 INTO 1: CLICK > BODY, BODY + TONE > BASE
                            {
                                const float cm = iClick > 0.0f ? run (3, fbIn (3)) * e[3] * iClick : 0.0f;
                                const float bm = iDonk > 0.0f ? run (1, tame (fbIn (1) + cm)) * e[1] * iDonk : 0.0f;
                                const float tm = iTone > 0.0f ? run (2, fbIn (2)) * e[2] * iTone : 0.0f;
                                in0 = bm + tm;
                            }
                            else if (alg == 2)                           // 3 INTO 1: BODY, TONE, CLICK all into BASE
                            {
                                if (iDonk > 0.0f)  in0 += run (1, fbIn (1)) * e[1] * iDonk;
                                if (iTone > 0.0f)  in0 += run (2, fbIn (2)) * e[2] * iTone;
                                if (iClick > 0.0f) in0 += run (3, fbIn (3)) * e[3] * iClick;
                            }
                            else if (alg == 3)                           // CHAIN: CLICK > TONE > BODY > BASE
                            {
                                const float cm = iClick > 0.0f ? run (3, fbIn (3)) * e[3] * iClick : 0.0f;
                                const float tm = iTone > 0.0f ? run (2, tame (fbIn (2) + cm)) * e[2] * iTone : 0.0f;
                                in0 = iDonk > 0.0f ? run (1, tame (fbIn (1) + tm)) * e[1] * iDonk : 0.0f;
                            }
                            else if (alg == 4)                           // 2 STACKS: TONE > BODY (heard), CLICK > BASE
                            {
                                const float tm = iTone > 0.0f ? run (2, fbIn (2)) * e[2] * iTone : 0.0f;
                                if (iDonk > 0.0f) extra += run (1, tame (fbIn (1) + tm)) * e[1] * (iDonk / kMaxIndex);
                                in0 = iClick > 0.0f ? run (3, fbIn (3)) * e[3] * iClick : 0.0f;
                            }
                            else                                         // ADDITIVE: all four heard, no FM between them
                            {
                                if (iDonk > 0.0f)  extra += run (1, fbIn (1)) * e[1] * (iDonk / kMaxIndex);
                                if (iTone > 0.0f)  extra += run (2, fbIn (2)) * e[2] * (iTone / kMaxIndex);
                                if (iClick > 0.0f) extra += run (3, fbIn (3)) * e[3] * (iClick / kMaxIndex);
                            }
                            o0 = op (0, ph[0] + tame (in0 + fbIn (0)) * inv2Pi);
                            store (0, o0);
                        }
                        const float c = o0 * uGain[u];
                        sM += c;
                        sS += c * uPan[u];
                        xM += extra * uGain[u];
                        xS += extra * uGain[u] * uPan[u];

                        for (int o = 0; o < kOps; ++o)
                        {
                            // CLICK FIXED: the click keeps one pitch (as if C5 at OCT 0), whatever note / octave / pitch drop
                            const float stepO = (prm.fixedHz[o] ? std::clamp (prm.hz[o], 1.0f, 0.45f * sr) * invSr     // FIXED Hz
                                                 : (o == Mod3 && prm.clickFixed) ? 261.6256f * rt[o] * invSr : inc * rt[o]) * uRate[u];
                            ph[(size_t) o] += stepO;
                            ph[(size_t) o] -= (float) (int) ph[(size_t) o];
                        }
                    }
                    const float eg = e[0] * v.gain * uNorm;
                    float s = sM * eg + xM * v.gain * uNorm, sd = sS * eg + xS * v.gain * uNorm;

                    // SUB: pure sine under the BASE pitch, follows the BASE volume envelope
                    if (subA > 0.0f || subB > 0.0f)
                        s += (subA * wb.read (0, v.phSub[0]) + subB * wb.read (0, v.phSub[1])) * e[0] * v.gain;
                    v.phSub[0] += inc * rt[0] * 0.5f;  v.phSub[0] -= (float) (int) v.phSub[0];
                    v.phSub[1] += inc * rt[0] * 0.25f; v.phSub[1] -= (float) (int) v.phSub[1];
                    // NOISE: blended in, follows the BASE (whole note) or the CLICK envelope (attack burst)
                    if (nz != 0.0f) s += nz * (prm.noiseFollow == 1 ? e[3] : e[0]) * v.gain;

                    if (v.killing)
                    {
                        v.kill -= killStep;
                        if (v.kill <= 0.0f) { v.active = false; continue; }
                        s *= v.kill; sd *= v.kill;
                    }
                    if (v.env[0].stage == Env::Idle) v.active = false;
                    sum += s;
                    side += sd;
                }

                // FILTER: 12 dB low-pass (state-variable), cutoff swept by its own decay envelope from each note start
                fltEnvVal *= fltCoef;
                const float fmix = sFltMix.next(), cutLog = sCut.next(), reso = sReso.next(), fenv = sFltEnv.next();
                if (fmix > 0.0f)
                {
                    const float fc = std::clamp (std::exp2 (cutLog + fenv * 8.0f * fltEnvVal + prm.lfoCut * lfo), 20.0f, 0.45f * sr);
                    if (fltModeCur == 4)
                    {   // VOWEL: three formant band-passes; CUTOFF (+ its envelope / LFO) sweeps oo > oh > ah > eh > ee
                        static const float F[5][3] = { { 300, 870, 2240 }, { 450, 800, 2830 }, { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 } };
                        static const float G[3] = { 1.0f, 0.55f, 0.3f };
                        const float lg = cutLog + fenv * 8.0f * fltEnvVal + prm.lfoCut * lfo;
                        const float pos = std::clamp ((lg - 7.23f) / (12.55f - 7.23f), 0.0f, 1.0f) * 4.0f;   // 150 Hz .. 6 kHz
                        const int vi = std::min (3, (int) pos);
                        const float vf = pos - (float) vi;
                        const float kq = 0.45f - 0.38f * reso;                                         // RESONANCE = narrower
                        float outM = 0.0f, outS = 0.0f;
                        for (int fI = 0; fI < 3; ++fI)
                        {
                            const float hzF = std::min (F[vi][fI] + vf * (F[vi + 1][fI] - F[vi][fI]), 0.45f * sr);
                            const float g = std::tan (kPi * hzF * invSr);
                            const float a1 = 1.0f / (1.0f + g * (g + kq)), a2 = g * a1, a3 = g * a2;
                            auto bp = [&] (float in, float* z) noexcept
                            {
                                const float v3 = in - z[1], v1 = a1 * z[0] + a2 * v3, v2 = z[1] + a2 * z[0] + a3 * v3;
                                z[0] = 2.0f * v1 - z[0]; z[1] = 2.0f * v2 - z[1];
                                return kq * v1;
                            };
                            outM += G[fI] * bp (sum, vw[0][fI]);
                            if (nUni > 1) outS += G[fI] * bp (side, vw[1][fI]);
                        }
                        sum += fmix * (2.2f * outM - sum);
                        if (nUni > 1) side += fmix * (2.2f * outS - side);
                    }
                    else
                    {
                    const float g = std::tan (kPi * fc * invSr), k = 2.0f - 1.94f * reso;
                    const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
                    // MODE: LP = v2, HP = in - k v1 - v2, BP = k v1, NOTCH = in - k v1
                    auto pick = [this, k] (float in, float v1, float v2) noexcept
                    {
                        switch (fltModeCur)
                        {
                            case 1:  return in - k * v1 - v2;
                            case 2:  return k * v1;
                            case 3:  return in - k * v1;
                            default: return v2;
                        }
                    };
                    const float v3 = sum - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
                    ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
                    sum += fmix * (pick (sum, v1, v2) - sum);
                    if (nUni > 1)                                  // the side gets the same filter, own state
                    {
                        const float w3 = side - uic2, w1 = a1 * uic1 + a2 * w3, w2 = uic2 + a2 * uic1 + a3 * w3;
                        uic1 = 2.0f * w1 - uic1; uic2 = 2.0f * w2 - uic2;
                        side += fmix * (pick (side, w1, w2) - side);
                    }
                    }
                }
                else { ic1 = ic2 = 0.0f; uic1 = uic2 = 0.0f; for (auto& a : vw) for (auto& b2 : a) b2[0] = b2[1] = 0.0f; }

                const float out = dc.process (sum * kVoiceGain);
                if (nUni > 1 && R != nullptr)
                {
                    float hs = side;
                    for (auto& st : shp)                         // two 12 dB high-pass stages (state-variable)
                    {
                        const float v3 = hs - st[1], v1 = hpA1 * st[0] + hpA2 * v3, v2 = st[1] + hpA2 * st[0] + hpA3 * v3;
                        st[0] = 2.0f * v1 - st[0]; st[1] = 2.0f * v2 - st[1];
                        hs = hs - hpK * v1 - v2;
                    }
                    const float sOut = hs * kVoiceGain;
                    L[i] = out + sOut;
                    R[i] = out - sOut;
                }
                else
                {
                    for (auto& st : shp) st[0] = st[1] = 0.0f;
                    L[i] = out;
                    if (R != nullptr) R[i] = out;
                }
            }
        }

        // What the GUI shows as the moving dot in each envelope (most recently started voice).
        Display display (int o) const noexcept
        {
            Display d;
            if (lastSlot < 0) return d;
            const auto& v = slots[(size_t) lastSlot];
            if (! v.active || v.killing) return d;
            const auto& e = v.env[(size_t) o];
            d.active = e.stage != Env::Idle;
            d.stage = (int) e.stage;
            d.elapsed = (float) e.n / sr;
            d.value = e.v;
            return d;
        }

        float currentHz() const noexcept       // pitch of the sounding note (for the scope), 0 = nothing playing
        {
            if (lastSlot < 0) return 0.0f;
            const auto& v = slots[(size_t) lastSlot];
            return v.active ? std::exp2 (v.logHz + (float) prm.octave) : 0.0f;
        }

    private:
        struct Voice
        {
            bool active = false, killing = false, held = false;
            int note = -1;
            uint32_t age = 0;
            float logHz = 8.78f, targetLogHz = 8.78f, pitchSemis = 0.0f, pitchAmt0 = 0.0f, pitchT = 0.0f;   // BOING curve: amount + time (x PITCH TIME)
            float gain = 1.0f, vel = 1.0f, modScale = 1.0f, kill = 1.0f;
            std::array<std::array<float, kOps>, kMaxUni> ph {};   // per unison copy (0 = the centre voice)
            float phSub[2] { 0.0f, 0.0f };
            std::array<Env, kOps> env;
            float fbz[kMaxUni][kOps][2] {};
            int uniLive = 1;                                     // copies running: a new one starts from the centre's state
        };
        struct Held { int note; float vel; };

        std::array<Smooth*, 31> smooths() noexcept
        {
            return { &sDonk, &sTone, &sClick, &sBend, &sSubA, &sSubB, &sCut, &sReso, &sFltEnv, &sFltMix, &sOct,
                     &sFb[0], &sFb[1], &sFb[2], &sFb[3], &sRatio[0], &sRatio[1], &sRatio[2], &sRatio[3],
                     &sSus[0], &sSus[1], &sSus[2], &sSus[3], &sOct, &sUniDet, &sUniSpr, &sUniBlend,
                     &sFold[0], &sFold[1], &sFold[2], &sFold[3] };
        }

        static float noteLogHz (int note) noexcept { return std::log2 (440.0f) + ((float) note - 69.0f) / 12.0f; }

        float modScaleFor (int note, float vel) const noexcept
        {
            const float velPart = 1.0f - prm.velBright * (1.0f - vel);                          // softer = darker
            const float keyPart = std::clamp (std::exp2 (-prm.keyScale * ((float) note - 60.0f) / 12.0f), 0.25f, 2.0f);
            return velPart * keyPart;                                                           // higher = less FM
        }

        Voice* liveVoice() noexcept
        {
            for (auto& v : slots) if (v.active && ! v.killing) return &v;
            return nullptr;
        }

        void playNote (int note, float vel, bool overlap) noexcept
        {
            Voice* live = liveVoice();
            if (prm.legato && overlap && live != nullptr)       // LEGATO: just move the pitch
            {
                live->note = note;
                live->held = true;
                live->targetLogHz = noteLogHz (note);
                if (glideCoef >= 1.0f) live->logHz = live->targetLogHz;
                live->modScale = modScaleFor (note, live->vel);
                return;
            }
            const float from = (overlap && live != nullptr && glideCoef < 1.0f) ? live->logHz : -1.0f;
            ++newNotes;                                          // a real restart (not a LEGATO slide): the FX get told
            for (auto& v : slots) if (v.active && ! v.killing) startKill (v);
            startVoice (note, vel, from);
        }

        void startKill (Voice& v) noexcept { v.killing = true; v.kill = 1.0f; v.held = false; }

        void startVoice (int note, float vel, float fromLogHz) noexcept
        {
            int k = -1;
            for (int s = 0; s < kSlots; ++s) if (! slots[(size_t) s].active) { k = s; break; }
            if (k < 0)                                           // every slot busy fading: take the quietest fade
            {
                float lowest = 2.0f;
                for (int s = 0; s < kSlots; ++s)
                    if (slots[(size_t) s].killing && slots[(size_t) s].kill < lowest) { lowest = slots[(size_t) s].kill; k = s; }
                if (k < 0) k = 0;
            }
            auto& v = slots[(size_t) k];
            v = Voice();
            v.active = true; v.held = true; v.note = note; v.gain = vel; v.vel = vel; v.age = ++ageCounter;
            v.targetLogHz = noteLogHz (note);                    // ratio 1.00 = the key you play
            v.logHz = fromLogHz > 0.0f ? fromLogHz : v.targetLogHz;
            v.pitchSemis = prm.pitchAmt;
            v.pitchAmt0 = prm.pitchAmt; v.pitchT = 0.0f;
            v.modScale = modScaleFor (note, vel);
            for (int u = 0; u < kMaxUni; ++u)                    // START PHASE: same attack on every note (all copies)
                for (int o = 0; o < kOps; ++o) v.ph[(size_t) u][(size_t) o] = prm.phase[o];
            const int nU = std::clamp (prm.uniVoices, 1, kMaxUni);
            for (int u = 0; u < kMaxUni; ++u)                    // UNISON: the copies start with their BASE turned a bit,
            {                                                    // so they differ from the first ms (copy 0 of an odd count keeps the attack)
                float& p0 = v.ph[(size_t) u][0];
                p0 += uniPhase (u, nU);
                p0 -= (float) (int) p0;
            }
            v.uniLive = std::clamp (prm.uniVoices, 1, kMaxUni);
            lfoPh = 0.0f;                                        // the LFO restarts with every new note
            for (int o = 0; o < kOps; ++o)
            {
                auto& e = v.env[(size_t) o];
                e.sr = sr;
                if (o == Car) { e.minAtk = 0.0005f; e.minSeg = 0.001f; e.minRel = 0.003f; }   // no clicks from the volume envelope
                else          { e.minAtk = 0.0003f; e.minSeg = 0.0003f; e.minRel = 0.0003f; }
                e.noteOn (prm.env[o]);
            }
            fltEnvVal = 1.0f;
            lastSlot = k;
        }

        void removeFromStack (int note) noexcept
        {
            int w = 0;
            for (int r = 0; r < stackSize; ++r) if (stack[(size_t) r].note != note) stack[(size_t) w++] = stack[(size_t) r];
            stackSize = w;
        }

        std::array<Voice, kSlots> slots;
        std::array<Held, 16> stack {};
        int stackSize = 0, lastSlot = -1;
        uint32_t ageCounter = 0;
        Params prm;
        bool first = true;
        float sr = 48000.0f, xfStep = 0.001f, killStep = 0.004f;
        float glideCoef = 1.0f, pitchCoef = 0.99f, fltCoef = 0.999f, fltEnvVal = 0.0f, ic1 = 0.0f, ic2 = 0.0f, lfoPh = 0.0f;
        float nzLp = 0.0f, nzHp = 0.0f, nzLpA = 1.0f, nzHpA = 0.001f;
        uint32_t nzSeed = 0x1234567u;
        Smooth sDonk, sTone, sClick, sBend, sSubA, sSubB, sCut, sReso, sFltEnv, sFltMix, sOct, sFb[kOps], sRatio[kOps], sSus[kOps];
        Smooth sUniDet, sUniSpr, sUniBlend;                // UNISON detune / spread / blend
        Smooth sFold[kOps];                                // FOLD per operator
        int fltModeCur = 0;                                // FILTER MODE in use (a change clears the filter state)
        float vw[2][3][2] {};                              // VOWEL: main / side x 3 formants x SVF state
        float uic1 = 0.0f, uic2 = 0.0f;                  // UNISON side: own filter state
        float shp[2][2] {};                              // UNISON side high-pass (2 x 12 dB at 160 Hz): bass kept mono
        int curWave[kOps] { 0, 0, 0, 0 }, prevWave[kOps] { 0, 0, 0, 0 }, pendingWave[kOps] { 0, 0, 0, 0 };
        float xf[kOps] { 1.0f, 1.0f, 1.0f, 1.0f };
        Dc dc;
    };
    //==========================================================================================================
    // FX chain, after the synth (FX page, every module has ON). Default order below; the order can be changed
    // (FxParams::order), a new order fades out / in over 10 ms. Every module is stereo.
    //   EQ > COMP > DRIVE > CHORUS > DELAY > WIDTH > REVERB > BRICKWALL > OUTPUT
    //   EQ      low cut (12 dB/oct) + low shelf 120 Hz + bell (150 Hz-8 kHz) + high shelf 5 kHz, +-12 dB
    //   COMP    feed-forward compressor, level-matched (no loudness jump), parallel MIX
    //   DRIVE   distortion / saturation, 6 types (curves from DONK SATURAT0R), level-matched, TONE + MIX
    //   CHORUS  two modulated delays (L / R), MIX = true dry / wet
    //   DELAY   tempo-synced, STEREO / PING PONG / MONO, filtered feedback, DUCK, MIX = true dry / wet
    //   WIDTH   a 90-degree shifted side signal above 150 Hz, so the bass stays mono and L+R is untouched
    //           (mono-safe); level-matched. HAAS: the highs on the right side arrive 1..30 ms later (classic
    //           Haas widening; the lows stay centred). Check in mono, Haas can thin out a sound.
    //   REVERB  8-line FDN: ROOM / PLATE / HALL, DECAY, SIZE, DAMP, LOW CUT, PRE-DELAY, MIX = true dry / wet
    //   BRICKWALL  as in DONK SATURAT0R: the ceiling drops from 0 to -18 dB as you turn it up and the level is
    //              made up again, so it gets LOUDER and harder-clipped. Never over 0 dBFS. Not level-matched.
    //   OUTPUT  -12..+12 dB
    // A stage at 0 is skipped. Everything is smoothed (20 ms) and faded in/out, so turning knobs never clicks.
    inline constexpr int kNumFxModules = 15;   // ... 12 FREQ SHIFT, 13 COMB, 14 SHAPER
    struct FxParams
    {
        bool  eqOn = false;    float lowCut = 20.0f, lowDb = 0.0f, midHz = 1000.0f, midDb = 0.0f, highDb = 0.0f;
        bool  compOn = false;  float thrDb = -18.0f, ratio = 4.0f, atkMs = 5.0f, relMs = 120.0f, compMix = 1.0f;
        bool  driveOn = false; float drive = 0.5f, driveTone = 1.0f, driveMix = 1.0f; int driveType = 0;
        bool  chorusOn = false; float chRate = 0.8f, chDepth = 0.5f, chMix = 0.5f;
        bool  delayOn = false; float dlySec = 0.25f, dlyFb = 0.35f, dlyTone = 0.6f, dlyMix = 0.3f, dlyDuck = 0.0f;
        int   dlyMode = 0;                                   // 0 STEREO, 1 PING PONG, 2 MONO, 3 SLAPBACK, 4 SMEAR
        float width = 0.0f, haasMix = 0.0f, haasMs = 12.0f;
        float monoHz = 150.0f;                               // WIDTH: everything below stays mono (60..300 Hz)
        float reverb = 0.0f, size = 0.5f, damp = 0.4f, preMs = 10.0f, verbDecay = 1.5f, verbLowCut = 120.0f;
        int   verbMode = 1;                                  // 0 ROOM, 1 PLATE, 2 HALL, 3 SPRING, 4 GATED
        float verbDuck = 0.0f;
        float clip = 0.0f, outGain = 1.0f;
        int   compMode = 0;                                  // 0 NORMAL, 1 OTT (3-band upward + downward)
        bool  fxOn = true;                                   // FX bypass (crossfaded)
        float makeup = 1.0f;                                 // fixed gain so a typical donk peaks around -3 dBFS
        bool  limiter = true;                                // safety limiter at -0.3 dBFS (off only for measuring)
        // the FX chain: only the modules in it run, in this order. Module ids: 0 EQ 1 COMP 2 DRIVE 3 CHORUS 4 DELAY 5 WIDTH
        // 6 REVERB 7 BRICKWALL 8 PHASER 9 FLANGER 10 BITCRUSH 11 TRANSIENT 12 FREQ SHIFT 13 COMB 14 SHAPER
        int   chain[kNumFxModules] {};
        int   chainLen = 0;
        // OTT (COMP MODE 2): depth = wet amount, time 0..1, up / down 0..1, band gains + out (linear)
        float ottDepth = 1.0f, ottTime = 0.5f, ottUp = 0.5f, ottDown = 0.5f, ottLow = 1.0f, ottMid = 1.0f, ottHigh = 1.0f, ottOut = 1.0f;
        bool  phOn = false; float phRate = 0.5f, phDepth = 0.6f, phFb = 0.4f, phMix = 0.5f;                               // PHASER
        bool  flOn = false; float flRate = 0.3f, flDepth = 0.6f, flFb = 0.5f, flMix = 0.5f;                               // FLANGER
        bool  bcOn = false; float bcBits = 8.0f, bcRate = 12000.0f, bcMix = 1.0f;                                         // BITCRUSH
        bool  trOn = false; float trAtk = 0.0f, trSus = 0.0f;                                                              // TRANSIENT -1..1
        bool  fsOn = false; int fsMode = 0; float fsHz = 100.0f, fsMix = 0.5f;                                            // FREQ SHIFT
        bool  combOn = false; float combHz = 110.0f, combTune = 0.0f, combFb = 0.6f, combDamp = 0.3f, combMix = 0.4f;   // COMB (tuned to the note)
        bool  shpOn = false; int shpType = 0; float shpDrive = 0.4f, shpMix = 1.0f;                                       // SHAPER
    };

    // RBJ cookbook biquad (low shelf, bell, high shelf, high-pass)
    struct EqBand
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        enum Type { LowShelf, Bell, HighShelf, HighPass };
        void set (Type t, double sr, double hz, double db, double q)
        {
            const double A = std::pow (10.0, db / 40.0), w = 2.0 * 3.14159265358979 * hz / sr;
            const double c = std::cos (w), sn = std::sin (w), al = sn / (2.0 * q), sq = 2.0 * std::sqrt (A) * al;
            double B0, B1, B2, A0, A1, A2;
            switch (t)
            {
                case LowShelf:  B0 = A * ((A + 1) - (A - 1) * c + sq); B1 = 2 * A * ((A - 1) - (A + 1) * c); B2 = A * ((A + 1) - (A - 1) * c - sq);
                                A0 = (A + 1) + (A - 1) * c + sq;       A1 = -2 * ((A - 1) + (A + 1) * c);     A2 = (A + 1) + (A - 1) * c - sq; break;
                case HighShelf: B0 = A * ((A + 1) + (A - 1) * c + sq); B1 = -2 * A * ((A - 1) + (A + 1) * c); B2 = A * ((A + 1) + (A - 1) * c - sq);
                                A0 = (A + 1) - (A - 1) * c + sq;       A1 = 2 * ((A - 1) - (A + 1) * c);      A2 = (A + 1) - (A - 1) * c - sq; break;
                case Bell:      B0 = 1 + al * A; B1 = -2 * c; B2 = 1 - al * A; A0 = 1 + al / A; A1 = -2 * c; A2 = 1 - al / A; break;
                case HighPass: default:
                                B0 = (1 + c) * 0.5; B1 = -(1 + c); B2 = (1 + c) * 0.5; A0 = 1 + al; A1 = -2 * c; A2 = 1 - al; break;
            }
            b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0); a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
        }
        void reset() { z1 = z2 = 0.0f; }
        inline float process (float x) noexcept { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    };

    struct OnePoleLP
    {
        float a = 0.5f, y = 0.0f;
        void setHz (double sr, float hz) { a = 1.0f - std::exp (-kTwoPi * hz / (float) sr); }
        inline float process (float x) noexcept { y += a * (x - y); return y; }
    };

    // fractional delay line (linear interpolation)
    struct DelayLine
    {
        std::vector<float> buf; int w = 0;
        void prepare (int len) { buf.assign ((size_t) std::max (4, len), 0.0f); w = 0; }
        void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
        inline void push (float x) noexcept { buf[(size_t) w] = x; if (++w >= (int) buf.size()) w = 0; }
        inline float read (float delaySamples) const noexcept        // delay measured back from the newest sample
        {
            const int n = (int) buf.size();
            const float d = std::clamp (delaySamples, 0.0f, (float) (n - 3));
            const int di = (int) d;                                  // whole + fraction separately: no float wrap error
            const float f = d - (float) di;
            int i0 = w - 1 - di;     if (i0 < 0) i0 += n;            // newer sample
            int i1 = i0 - 1;         if (i1 < 0) i1 += n;            // one older
            return buf[(size_t) i0] + f * (buf[(size_t) i1] - buf[(size_t) i0]);
        }
    };

    struct OnePoleHP
    {
        float a = 0.99f, x1 = 0.0f, y1 = 0.0f;
        void prepare (double sr, float hz) { a = std::exp (-kTwoPi * hz / (float) sr); x1 = y1 = 0.0f; }
        inline float process (float x) noexcept { const float y = a * (y1 + x - x1); x1 = x; y1 = y; return y; }
    };

    struct DelayAllpass
    {
        std::vector<float> buf; int pos = 0; float g = 0.5f;
        void prepare (int len, float gain) { buf.assign ((size_t) std::max (1, len), 0.0f); pos = 0; g = gain; }
        void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
        inline float process (float x) noexcept
        {
            const float d = buf[(size_t) pos];
            const float y = d - g * x;
            buf[(size_t) pos] = x + g * y;
            if (++pos >= (int) buf.size()) pos = 0;
            return y;
        }
    };

    struct Comb
    {
        std::vector<float> buf; int pos = 0; float fb = 0.7f, damp = 0.4f, store = 0.0f;
        void prepare (int len) { buf.assign ((size_t) std::max (1, len), 0.0f); pos = 0; store = 0.0f; }
        void clear() { std::fill (buf.begin(), buf.end(), 0.0f); store = 0.0f; }
        inline float process (float x) noexcept
        {
            const float y = buf[(size_t) pos];
            store = y * (1.0f - damp) + store * damp;
            buf[(size_t) pos] = x + store * fb;
            if (++pos >= (int) buf.size()) pos = 0;
            return y;
        }
    };

    struct LevelMatch     // keeps a stage as loud as its input (slow RMS, so it never pumps)
    {
        float inMs = 0.0f, outMs = 0.0f, g = 1.0f, cMs = 0.001f, cG = 0.01f;
        void prepare (double sr)
        {
            cMs = 1.0f - std::exp (-1.0f / (0.12f * (float) sr));
            cG  = 1.0f - std::exp (-1.0f / (0.03f * (float) sr));
            inMs = outMs = 0.0f; g = 1.0f;
        }
        inline float apply (float inSq, float outSq) noexcept
        {
            inMs  += cMs * (inSq  - inMs);
            outMs += cMs * (outSq - outMs);
            float target = (inMs > 1.0e-10f && outMs > 1.0e-10f) ? std::sqrt (inMs / outMs) : g;
            target = std::clamp (target, 0.1f, 4.0f);
            g += cG * (target - g);
            return g;
        }
    };

    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void set (double sr, double hz, bool high)              // Butterworth (Q = 0.7071)
        {
            const double w = 2.0 * 3.14159265358979 * hz / sr, c = std::cos (w), al = std::sin (w) / (2.0 * 0.70710678);
            const double a0 = 1.0 + al;
            if (high) { b0 = (float) ((1.0 + c) * 0.5 / a0); b1 = (float) (-(1.0 + c) / a0); }
            else      { b0 = (float) ((1.0 - c) * 0.5 / a0); b1 = (float) ((1.0 - c) / a0); }
            b2 = b0; a1 = (float) (-2.0 * c / a0); a2 = (float) ((1.0 - al) / a0); z1 = z2 = 0.0f;
        }
        void retune (double sr, double hz, bool high) { const float k1 = z1, k2 = z2; set (sr, hz, high); z1 = k1; z2 = k2; }   // keeps its state
        void reset() { z1 = z2 = 0.0f; }
        inline float process (float x) noexcept { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    };

    // 90-degree phase splitter (two allpass chains, Olli Niemitalo's coefficients): A and B differ by ~90 degrees
    // from about 20 Hz up. L = A + w*B, R = A - w*B is a true widener: left and right stay equally loud.
    struct Hilbert
    {
        struct AP2 { float c = 0.0f, x1 = 0.0f, x2 = 0.0f, y1 = 0.0f, y2 = 0.0f;
                     inline float process (float x) noexcept { const float y = c * (x + y2) - x2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; } };
        AP2 a[4], b[4];
        float aDelay = 0.0f;
        void prepare()
        {
            const float ca[4] = { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f };
            const float cb[4] = { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
            for (int i = 0; i < 4; ++i) { a[i] = AP2(); a[i].c = ca[i] * ca[i]; b[i] = AP2(); b[i].c = cb[i] * cb[i]; }
            aDelay = 0.0f;
        }
        inline void process (float x, float& outA, float& outB) noexcept
        {
            float ya = x, yb = x;
            for (auto& s : a) ya = s.process (ya);
            for (auto& s : b) yb = s.process (yb);
            outA = aDelay; aDelay = ya;              // the first chain carries the one-sample delay
            outB = yb;
        }
    };

    // DRIVE types (curves from DONK SATURAT0R): 0 SOFT 1 TUBE 2 DRIVE 3 FOLD 4 DIODE 5 FUZZ 6 DESTROY
    // 7 RECTIFY 8 TAPE 9 BITFOLD (2026-12, appended).  a = amount 0..1
    inline float fastTanhFx (float x) noexcept
    {
        x = std::clamp (x, -3.0f, 3.0f);
        const float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }
    inline float driveShape (float x, int type, float a) noexcept
    {
        switch (type)
        {
            case 0:  return fastTanhFx (x * (1.0f + 6.0f * a));                                         // SOFT: warm tanh
            case 1:  { const float f = x * (1.0f + 6.0f * a) + 0.25f * a; return 2.0f * f / (1.0f + std::abs (f)); }   // TUBE: asymmetric
            case 2:  return fastTanhFx (x * std::exp (4.145f * a));                                     // DRIVE: up to +36 dB into tanh
            case 3:  { const float f = x * (1.0f + 3.0f * a); const float t = 0.25f * f + 0.25f;        // FOLD: wavefolder
                       return 4.0f * std::abs (t - std::floor (t + 0.5f)) - 1.0f; }
            case 4:  { const float f = x * (1.0f + 3.0f * a);                                           // DIODE: one side clips
                       return f >= 0.0f ? fastTanhFx (f) : 0.35f * f / (1.0f - 0.35f * f); }
            case 5:  { const float f = x * (1.0f + 5.0f * a);                                           // FUZZ
                       return f >= 0.0f ? 1.0f - std::exp (-2.0f * f) : -(1.0f - std::exp (3.5f * f)); }
            case 6:  { const float f = x * std::exp (5.52f * a);                                        // DESTROY: up to +48 dB
                       const float hard = std::clamp (f, -1.0f, 1.0f);                                  // flat hard clip
                       const float t = 0.125f * f + 0.25f;                                              // + a fold on top
                       const float fold = 4.0f * std::abs (t - std::floor (t + 0.5f)) - 1.0f;
                       return (1.0f - 0.35f * a) * hard + 0.35f * a * fold; }
            case 7:  { const float f = x * (1.0f + 4.0f * a);                                           // RECTIFY: folds the
                       return fastTanhFx ((1.0f - a) * f + a * 1.6f * std::abs (f)); }                  // bottom up (octave-ish)
            case 8:  { const float f = x * (1.0f + 3.0f * a);                                           // TAPE: soft, round,
                       return (1.0f - 0.3f * a) * fastTanhFx (f + 0.08f * a * f * f) + 0.3f * a * f / (1.0f + std::abs (f)); }
            case 9:  { const float f = x * (1.0f + 3.0f * a); const float t = 0.25f * f + 0.25f;        // BITFOLD: a fold,
                       const float y = 4.0f * std::abs (t - std::floor (t + 0.5f)) - 1.0f;              // crushed into steps
                       const float steps = 24.0f - 20.0f * a;
                       return std::round (y * steps) / steps; }
            default: return x;
        }
    }

    // Equal-power dry / wet: 0 = all dry, 1 = all wet (nothing of the original left), no dip in the middle.
    inline void mixGains (float w, float& dry, float& wet) noexcept
    {
        w = std::clamp (w, 0.0f, 1.0f);
        dry = std::cos (w * 1.5707963f);
        wet = std::sin (w * 1.5707963f);
    }

    // REVERB: 8-line feedback delay network (Householder matrix), input diffusion, slowly modulated lines (no metallic
    // ringing), damping in the loop, low cut on the input. ROOM / PLATE / HALL change line lengths, diffusion and
    // modulation. Line lengths glide when SIZE or MODE move. Output is normalised so a long DECAY isn't louder.
    struct Verb
    {
        static constexpr int N = 8, ND = 4;
        bool linesOn = false;
        void allocateLines() { for (int i = 0; i < N; ++i) line[i].prepare ((int) (0.45f * sr)); linesOn = true; }
        void prepare (double sampleRate)
        {
            sr = (float) sampleRate;
            if (linesOn) allocateLines();                               // RAM: only once the REVERB was ever in the chain
            for (int i = 0; i < N; ++i)
            {
                len[i].prepare (sampleRate, 0.25f); len[i].snap (0.05f * sr);
                lfoPh[i] = (float) i / (float) N;
                lfoInc[i] = (0.21f + 0.097f * (float) i) / sr;
            }
            for (int k = 0; k < ND; ++k) { diff[k].prepare ((int) (0.04f * sr)); dLen[k].prepare (sampleRate, 0.25f); dLen[k].snap (0.005f * sr); }
            hp.reset();
            gatePeakFall = std::exp (-1.0f / (0.5f * sr));        // GATED: what counts as a hit, relative to the last ~0.5 s
            gateAtk = 1.0f - std::exp (-1.0f / (0.002f * sr));
            gateRel = 1.0f - std::exp (-1.0f / (0.025f * sr));
            curLowCut = -1.0f;                                    // filters are recalculated for this sample rate
            set (1, 0.5f, 1.5f, 0.4f, 120.0f);
            snapNow();
            clear();
        }
        void snapNow()                                            // jump to the set size (no glide): fresh copies, exports
        {
            for (int i = 0; i < N; ++i) len[i].snap (len[i].target);
            for (int k = 0; k < ND; ++k) dLen[k].snap (dLen[k].target);
        }
        void clear()
        {
            for (auto& l : line) l.clear();
            for (auto& d : diff) d.clear();
            for (auto& f : damp) f.y = 0.0f;
            hp.reset();
            for (auto& c : chirp) c.z = 0.0f;
            gateG = gatePeak = gateLast = 0.0f; gateLeft = 0;
        }
        void set (int mode, float size, float decaySec, float dampAmt, float lowCutHz)
        {
            static constexpr float baseMs[N]  = { 31.1f, 37.9f, 43.7f, 49.3f, 56.9f, 63.7f, 71.3f, 79.9f };
            static constexpr float diffMs[ND] = { 4.77f, 3.59f, 12.73f, 9.31f };
            mode = std::clamp (mode, 0, 4);                         // 0 ROOM 1 PLATE 2 HALL 3 SPRING 4 GATED (3 / 4 added 2026-12)
            curMode = mode;
            size = std::clamp (size, 0.0f, 1.0f);
            const float lo[5] = { 0.30f, 0.55f, 1.00f, 0.14f, 0.60f }, hi[5] = { 0.75f, 1.05f, 2.20f, 0.34f, 1.15f };
            const float scale = lo[mode] + (hi[mode] - lo[mode]) * size;
            const float dScale[5] = { 0.6f, 1.0f, 1.45f, 0.4f, 1.0f }, dG[5] = { 0.62f, 0.75f, 0.68f, 0.7f, 0.75f };
            const float modMs[5] = { 0.12f, 0.25f, 0.55f, 1.1f, 0.25f };
            const float dampMul[5] = { 0.9f, 1.35f, 0.8f, 1.7f, 1.2f };
            diffG = dG[mode];
            modDepth = modMs[mode] * 0.001f * sr;
            float t60 = std::max (0.1f, decaySec);
            if (mode == 4)                                          // GATED: a big tail, chopped off by the gate
            {
                gateHold = (int) (std::clamp (0.12f + 0.25f * decaySec, 0.12f, 0.7f) * sr);
                t60 = std::max (t60, 2.5f);
            }
            float g2 = 0.0f;
            for (int i = 0; i < N; ++i)
            {
                const float samples = baseMs[i] * scale * 0.001f * sr;
                len[i].set (samples);
                g[i] = std::pow (10.0f, -3.0f * (samples / sr) / t60);
                g2 += g[i] * g[i];
            }
            for (int k = 0; k < ND; ++k) dLen[k].set (diffMs[k] * dScale[mode] * 0.001f * sr);
            const float hz = std::min (0.45f * sr, 20000.0f * std::exp2 (-std::clamp (dampAmt, 0.0f, 1.0f) * 4.5f) * dampMul[mode]);
            for (auto& f : damp) f.setHz (sr, hz);
            if (lowCutHz != curLowCut) { hp.set (EqBand::HighPass, sr, std::clamp (lowCutHz, 20.0f, 2000.0f), 0.0, 0.7071); curLowCut = lowCutHz; }
            norm = 1.15f * std::sqrt (std::max (0.02f, 1.0f - g2 / (float) N));
        }
        inline void process (float in, float& outL, float& outR) noexcept
        {
            float x = hp.process (in);
            if (curMode == 3)                                             // SPRING: a chain of allpasses smears the highs
                for (auto& c : chirp)                                     // later than the lows (the "boing" chirp)
                {
                    const float y = c.a * x + c.z;
                    c.z = x - c.a * y;
                    x = y;
                }
            for (int k = 0; k < ND; ++k)                                  // input diffusion: a cloud, not echoes
            {
                const float v = diff[k].read (dLen[k].next() - 1.0f);
                const float y = v - diffG * x;
                diff[k].push (x + diffG * y);
                x = y;
            }
            float o[N], sum = 0.0f;
            for (int i = 0; i < N; ++i)
            {
                lfoPh[i] += lfoInc[i];
                if (lfoPh[i] >= 1.0f) lfoPh[i] -= 1.0f;
                o[i] = line[i].read (len[i].next() + modDepth * (1.0f + std::sin (kTwoPi * lfoPh[i])) - 1.0f);
                sum += o[i];
            }
            const float h = sum * (2.0f / (float) N);                    // Householder reflection: lossless mixing
            static constexpr float inSign[N] = { 1, 1, -1, 1, -1, -1, 1, -1 };
            const float xin = x * 0.35355339f;                          // 1 / sqrt (8)
            for (int i = 0; i < N; ++i)
                line[i].push (damp[i].process ((o[i] - h) * g[i]) + xin * inSign[i]);
            outL = norm * (o[0] - o[1] + o[2] - o[3] + o[4] - o[5] + o[6] - o[7]) * 0.5f;
            outR = norm * (o[0] + o[1] - o[2] - o[3] + o[4] + o[5] - o[6] - o[7]) * 0.5f;
            if (curMode == 4)                                             // GATED: opens on each hit, holds, slams shut
            {
                const float a = std::abs (in);
                gatePeak = std::max (a, gatePeak * gatePeakFall);
                if (a > 1.0e-4f && a >= 0.5f * gatePeak && a > gateLast * 1.5f) gateLeft = gateHold;   // a new hit
                gateLast = a;
                const float target = gateLeft > 0 ? 1.0f : 0.0f;
                if (gateLeft > 0) --gateLeft;
                gateG += (target > gateG ? gateAtk : gateRel) * (target - gateG);
                outL *= gateG; outR *= gateG;
            }
        }
        struct ChirpAP { float a = -0.62f, z = 0.0f; };
        ChirpAP chirp[12];
        int curMode = 1, gateHold = 9600, gateLeft = 0;
        float gateG = 0.0f, gatePeak = 0.0f, gateLast = 0.0f, gatePeakFall = 0.9999f, gateAtk = 0.05f, gateRel = 0.004f;

        float sr = 48000.0f, diffG = 0.7f, modDepth = 0.0f, norm = 1.0f, curLowCut = -1.0f;
        DelayLine line[N], diff[ND];
        Smooth len[N], dLen[ND];
        OnePoleLP damp[N];
        float g[N] {}, lfoPh[N] {}, lfoInc[N] {};
        EqBand hp;
    };

    class Fx
    {
    public:
        void prepare (double sampleRate)
        {
            sr = (float) sampleRate;
            for (auto* s : smoothList()) { s->prepare (sampleRate); s->snap (s->target); }
            sPre.prepare (sampleRate, 0.1f);                          // slower: moving delay times glide instead of clicking
            sDlyT.prepare (sampleRate, 0.15f);
            sHaasT.prepare (sampleRate, 0.15f);
            preBuf.assign ((size_t) (0.12f * sr) + 4, 0.0f);
            preW = 0;
            for (auto& b : xLow)  b.set (sampleRate, (double) monoHzNow, false);
            for (auto& b : xHigh) b.set (sampleRate, (double) monoHzNow, true);
            sideHilbert.prepare();
            hilbert.prepare();
            stHilbert.prepare();
            haasHilbert.prepare();
            haasLine.prepare ((int) (0.035f * sr));
            // RAM: the big DELAY / REVERB buffers exist only once that module has been in the chain (ensureBuffers)
            bool wantDly = dlyReady.load (std::memory_order_relaxed), wantVerb = verbReady.load (std::memory_order_relaxed);
            for (int k = 0; k < std::clamp (prm.chainLen, 0, kNumFxModules); ++k) { wantDly |= prm.chain[k] == 4; wantVerb |= prm.chain[k] == 6; }
            verb.linesOn = wantVerb;
            verb.prepare (sampleRate);
            verbReady.store (wantVerb, std::memory_order_release);
            verb.set (prm.verbMode, prm.size, prm.verbDecay, prm.damp, prm.verbLowCut);   // your settings, right away
            verb.snapNow();
            widthMatch.prepare (sampleRate);
            for (auto& b : eqL) b.reset();
            for (auto& b : eqR) b.reset();
            eqCount = 0;
            compEnv = 0.0f;
            compLm.prepare (sampleRate);
            driveLm.prepare (sampleRate);
            for (auto& dc : driveDc) dc.prepare (sampleRate);
            for (auto& hp : destroyHp) hp.prepare (sampleRate, 150.0f);
            for (auto& lp : driveLp) lp.y = 0.0f;
            driveCur = driveOld = 0; driveFade = 0; driveFadeLen = std::max (1, (int) (0.02f * sr));
            for (auto& c : chorusLine) c.prepare ((int) (0.05f * sr));
            chorusPh = 0.0f;
            if (wantDly) for (auto& d : dly) d.prepare ((int) (2.2f * sr));
            else         for (auto& d : dly) d.buf.clear();
            dlyReady.store (wantDly, std::memory_order_release);
            {
                const float apMs[4] = { 11.3f, 17.9f, 13.1f, 19.7f };
                for (int k = 0; k < 4; ++k) smearAp[k].prepare ((int) (apMs[k] * 0.001f * sr), 0.6f);
                smearPh = 0.0f;
            }
            for (auto& h : dlyHp) h.prepare (sampleRate, 120.0f);
            dlyFbL = dlyFbR = 0.0f; duckEnv = 0.0f; dlyModeCur = 0; verbDuckEnv = 0.0f;
            duckAtk = std::exp (-1.0f / (0.005f * sr)); duckRel = std::exp (-1.0f / (0.25f * sr));
            vDuckAtk = std::exp (-1.0f / (0.01f * sr));
            verbActive = chorusActive = delayActive = false;
            copyChain();
            orderGain = 1.0f; orderState = 0; orderStep = 1.0f / (0.01f * sr);
            for (auto& c : flLine) c.prepare ((int) (0.02f * sr));
            for (auto& h : fsHilbert) h.prepare();
            for (auto& c : combLine) c.prepare ((int) (0.05f * sr));
            combZ[0] = combZ[1] = 0.0f; combPer = combPerTarget = 0.01f * sr;
            shpLm.prepare (sampleRate);
            for (auto& dc : shpDc) dc.prepare (sampleRate);
            clearNewModules (true);
            for (int c = 0; c < 2; ++c)
                for (int st = 0; st < 2; ++st)
                {
                    ottLo[c][st].set (sampleRate, 88.0, false);  ottLoH[c][st].set (sampleRate, 88.0, true);
                    ottMid[c][st].set (sampleRate, 2500.0, false); ottHi[c][st].set (sampleRate, 2500.0, true);
                }
            for (auto& e : ottEnv) e = 0.0f;
            sFxOn.prepare (sampleRate, 0.02f); sFxOn.snap (prm.fxOn ? 1.0f : 0.0f);
            fxNeedsClear = false;
            limG = 1.0f; limRel = 1.0f - std::exp (-1.0f / (0.08f * sr));
            tail = 0;
        }

        void setParams (const FxParams& p) noexcept
        {
            prm = p;
            sEqOn.set (p.eqOn ? 1.0f : 0.0f);
            sLowCut.set (std::clamp (p.lowCut, 20.0f, 300.0f)); sLowDb.set (p.lowDb); sMidHz.set (p.midHz); sMidDb.set (p.midDb); sHighDb.set (p.highDb);
            sCompOn.set (p.compOn ? 1.0f : 0.0f);
            sFxOn.set (p.fxOn ? 1.0f : 0.0f);
            sThr.set (p.thrDb); sRatio.set (std::max (1.0f, p.ratio)); sCompMix.set (p.compMix);
            atkCoef = std::exp (-1.0f / (std::max (0.05f, p.atkMs) * 0.001f * sr));
            relCoef = std::exp (-1.0f / (std::max (5.0f, p.relMs) * 0.001f * sr));
            sDriveOn.set (p.driveOn ? 1.0f : 0.0f);
            sDrive.set (std::clamp (p.drive, 0.0f, 1.0f)); sDriveMix.set (p.driveMix);
            sDriveTone.set (2000.0f * std::exp2 (std::clamp (p.driveTone, 0.0f, 1.0f) * 3.32f));   // 2 kHz .. 20 kHz
            driveType = std::clamp (p.driveType, 0, 9);
            sChOn.set (p.chorusOn ? 1.0f : 0.0f);
            sChRate.set (p.chRate); sChDepth.set (p.chDepth); sChMix.set (p.chMix);
            sDlyOn.set (p.delayOn ? 1.0f : 0.0f);
            sDlyT.set (std::clamp (p.dlySec, 0.001f, 2.0f) * sr); sDlyFb.set (std::clamp (p.dlyFb, 0.0f, 0.95f)); sDlyMix.set (p.dlyMix);
            sDuck.set (std::clamp (p.dlyDuck, 0.0f, 1.0f));
            const float toneHz = 1000.0f * std::exp2 (p.dlyTone * 4.0f);     // 1 kHz .. 16 kHz
            dlyLp[0].setHz (sr, toneHz); dlyLp[1].setHz (sr, toneHz);
            {   // WIDTH's MONO BELOW: move the crossover only when it really changed (glides a bit per block, no zipper)
                const float mh = std::clamp (p.monoHz, 60.0f, 300.0f);
                if (std::abs (mh - monoHzNow) > 0.05f)
                {
                    monoHzNow += (mh - monoHzNow) * (std::abs (mh - monoHzNow) < 1.0f ? 1.0f : 0.35f);
                    for (auto& b : xLow)  b.retune (sr, (double) monoHzNow, false);
                    for (auto& b : xHigh) b.retune (sr, (double) monoHzNow, true);
                }
            }
            sWidth.set (p.width); sHaas.set (std::clamp (p.haasMix, 0.0f, 1.0f)); sHaasT.set (std::clamp (p.haasMs, 1.0f, 30.0f) * 0.001f * sr);
            sVerb.set (p.reverb); sVDuck.set (std::clamp (p.verbDuck, 0.0f, 1.0f));
            sPre.set (std::clamp (p.preMs, 0.0f, 100.0f)); sClip.set (p.clip); sOut.set (p.outGain);
            verb.set (p.verbMode, p.size, p.verbDecay, p.damp, p.verbLowCut);
            sPhOn.set (p.phOn ? 1.0f : 0.0f); sPhMix.set (p.phMix);
            sFlOn.set (p.flOn ? 1.0f : 0.0f); sFlMix.set (p.flMix);
            sBcOn.set (p.bcOn ? 1.0f : 0.0f); sBcMix.set (p.bcMix);
            sTrOn.set (p.trOn ? 1.0f : 0.0f);
            sFsOn.set (p.fsOn ? 1.0f : 0.0f);
            sCombOn.set (p.combOn ? 1.0f : 0.0f); sCombMix.set (std::clamp (p.combMix, 0.0f, 1.0f)); sCombFb.set (std::clamp (p.combFb, 0.0f, 0.95f));
            {   // COMB: tuned to the note playing (+ TUNE semitones); the period glides, never jumps
                const float hz = std::clamp (p.combHz * std::exp2 (p.combTune / 12.0f), 20.0f, 4000.0f);
                combPerTarget = std::min (sr / hz, 0.05f * sr - 4.0f);
                combDampA = 1.0f - 0.9f * std::clamp (p.combDamp, 0.0f, 1.0f);
            }
            sShpOn.set (p.shpOn ? 1.0f : 0.0f); sShpDrive.set (std::clamp (p.shpDrive, 0.0f, 1.0f)); sShpMix.set (std::clamp (p.shpMix, 0.0f, 1.0f));
            trFa = std::exp (-1.0f / (0.0005f * sr)); trFr = std::exp (-1.0f / (0.06f * sr));
            // slow detector lets go much later than the fast one: in the tail it stays above it, so SUSTAIN has a tail to work on
            trSa = std::exp (-1.0f / (0.025f * sr));  trSr = std::exp (-1.0f / (0.3f * sr));
            {   // OTT TIME: 0 = fast (0.3 ms / 25 ms) .. 1 = slow (10 ms / 400 ms)
                const float t = std::clamp (p.ottTime, 0.0f, 1.0f);
                ottAtk = std::exp (-1.0f / ((0.3f + 9.7f * t * t) * 0.001f * sr));
                ottRel = std::exp (-1.0f / ((25.0f + 375.0f * t * t) * 0.001f * sr));
            }
            // reverb DUCK swells back in a time that follows DECAY: short tails come back fast, long ones slowly
            vDuckRel = std::exp (-1.0f / (std::clamp (0.25f * p.verbDecay, 0.08f, 1.5f) * sr));
        }

        // jump to the current settings at once: no glides, no module fades, the new chain switched without the fade
        bool isIdle() const noexcept { return idle; }
        void flush() noexcept                                     // every tail gone at once (only under a fade-out), new settings in
        {
            clearState();
            snapNow();
            tail = 0;
            idle = true;
        }

        void snapNow() noexcept
        {
            for (auto* s : smoothList()) s->snap (s->target);
            sFxOn.snap (sFxOn.target);
            if (! sameOrder()) { clearNewModules (false); copyChain(); }
            orderGain = 1.0f; orderState = 0;
            driveCur = driveType; driveFade = 0;
            verb.snapNow();
        }

        // inputHadSound = the synth produced anything this block. Returns false if the output is all zeros.
        // a new note starts at sample s of the next process() block: TRANSIENT starts from scratch there,
        // exactly like a note rendered from silence (DRAG.wav) - live and WAV get the same punch
        void noteAt (int s) noexcept { if (numHits < (int) hits.size()) hits[(size_t) numHits++] = s; }

        // RAM: make the DELAY / REVERB buffers when that module joins the chain. Message thread (or wherever the chain
        // is changed), never the audio thread; the audio thread skips the module until its flag says ready.
        void ensureBuffers (bool wantDelay, bool wantVerb)
        {
            if (wantDelay && ! dlyReady.load (std::memory_order_acquire))
            {
                for (auto& d : dly) d.prepare ((int) (2.2f * sr));
                dlyReady.store (true, std::memory_order_release);
            }
            if (wantVerb && ! verbReady.load (std::memory_order_acquire))
            {
                verb.allocateLines();
                verbReady.store (true, std::memory_order_release);
            }
        }

        bool process (float* L, float* R, int n, bool inputHadSound) noexcept
        {
            int hitIdx = 0;
            struct ClearHits { int& n; ~ClearHits() { n = 0; } } clearHits { numHits };   // used up by the end of the block
            if (inputHadSound) tail = (int) (6.0f * sr);
            else if (tail <= 0)
            {
                for (auto* s : smoothList()) s->snap (s->target);
                sFxOn.snap (sFxOn.target);                                // (not in the list) else the first note after a
                                                                          // load / FX toggle faded the FX in over 20 ms
                if (! idle) { clearState(); idle = true; }               // nothing stale left in any delay line
                copyChain();                                              // silent: a new chain can switch at once
                orderGain = 1.0f; orderState = 0;
                return false;
            }
            else tail -= n;
            idle = false;
            float outPk = 0.0f;                                           // keeps long reverb / delay tails alive

            for (int i = 0; i < n; ++i)
            {
                while (hitIdx < numHits && hits[(size_t) hitIdx] <= i) { trFast = trSlow = 0.0f; ++hitIdx; }
                // a new FX order: fade out (10 ms), switch, fade in (10 ms): never clicks
                if (orderState == 0 && ! sameOrder()) orderState = 1;
                if (orderState == 1)
                {
                    orderGain -= orderStep;
                    if (orderGain <= 0.0f) { orderGain = 0.0f; clearNewModules (false); copyChain(); orderState = 2; }
                }
                else if (orderState == 2)
                {
                    orderGain += orderStep;
                    if (orderGain >= 1.0f) { orderGain = 1.0f; orderState = 0; }
                }

                float l = L[i], r = R != nullptr ? R[i] : L[i];       // the synth is mono, unless UNISON spreads it
                const float dryL = l, dryR = r;
                const float fxAmt = sFxOn.next();
                if (fxAmt <= 0.0f && sFxOn.target <= 0.0f) fxNeedsClear = true;   // bypassed: skip the chain
                else
                {
                if (fxNeedsClear) { clearState(); fxNeedsClear = false; }
                for (int k = 0; k < chainLen; ++k)
                {
                    switch (chain[k])
                    {
                        case 0:  doEq (l, r); break;
                        case 1:  doComp (l, r); break;
                        case 2:  doDrive (l, r); break;
                        case 3:  doChorus (l, r); break;
                        case 4:  doDelay (l, r); break;
                        case 5:  doWidth (l, r); break;
                        case 6:  doReverb (l, r); break;
                        case 7:  doClip (l, r); break;
                        case 8:  doPhaser (l, r); break;
                        case 9:  doFlanger (l, r); break;
                        case 10: doCrush (l, r); break;
                        case 11: doTransient (l, r); break;
                        case 12: doShift (l, r); break;
                        case 13: doComb (l, r); break;
                        default: doShaper (l, r); break;
                    }
                }
                }
                l = dryL + fxAmt * (l - dryL);                        // FX ON / OFF crossfade
                r = dryR + fxAmt * (r - dryR);
                const float out = sOut.next() * orderGain * prm.makeup;
                l *= out; r *= out;
                if (prm.limiter)                                      // safety limiter: never over -0.3 dBFS
                {
                    constexpr float ceil = 0.96605f;
                    const float a = std::max (std::abs (l), std::abs (r));
                    const float gt = a > ceil ? ceil / a : 1.0f;
                    if (gt < limG) limG = gt;
                    else           limG += (gt - limG) * limRel;
                    l *= limG; r *= limG;
                }
                L[i] = l;
                if (R != nullptr) R[i] = r;
                outPk = std::max (outPk, std::max (std::abs (l), std::abs (r)));
            }
            // a long REVERB DECAY or high delay FEEDBACK can ring past the 6 s: never cut a tail that is still audible
            if (outPk > 3.0e-5f) tail = std::max (tail, (int) (0.25f * sr));
            return true;
        }

    private:
        bool sameOrder() const noexcept
        {
            if (chainLen != std::clamp (prm.chainLen, 0, kNumFxModules)) return false;
            for (int k = 0; k < chainLen; ++k) if (chain[k] != prm.chain[k]) return false;
            return true;
        }
        void copyChain() noexcept
        {
            chainLen = std::clamp (prm.chainLen, 0, kNumFxModules);
            for (int k = 0; k < chainLen; ++k) chain[k] = std::clamp (prm.chain[k], 0, kNumFxModules - 1);
        }
        // modules that join the chain start clean (no stale delay lines / filter states)
        void clearNewModules (bool all) noexcept
        {
            for (int k = 0; k < std::clamp (prm.chainLen, 0, kNumFxModules); ++k)
            {
                const int m = prm.chain[k];
                bool was = false;
                for (int j = 0; j < chainLen; ++j) if (chain[j] == m) was = true;
                if (all || ! was) clearModule (m);
            }
        }
        void clearModule (int m) noexcept
        {
            switch (m)
            {
                case 0:  for (auto& b : eqL) b.reset(); for (auto& b : eqR) b.reset(); eqCount = 0; break;
                case 1:  compEnv = 0.0f; for (auto& e : ottEnv) e = 0.0f;
                         for (auto& c : ottLo) for (auto& b : c) b.reset(); for (auto& c : ottLoH) for (auto& b : c) b.reset();
                         for (auto& c : ottMid) for (auto& b : c) b.reset(); for (auto& c : ottHi) for (auto& b : c) b.reset(); break;
                case 2:  for (auto& dc : driveDc) dc.x = dc.y = 0.0f; driveLp[0].y = driveLp[1].y = 0.0f; destroyHp[0].x1 = destroyHp[0].y1 = destroyHp[1].x1 = destroyHp[1].y1 = 0.0f; break;
                case 3:  for (auto& c : chorusLine) c.clear(); chorusActive = false; break;
                case 4:  if (dlyReady.load (std::memory_order_acquire)) for (auto& d2 : dly) d2.clear();
                         dlyFbL = dlyFbR = 0.0f; delayActive = false; break;
                case 5:  haasLine.clear(); for (auto& b : xLow) b.reset(); for (auto& b : xHigh) b.reset();
                         hilbert.prepare(); sideHilbert.prepare(); stHilbert.prepare(); haasHilbert.prepare(); break;
                case 6:  if (verbReady.load (std::memory_order_acquire)) verb.clear();
                         std::fill (preBuf.begin(), preBuf.end(), 0.0f); verbActive = false; break;
                case 8:  for (auto& c : phZ) for (auto& z : c) z = 0.0f; phLast[0] = phLast[1] = 0.0f; break;
                case 9:  for (auto& c : flLine) c.clear(); flLast[0] = flLast[1] = 0.0f; break;
                case 10: bcHold[0] = bcHold[1] = 0.0f; bcPh = 1.0f; break;
                case 11: trFast = trSlow = 0.0f; break;
                case 12: for (auto& h : fsHilbert) h.prepare(); break;
                case 13: for (auto& c : combLine) c.clear(); combZ[0] = combZ[1] = 0.0f; break;
                case 14: shpLm.prepare (sr); for (auto& dc : shpDc) dc.x = dc.y = 0.0f; break;
                default: break;
            }
        }

        // ---- EQ (coefficients follow the smoothed knobs every 32 samples; L and R share them)
        inline void doEq (float& l, float& r) noexcept
        {
            const float eqOn = sEqOn.next();
            const float lowCut = sLowCut.next(), lowDb = sLowDb.next(), midHz = sMidHz.next(), midDb = sMidDb.next(), highDb = sHighDb.next();
            if (eqOn > 0.0f)
            {
                if (eqCount-- <= 0)
                {
                    eqCount = 32;
                    eqL[0].set (EqBand::HighPass, sr, lowCut, 0.0, 0.7071);
                    eqL[1].set (EqBand::LowShelf, sr, 120.0, lowDb, 0.7071);
                    eqL[2].set (EqBand::Bell, sr, midHz, midDb, 0.9);
                    eqL[3].set (EqBand::HighShelf, sr, 5000.0, highDb, 0.7071);
                    for (int k = 0; k < 4; ++k)
                    {
                        eqR[k].b0 = eqL[k].b0; eqR[k].b1 = eqL[k].b1; eqR[k].b2 = eqL[k].b2;
                        eqR[k].a1 = eqL[k].a1; eqR[k].a2 = eqL[k].a2;
                    }
                }
                float el = l, er = r;
                for (auto& b : eqL) el = b.process (el);
                for (auto& b : eqR) er = b.process (er);
                l += eqOn * (el - l);
                r += eqOn * (er - r);
            }
            else { for (auto& b : eqL) b.reset(); for (auto& b : eqR) b.reset(); eqCount = 0; }
        }

        // ---- COMP (stereo-linked, level-matched, MIX = dry / wet)
        inline void doComp (float& l, float& r) noexcept
        {
            const float compOn = sCompOn.next(), thr = sThr.next(), ratio = sRatio.next(), cmix = sCompMix.next();
            if (compOn > 0.0f && prm.compMode == 1)
            {
                // OTT: 3 bands (88 Hz / 2.5 kHz). Each is pushed down hard above -24 dB (DOWNWARD, up to ~30:1) and
                // lifted from below -36 dB (UPWARD, up to +24 dB). Band levels + OUT, DEPTH = how much of it you hear.
                float bl[3], br[3];
                split3 (l, 0, bl);
                split3 (r, 1, br);
                const float bandG[3] = { prm.ottLow, prm.ottMid, prm.ottHigh };
                const float downR = 1.0f + 30.0f * std::clamp (prm.ottDown, 0.0f, 1.0f), up = std::clamp (prm.ottUp, 0.0f, 1.0f);
                float cl = 0.0f, cr = 0.0f;
                for (int b = 0; b < 3; ++b)
                {
                    const float a = std::max (std::abs (bl[b]), std::abs (br[b]));
                    ottEnv[b] = a > ottEnv[b] ? ottAtk * ottEnv[b] + (1.0f - ottAtk) * a : ottRel * ottEnv[b] + (1.0f - ottRel) * a;
                    const float lvl = 20.0f * std::log10 (std::max (ottEnv[b], 1.0e-6f));
                    float gDb = 0.0f;
                    if (lvl > -24.0f) gDb -= (lvl + 24.0f) * (1.0f - 1.0f / downR);
                    if (lvl < -36.0f && lvl > -80.0f) gDb += std::min (24.0f, (-36.0f - lvl) * 0.8f * up);
                    const float g = std::pow (10.0f, gDb / 20.0f) * bandG[b];
                    cl += bl[b] * g; cr += br[b] * g;
                }
                cl *= prm.ottOut; cr *= prm.ottOut;
                const float w = compOn * std::clamp (prm.ottDepth, 0.0f, 1.0f);
                l += w * (cl - l);
                r += w * (cr - r);
            }
            else if (compOn > 0.0f)
            {
                const float a = std::max (std::abs (l), std::abs (r));
                compEnv = a > compEnv ? atkCoef * compEnv + (1.0f - atkCoef) * a : relCoef * compEnv + (1.0f - relCoef) * a;
                const float lvl = 20.0f * std::log10 (std::max (compEnv, 1.0e-6f));
                const float over = lvl - thr;
                const float grDb = over > 0.0f ? over * (1.0f - 1.0f / ratio) : 0.0f;
                const float gr = std::pow (10.0f, -grDb / 20.0f);
                float cl = l * gr, cr = r * gr;
                const float lm = compLm.apply (l * l + r * r, cl * cl + cr * cr);   // it squashes, it doesn't get louder
                cl *= lm; cr *= lm;
                const float w = compOn * cmix;
                l += w * (cl - l);
                r += w * (cr - r);
            }
            else { compEnv = 0.0f; for (auto& e : ottEnv) e = 0.0f; compLm.inMs = compLm.outMs = 0.0f; compLm.g = 1.0f; }
        }

        // Linkwitz-Riley 3-band split (88 Hz / 2.5 kHz); the bands add back up flat
        inline void split3 (float x, int c, float* out) noexcept
        {
            float lo = x, rest = x;
            for (auto& b : ottLo[c])  lo = b.process (lo);
            for (auto& b : ottLoH[c]) rest = b.process (rest);
            float mid = rest, hi = rest;
            for (auto& b : ottMid[c]) mid = b.process (mid);
            for (auto& b : ottHi[c])  hi = b.process (hi);
            out[0] = lo; out[1] = mid; out[2] = hi;                   // LR4: low + high pass add up flat (no flip needed)
        }

        // ---- DRIVE (distortion / saturation, level-matched, type changes crossfaded, MIX = dry / wet)
        inline float shapeNow (float x, float xd, float amt, float t) noexcept        // xd: the low-trimmed input DESTROY uses
        {
            float y = driveShape (driveCur == 6 ? xd : x, driveCur, amt) - driveShape (0.0f, driveCur, amt);   // no static offset
            if (driveFade > 0)
                y = (driveShape (driveOld == 6 ? xd : x, driveOld, amt) - driveShape (0.0f, driveOld, amt)) * (1.0f - t) + y * t;
            return y;
        }
        inline void doDrive (float& l, float& r) noexcept
        {
            const float dOn = sDriveOn.next(), dAmt = sDrive.next(), dMix = sDriveMix.next(), dTone = sDriveTone.next();
            if (dOn > 0.0f)
            {
                if (driveType != driveCur && driveFade == 0) { driveOld = driveCur; driveCur = driveType; driveFade = driveFadeLen; }
                const float t = driveFade > 0 ? 1.0f - (float) driveFade / (float) driveFadeLen : 1.0f;
                // DESTROY gets a little high-pass first: the lows don't turn to mush, the click and TONE cut through
                const float xdl = 0.3f * l + 0.7f * destroyHp[0].process (l), xdr = 0.3f * r + 0.7f * destroyHp[1].process (r);
                float yl = shapeNow (l, xdl, dAmt, t), yr = shapeNow (r, xdr, dAmt, t);
                if (driveFade > 0) --driveFade;
                yl = driveDc[0].process (yl); yr = driveDc[1].process (yr);               // asymmetric types make DC
                if (++driveToneCount >= 32) { driveToneCount = 0; driveLp[0].setHz (sr, dTone); driveLp[1].setHz (sr, dTone); }
                yl = driveLp[0].process (yl); yr = driveLp[1].process (yr);
                const float g = driveLm.apply (l * l + r * r, yl * yl + yr * yr);          // as loud as it went in
                const float w = dOn * dMix;
                l += w * (yl * g - l);
                r += w * (yr * g - r);
            }
            else
            {
                driveCur = driveType; driveFade = 0;
                for (auto& dc : driveDc) dc.x = dc.y = 0.0f;
                driveLp[0].y = l; driveLp[1].y = r;
                driveLm.inMs = driveLm.outMs = 0.0f; driveLm.g = 1.0f;
            }
        }

        // ---- CHORUS (MIX = true dry / wet)
        inline void doChorus (float& l, float& r) noexcept
        {
            const float chOn = sChOn.next(), chRate = sChRate.next(), chDepth = sChDepth.next(), chMix = sChMix.next();
            chorusLine[0].push (l);                                       // always fed: switching on never reads silence
            chorusLine[1].push (r);
            if (chOn > 0.0f || chorusActive)
            {
                chorusActive = true;
                chorusPh += chRate / sr;
                if (chorusPh >= 1.0f) chorusPh -= 1.0f;
                const float base = 0.008f * sr, dep = 0.006f * sr * chDepth;
                const float wl = chorusLine[0].read (base + dep * (0.5f + 0.5f * std::sin (kTwoPi * chorusPh)));
                const float wr = chorusLine[1].read (base + dep * (0.5f + 0.5f * std::sin (kTwoPi * chorusPh + 1.5708f)));
                float dg, wg;
                mixGains (chOn * chMix, dg, wg);
                l = l * dg + wl * wg;
                r = r * dg + wr * wg;
                if (chOn <= 0.0f && sChOn.target <= 0.0f) chorusActive = false;
            }
        }

        // ---- DELAY: STEREO / PING PONG / MONO, filtered feedback, ducking, MIX = true dry / wet
        inline void doDelay (float& l, float& r) noexcept
        {
            if (! dlyReady.load (std::memory_order_acquire)) return;     // buffers still being made (a few ms after adding)
            const float dOn = sDlyOn.next(), dT = sDlyT.next(), dFb = sDlyFb.next(), dMix = sDlyMix.next(), duck = sDuck.next();
            {
                const float a = 0.5f * std::abs (l + r);                  // ducking follows what goes in
                duckEnv = a + (a > duckEnv ? duckAtk : duckRel) * (duckEnv - a);
            }
            if (dOn > 0.0f || delayActive)
            {
                const int mode = std::clamp (prm.dlyMode, 0, 4);
                if (! delayActive || mode != dlyModeCur)
                {
                    for (auto& d : dly) d.clear();
                    for (auto& a : smearAp) a.clear();
                    dlyFbL = dlyFbR = 0.0f; delayActive = true; dlyModeCur = mode;
                }
                const float mono = 0.5f * (l + r);
                float el, er;
                if (mode == 1)                                            // PING PONG: echoes bounce left, right, left...
                {
                    dlyFbL = dlyHp[0].process (dlyLp[0].process (dly[0].read (dT - 1.0f)));
                    dlyFbR = dlyHp[1].process (dlyLp[1].process (dly[1].read (dT - 1.0f)));
                    dly[0].push (mono * dOn + dlyFbR * dFb);
                    dly[1].push (dlyFbL * dFb);
                    el = dlyFbL; er = dlyFbR;
                }
                else if (mode == 2)                                       // MONO: one echo line, centred
                {
                    dlyFbL = dlyHp[0].process (dlyLp[0].process (dly[0].read (dT - 1.0f)));
                    dly[0].push (mono * dOn + dlyFbL * dFb);
                    el = er = dlyFbL;
                }
                else if (mode == 3)                                       // SLAPBACK: one short echo (rockabilly / dub)
                {
                    const float t = std::clamp (dT * 0.5f, 0.04f * sr, 0.13f * sr);
                    dlyFbL = dlyHp[0].process (dlyLp[0].process (dly[0].read (t - 1.0f)));
                    dlyFbR = dlyHp[1].process (dlyLp[1].process (dly[1].read (t * 1.04f - 1.0f)));
                    dly[0].push (l * dOn + dlyFbL * dFb * 0.3f);
                    dly[1].push (r * dOn + dlyFbR * dFb * 0.3f);
                    el = dlyFbL; er = dlyFbR;
                }
                else if (mode == 4)                                       // SMEAR: wobbling, diffused echoes that blur
                {                                                         // into a wash (a reverse-ish swell)
                    smearPh += 0.37f / sr;
                    if (smearPh >= 1.0f) smearPh -= 1.0f;
                    const float wob = 0.004f * sr * (1.0f + std::sin (kTwoPi * smearPh));
                    dlyFbL = dlyHp[0].process (dlyLp[0].process (dly[0].read (dT + wob - 1.0f)));
                    dlyFbR = dlyHp[1].process (dlyLp[1].process (dly[1].read (dT * 1.06f + (0.008f * sr - wob) - 1.0f)));
                    const float dl = smearAp[1].process (smearAp[0].process (dlyFbL));
                    const float dr = smearAp[3].process (smearAp[2].process (dlyFbR));
                    dly[0].push (l * dOn + dr * dFb);                    // cross-fed: the smear spreads across
                    dly[1].push (r * dOn + dl * dFb);
                    el = 0.6f * dlyFbL + 0.4f * dl; er = 0.6f * dlyFbR + 0.4f * dr;
                }
                else                                                      // STEREO: left / right slightly apart
                {
                    dlyFbL = dlyHp[0].process (dlyLp[0].process (dly[0].read (dT - 1.0f)));
                    dlyFbR = dlyHp[1].process (dlyLp[1].process (dly[1].read (dT * 1.06f - 1.0f)));
                    dly[0].push (l * dOn + dlyFbL * dFb);
                    dly[1].push (r * dOn + dlyFbR * dFb);
                    el = dlyFbL; er = dlyFbR;
                }
                const float dg2 = 1.0f - duck * std::min (1.0f, duckEnv * 4.0f);   // echoes duck while you play
                float dg, wg;
                mixGains (dOn * dMix, dg, wg);
                l = l * dg + el * wg * dg2;
                r = r * dg + er * wg * dg2;
                if (dOn <= 0.0f && sDlyOn.target <= 0.0f) delayActive = false;
            }
        }

        // ---- WIDTH. The signal always runs through the phase splitter (phase only: same sound, same level),
        // so WIDTH fades in from 0 without any jump. Linkwitz-Riley split at 150 Hz: the added side (high band
        // only) stays 90 degrees from the mid, so left / right stay equally loud and the bass stays mono.
        inline void doWidth (float& l, float& r) noexcept
        {
            const float width = sWidth.next();
            const float mid = 0.5f * (l + r), side = 0.5f * (l - r);
            float lo = mid, hiBand = mid;
            for (auto& b : xLow)  lo = b.process (lo);
            for (auto& b : xHigh) hiBand = b.process (hiBand);
            float pa, pb, ha, hb, sa, sb, ra, rb;
            hilbert.process (lo + hiBand, pa, pb);
            sideHilbert.process (hiBand, ha, hb);
            stHilbert.process (side, sa, sb);                           // stereo from earlier modules, kept phase-aligned
            // HAAS: right side gets the high band late. Same filter path as the left, so at 0 nothing moves.
            haasLine.push (hiBand);
            const float haas = sHaas.next(), haasT = sHaasT.next();
            const float hiR = hiBand + haas * (haasLine.read (haasT) - hiBand);
            haasHilbert.process (lo + hiR, ra, rb);
            (void) pb; (void) ha; (void) sb; (void) rb;
            l = pa + sa; r = ra - sa;
            if (width > 0.0f)
            {
                const float sd = hb * width;
                const float inE = 0.5f * (l * l + r * r);
                l += sd; r -= sd;
                const float g = widthMatch.apply (inE, 0.5f * (l * l + r * r));
                l *= g; r *= g;
            }
            else if (widthMatch.g != 1.0f)                               // glide the make-up gain home, never snap it
            {
                widthMatch.g += widthMatch.cG * (1.0f - widthMatch.g);
                if (std::abs (widthMatch.g - 1.0f) < 1.0e-4f) { widthMatch.g = 1.0f; widthMatch.inMs = widthMatch.outMs = 0.0f; }
                l *= widthMatch.g; r *= widthMatch.g;
            }
        }

        // ---- REVERB (MIX = true dry / wet, DUCK = the tail steps aside while you play)
        inline void doReverb (float& l, float& r) noexcept
        {
            if (! verbReady.load (std::memory_order_acquire)) return;    // buffers still being made (a few ms after adding)
            const float vMix = sVerb.next(), preMs = sPre.next(), vDuck = sVDuck.next();
            {
                const float a = 0.5f * std::abs (l + r);
                verbDuckEnv = a + (a > verbDuckEnv ? vDuckAtk : vDuckRel) * (verbDuckEnv - a);
            }
            if (vMix > 0.0f || verbActive)
            {
                if (! verbActive)
                {
                    verb.clear();
                    std::fill (preBuf.begin(), preBuf.end(), 0.0f);
                    verbActive = true;
                }
                // pre-delay (fractional read, smoothed, so moving it never clicks)
                preBuf[(size_t) preW] = 0.5f * (l + r);
                const int nb = (int) preBuf.size();
                const float pd = std::clamp (preMs * 0.001f * sr, 0.0f, (float) (nb - 3));
                const int pdi = (int) pd;
                const float fr = pd - (float) pdi;
                int i0 = preW - pdi;  if (i0 < 0) i0 += nb;
                int i1 = i0 - 1;      if (i1 < 0) i1 += nb;
                const float in = preBuf[(size_t) i0] + fr * (preBuf[(size_t) i1] - preBuf[(size_t) i0]);
                if (++preW >= nb) preW = 0;

                float wl, wr, dg, wg;
                verb.process (in, wl, wr);
                const float dk = 1.0f - vDuck * std::min (1.0f, verbDuckEnv * 4.0f);
                mixGains (vMix, dg, wg);
                l = l * dg + wl * wg * dk;
                r = r * dg + wr * wg * dk;
                if (vMix <= 0.0f && sVerb.target <= 0.0f) verbActive = false;
            }
        }

        // ---- BRICKWALL (as in DONK SATURAT0R)
        inline void doClip (float& l, float& r) noexcept
        {
            const float clip = sClip.next();
            if (clip > 0.0f)
            {
                const float c = std::exp (-clip * 18.0f * 0.11512925f);  // ceiling: 0 dB ... -18 dB
                const float inv = 1.0f / c;                               // level made up again (never over 0 dBFS)
                const float k = std::min (1.0f, clip * 20.0f);           // fades in from 0, no jump
                const float bl = std::clamp (l, -c, c) * inv, br = std::clamp (r, -c, c) * inv;
                l += k * (bl - l);
                r += k * (br - r);
            }
        }

        void clearState() noexcept
        {
            for (int m = 0; m < kNumFxModules; ++m) clearModule (m);
            duckEnv = 0.0f; verbDuckEnv = 0.0f;
        }

        std::array<Smooth*, 45> smoothList() noexcept
        {
            return { &sEqOn, &sLowCut, &sLowDb, &sMidHz, &sMidDb, &sHighDb, &sCompOn, &sThr, &sRatio, &sCompMix,
                     &sDriveOn, &sDrive, &sDriveTone, &sDriveMix, &sChOn, &sChRate, &sChDepth, &sChMix,
                     &sDlyOn, &sDlyT, &sDlyFb, &sDlyMix, &sWidth, &sVerb, &sPre, &sClip, &sOut, &sHaas, &sHaasT, &sDuck, &sVDuck,
                     &sPhOn, &sPhMix, &sFlOn, &sFlMix, &sBcOn, &sBcMix, &sTrOn, &sFsOn,
                     &sCombOn, &sCombMix, &sCombFb, &sShpOn, &sShpDrive, &sShpMix };
        }

        // ---- PHASER: 6 allpass stages per side, swept by an LFO (right side 90 degrees later), feedback
        inline void doPhaser (float& l, float& r) noexcept
        {
            const float on = sPhOn.next(), mix = sPhMix.next();
            phPh += prm.phRate / sr; if (phPh >= 1.0f) phPh -= 1.0f;
            if (on <= 0.0f) return;
            float* io[2] = { &l, &r };
            for (int c = 0; c < 2; ++c)
            {
                const float lfo = 0.5f + 0.5f * std::sin (kTwoPi * (phPh + 0.25f * (float) c));
                const float f = 200.0f * std::exp2 (std::clamp (prm.phDepth, 0.0f, 1.0f) * 4.0f * lfo);
                const float t = std::tan (kPi * std::min (f, 0.45f * sr) / sr), a = (t - 1.0f) / (t + 1.0f);
                const float x = *io[c];
                float y = x + std::clamp (prm.phFb, 0.0f, 0.9f) * phLast[c];
                for (auto& z : phZ[c]) { const float o = a * y + z; z = y - a * o; y = o; }
                phLast[c] = y;
                *io[c] = x + on * mix * (y - x);
            }
        }

        // ---- FLANGER: a short modulated delay with feedback (right side 90 degrees later)
        inline void doFlanger (float& l, float& r) noexcept
        {
            const float on = sFlOn.next(), mix = sFlMix.next();
            flPh += prm.flRate / sr; if (flPh >= 1.0f) flPh -= 1.0f;
            float* io[2] = { &l, &r };
            for (int c = 0; c < 2; ++c)
            {
                const float x = *io[c];
                const float lfo = 0.5f + 0.5f * std::sin (kTwoPi * (flPh + 0.25f * (float) c));
                const float d = (0.0005f + std::clamp (prm.flDepth, 0.0f, 1.0f) * 0.004f * lfo) * sr;
                const float y = flLine[c].read (d);
                flLine[c].push (x + std::clamp (prm.flFb, 0.0f, 0.9f) * y);   // always fed: switching on never reads silence
                flLast[c] = y;
                if (on > 0.0f) *io[c] = x + on * mix * (y - x);
            }
        }

        // ---- BITCRUSH: fewer bits + a lower sample rate (sample and hold)
        inline void doCrush (float& l, float& r) noexcept
        {
            const float on = sBcOn.next(), mix = sBcMix.next();
            if (on <= 0.0f) return;
            bcPh += std::clamp (prm.bcRate, 200.0f, sr) / sr;
            if (bcPh >= 1.0f)
            {
                bcPh -= std::floor (bcPh);
                const float steps = std::exp2 (std::clamp (prm.bcBits, 2.0f, 16.0f) - 1.0f);
                bcHold[0] = std::round (l * steps) / steps;
                bcHold[1] = std::round (r * steps) / steps;
            }
            l += on * mix * (bcHold[0] - l);
            r += on * mix * (bcHold[1] - r);
        }

        // ---- TRANSIENT: more / less punch at the start (ATTACK) and body after it (SUSTAIN), without compressing
        inline void doTransient (float& l, float& r) noexcept
        {
            const float on = sTrOn.next();
            const float a = std::max (std::abs (l), std::abs (r));
            trFast = a + (a > trFast ? trFa : trFr) * (trFast - a);
            trSlow = a + (a > trSlow ? trSa : trSr) * (trSlow - a);
            if (on <= 0.0f) return;
            const float f = std::max (trFast, 1.0e-6f), sl = std::max (trSlow, 1.0e-6f);
            const float diff = 20.0f * std::log10 (f / sl);                // > 0 during the attack, < 0 in the tail
            float gDb = prm.trAtk * std::clamp (diff, 0.0f, 12.0f) + prm.trSus * std::clamp (-diff, 0.0f, 12.0f);
            gDb = std::clamp (gDb * on, -18.0f, 12.0f);
            const float g = std::pow (10.0f, gDb / 20.0f);
            l *= g; r *= g;
        }

        // ---- FREQ SHIFT: SHIFT UP / SHIFT DOWN (every partial moves by the same Hz: metallic) or RING (ring modulator)
        inline void doShift (float& l, float& r) noexcept
        {
            const float on = sFsOn.next();
            fsPh += std::clamp (prm.fsHz, 0.0f, 5000.0f) / sr; if (fsPh >= 1.0f) fsPh -= 1.0f;
            if (on <= 0.0f) return;
            const float cs = std::cos (kTwoPi * fsPh), sn = std::sin (kTwoPi * fsPh);
            float* io[2] = { &l, &r };
            for (int c = 0; c < 2; ++c)
            {
                const float x = *io[c];
                float y;
                if (prm.fsMode == 2) y = x * sn;
                else
                {
                    float i, q;
                    fsHilbert[c].process (x, i, q);
                    y = prm.fsMode == 0 ? i * cs - q * sn : i * cs + q * sn;
                }
                *io[c] = x + on * prm.fsMix * (y - x);
            }
        }

        // ---- COMB: a resonator tuned to the note (+ TUNE): metallic, plucky, 'boingy tube'. DAMP darkens the ring.
        inline void doComb (float& l, float& r) noexcept
        {
            const float on = sCombOn.next(), mix = sCombMix.next(), fb = sCombFb.next();
            combPer += 0.0015f * (combPerTarget - combPer);
            if (on <= 0.0f) return;
            float* io[2] = { &l, &r };
            for (int c = 0; c < 2; ++c)
            {
                const float x = *io[c];
                const float d = combLine[c].read (combPer - 1.0f);
                combZ[c] += combDampA * (d - combZ[c]);
                const float y = x + fb * combZ[c];
                combLine[c].push (std::clamp (y, -4.0f, 4.0f));
                *io[c] = x + on * mix * (y * (1.0f - 0.55f * fb) - x);
            }
        }

        // ---- SHAPER: TUBE, HARD CLIP, FOLD, RECTIFY; level-matched (louder only by its character), MIX = dry / wet
        inline void doShaper (float& l, float& r) noexcept
        {
            const float on = sShpOn.next(), a = sShpDrive.next(), mix = sShpMix.next();
            if (on <= 0.0f) return;
            const float gain = 1.0f + 14.0f * a * a + 2.0f * a;
            auto shape = [this, gain] (float x) noexcept
            {
                const float f = x * gain;
                switch (prm.shpType)
                {
                    case 1:  return std::clamp (f, -1.0f, 1.0f);                                   // HARD CLIP
                    case 2:  { const float t = 0.25f * f + 0.25f; return 4.0f * std::abs (t - std::floor (t + 0.5f)) - 1.0f; }   // FOLD
                    case 3:  return fastTanhFx (std::abs (f) * 1.5f) - 0.3f;                       // RECTIFY: octave-up buzz
                    default: { const float g = f + 0.2f; return 2.0f * g / (1.0f + std::abs (g)) - 0.3333f; }   // TUBE: warm, asymmetric
                }
            };
            const float wl = shpDc[0].process (shape (l)), wr = shpDc[1].process (shape (r));
            const float g = shpLm.apply (l * l + r * r, wl * wl + wr * wr);
            l += on * mix * (wl * g - l);
            r += on * mix * (wr * g - r);
        }

        float sr = 48000.0f;
        int tail = 0;
        bool idle = true;
        FxParams prm;
        Smooth sCombOn, sCombMix, sCombFb, sShpOn, sShpDrive, sShpMix;
        DelayLine combLine[2];
        float combZ[2] {}, combPer = 400.0f, combPerTarget = 400.0f, combDampA = 0.7f;
        LevelMatch shpLm;
        Dc shpDc[2];
        int chain[kNumFxModules] {};
        int chainLen = 0;
        float orderGain = 1.0f, orderStep = 0.002f;
        Smooth sPhOn, sPhMix, sFlOn, sFlMix, sBcOn, sBcMix, sTrOn, sFsOn;
        float phZ[2][6] {}, phLast[2] {}, phPh = 0.0f;
        DelayLine flLine[2];
        float flLast[2] {}, flPh = 0.0f;
        float bcHold[2] {}, bcPh = 1.0f;
        float trFast = 0.0f, trSlow = 0.0f, trFa = 0.9f, trFr = 0.999f, trSa = 0.99f, trSr = 0.999f;
        std::array<int, 32> hits {};                              // note starts in the current block (see noteAt)
        int numHits = 0;
        Hilbert fsHilbert[2];
        float fsPh = 0.0f;
        float ottAtk = 0.9f, ottRel = 0.999f;
        int orderState = 0;                                           // 0 running, 1 fading out, 2 fading in
        Biquad ottLo[2][2], ottLoH[2][2], ottMid[2][2], ottHi[2][2];
        float ottEnv[3] {};
        Smooth sFxOn;
        bool fxNeedsClear = false;
        float limG = 1.0f, limRel = 0.001f;
        bool verbActive = false, chorusActive = false, delayActive = false;
        Smooth sEqOn, sLowCut, sLowDb, sMidHz, sMidDb, sHighDb, sCompOn, sThr, sRatio, sCompMix;
        Smooth sDriveOn, sDrive, sDriveTone, sDriveMix, sChOn, sChRate, sChDepth, sChMix, sDlyOn, sDlyT, sDlyFb, sDlyMix;
        Smooth sWidth, sHaas, sHaasT, sVerb, sPre, sClip, sOut, sDuck, sVDuck;
        DelayLine haasLine;
        Hilbert haasHilbert;
        EqBand eqL[4], eqR[4];
        int eqCount = 0;
        float compEnv = 0.0f, atkCoef = 0.9f, relCoef = 0.999f;
        LevelMatch compLm;
        LevelMatch driveLm;
        Dc driveDc[2];
        OnePoleLP driveLp[2];
        OnePoleHP destroyHp[2];
        int driveType = 0, driveCur = 0, driveOld = 0, driveFade = 0, driveFadeLen = 960, driveToneCount = 0;
        DelayLine chorusLine[2];
        float chorusPh = 0.0f;
        DelayLine dly[2];
        std::atomic<bool> dlyReady { false }, verbReady { false };     // the big buffers exist (see ensureBuffers)
        OnePoleLP dlyLp[2];
        OnePoleHP dlyHp[2];
        float dlyFbL = 0.0f, dlyFbR = 0.0f, duckEnv = 0.0f, duckAtk = 0.9f, duckRel = 0.999f;
        float verbDuckEnv = 0.0f, vDuckAtk = 0.9f, vDuckRel = 0.999f;
        int dlyModeCur = 0;
        DelayAllpass smearAp[4];                                        // SMEAR's diffusers (small, always allocated)
        float smearPh = 0.0f;
        LevelMatch widthMatch;
        std::vector<float> preBuf;
        int preW = 0;
        Biquad xLow[2], xHigh[2];
        float monoHzNow = 150.0f;                                       // WIDTH's crossover right now
        Hilbert sideHilbert, hilbert, stHilbert;
        Verb verb;
    };
}
