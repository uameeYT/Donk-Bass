<p align="center">
  <img src="banner.png" alt="Donk Bass" width="100%">
</p>

<p align="center">
  <a href="https://ko-fi.com/uameeyt"><img src="https://ko-fi.com/img/githubbutton_sm.svg" alt="Support me on Ko-fi"></a>
</p>

A free FM synth for hardbass, UK bounce and donk off-beat basses. By **uamee**.

Four operators (BASE + BODY, TONE, CLICK), classic 81FM waves, FL-style envelopes, NEW DONK / MORPH DONK
sound generation, a full FX rack and one-click DRAG.wav export of the current sound.

- Format: VST3 instrument (Windows x64)
- YouTube: https://www.youtube.com/@uamee

## Download

Grab the latest `Donk Bass.vst3` from the **Releases** page, copy it to
`C:\Program Files\Common Files\VST3\` and rescan plugins in your DAW.

## Building from source

You need:

- Windows with Visual Studio (C++ desktop workload)
- CMake 3.22 or newer
- JUCE (https://github.com/juce-framework/JUCE)

Steps:

1. Put JUCE somewhere and point `JUCE_DIR` in `CMakeLists.txt` at it
   (or pass `-DJUCE_DIR="C:/path/to/JUCE"` to CMake).
2. Run `build.bat`. It configures, builds Release and installs the plugin into
   `C:\Program Files\Common Files\VST3` (it asks for administrator rights for that).

Or by hand:

```
cmake -S . -B build -A x64
cmake --build build --config Release
```

### Factory presets

Every `.donkbass` file in the `Factory` folder is built into the plugin. Name them with a number first
(`01 Rave Donk.donkbass` ... `10 ...`): the number sets the order and is hidden in the menu, and preset 01 is
what a new instance opens on.

## Licence

Donk Bass is free software, released under the **GNU Affero General Public License v3.0** (see `LICENSE`).
It is built with JUCE (https://juce.com), used under the AGPLv3.

The Oswald font (`Assets/Oswald-*.ttf`) is under the SIL Open Font License (see `Assets/OFL.txt`).

## Thanks

Special thanks to silky, alan aztec, romanian gopnik and boris.
