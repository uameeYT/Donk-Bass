# Changelog

## v0.9.1 (2026-12-16)

Old presets and projects load and sound exactly the same as in 0.9.0.

**New sounds**
- Routing editor: drag the operators around on a grid and patch them however you like (no feedback loops, so it can't blow up). The 8 classic algorithms are still one click away, plus INIT
- SHAPE: 14 extra waveshapes on every operator on top of the 81FM waves (SINC, SHARK FIN, SYNC SAW, VOX EE, BELL, STACK SAW and more)
- FOLD on every operator
- Filter modes: LP, HP, BP, NOTCH and VOWEL
- BOING curve: shape the pitch drop with two handles
- 2 new effects: COMB and SHAPER (15 now)
- WIDTH: MONO BELOW keeps the low end mono
- DRIVE: new RECTIFY, TAPE and BITFOLD types
- DELAY: new SLAPBACK and SMEAR modes
- REVERB: new SPRING and GATED modes

**NEW DONK**
- More variety. Every wave and shape in a style gets picked equally often, and sometimes the FX order gets shuffled too
- No more near-repeats: if a roll is too close to one of your last 10, it rolls again
- DEEP FRYER / WILDNESS now also goes wild on ratios, envelopes, routing and FX, not just dirt
- Better tuning: rolls land within about 40 cents of the note (used to be up to a semitone off)
- MODERN rolls aren't quieter than the rest anymore, and the same sound always gets the same level
- At high DEEP FRYER, DESTROY doesn't take over the drive anymore

**Workflow**
- Double-click a knob or bar to type a value
- Ctrl+click resets to default, right-click gives DEFAULT / TYPE VALUE, Shift+drag for fine moves
- A * after the preset name means you changed something since loading or saving
- UNDO / REDO only undo your own edits now. The < > arrows go through your rolls and remember what you changed on each one
- Tabs switch instantly
- SERIOUS mode: a plain black rack-style look without the Chornobyl stuff, if you need to look professional
- ROLLS counter, and a lot of new little animations in the normal looks

**Fixes**
- Fixed a crash when rolling HEAVY with DEEP FRYER all the way up
- Fixed a possible crash when closing the plugin window
- The first note after loading a project sounded slightly different from the rest. Fixed
- Bigger click areas for the FX power LED, UNISON ON and NOISE FOLLOWS

**Under the hood**
- Uses less CPU when idle (animations pause when nothing plays) and less RAM
- Smaller plugin file

Heads up: SHAPE, DRIVE TYPE, DELAY MODE and REVERB MODE got new options at the end of their lists. Presets and projects are fine, but automation you already drew on those four knobs might land on a different option.

## v0.9.0 (2026-12-03)

First public version (pre-release).

- 4-operator FM donk synth with the classic 81FM waves
- NEW DONK / MORPH DONK in CLASSIC, MODERN and HEAVY styles
- 8 classic algorithms
- FX rack with 13 effects, DRAG.wav export
- Windows VST3, Mac VST3 + AU, Linux VST3 + LV2
- 10 factory presets
