<p align="center">
  <img src="banner.png" alt="Donk Bass" width="100%">
</p>

<p align="center">
  <a href="https://ko-fi.com/uameeyt"><img src="https://ko-fi.com/img/githubbutton_sm.svg" alt="Support me on Ko-fi"></a>
</p>

A free FM synth for hardbass, UK bounce and donk off-beat basses. By **uamee**.

Hit NEW DONK until something slaps, tweak it, drag it into your project as a WAV. That's the idea.

**Download v0.9.1:** [Windows](https://github.com/uameeYT/Donk-Bass/releases/download/v0.9.1/DonkBass-v0.9.1-win64.zip) · [Mac](https://github.com/uameeYT/Donk-Bass/releases/download/v0.9.1/DonkBass-v0.9.1-mac.zip) · [Linux](https://github.com/uameeYT/Donk-Bass/releases/download/v0.9.1/DonkBass-v0.9.1-linux-x64.zip)

- 4 operators: BASE + BODY, TONE and CLICK, with the classic 81FM waves plus extra shapes
- Routing editor: patch the operators however you want, or pick one of the 8 classic algorithms
- NEW DONK / MORPH DONK: random donks in CLASSIC, MODERN or HEAVY style, always tuned and level matched
- CHORNOBYL DEEP FRYER for when it's not dirty enough
- FX rack with 15 effects in any order (drive, OTT, chorus, delay, reverb, width, phaser, flanger, crush, comb, shaper...)
- One-click DRAG.wav export of the current sound
- SERIOUS mode if you want it to look like a normal plugin

YouTube: https://www.youtube.com/@uamee

## Compatibility

| | Formats | Notes |
|---|---|---|
| **Windows** | VST3 | Windows 10 / 11, 64-bit. This is what I use (FL Studio). |
| **Mac** | VST3, AU | macOS 10.13 or newer, Apple Silicon and Intel. AU works in Logic. |
| **Linux** | VST3, LV2 | x86_64. Bitwig, Reaper, Ardour etc. |

The Mac and Linux versions are built automatically and I don't have those machines to test on, so if something's off, open an issue.

## Download

Latest version: **v0.9.1**

| System | Download |
|---|---|
| Windows (VST3) | [DonkBass-v0.9.1-win64.zip](https://github.com/uameeYT/Donk-Bass/releases/download/v0.9.1/DonkBass-v0.9.1-win64.zip) |
| Mac (VST3 + AU) | [DonkBass-v0.9.1-mac.zip](https://github.com/uameeYT/Donk-Bass/releases/download/v0.9.1/DonkBass-v0.9.1-mac.zip) |
| Linux (VST3 + LV2) | [DonkBass-v0.9.1-linux-x64.zip](https://github.com/uameeYT/Donk-Bass/releases/download/v0.9.1/DonkBass-v0.9.1-linux-x64.zip) |

Older versions are on the [Releases](../../releases) page.

## Install

**Windows**

1. Copy the `Donk Bass.vst3` folder from the zip to `C:\Program Files\Common Files\VST3\`
2. Rescan plugins in your DAW. In FL Studio: Options > Manage plugins > Find more plugins.

No Visual C++ redistributable needed.

**Mac**

1. Copy the plugins (Finder: Go > Go to Folder... and paste the path):
   - `Donk Bass.vst3` to `~/Library/Audio/Plug-Ins/VST3/`
   - `Donk Bass.component` to `~/Library/Audio/Plug-Ins/Components/`
2. The plugin isn't signed by Apple (it's free, I'm not paying for that), so macOS blocks it at first. Open Terminal and run:
   ```
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Donk Bass.vst3"
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Donk Bass.component"
   ```
3. Restart your DAW and rescan.

**Linux**

```
mkdir -p ~/.vst3 ~/.lv2
cp -r "Donk Bass.vst3" ~/.vst3/
cp -r "Donk Bass.lv2"  ~/.lv2/
```

Then rescan plugins.

**Updating:** close your DAW and replace the old plugin with the new one. Your presets stay where they are, and old projects and presets sound the same in the new version.

## Presets

Your own presets and the factory ones live here:

- Windows: `%APPDATA%\Donk\Donk Bass\Presets\`
- Mac: `~/Library/Donk/Donk Bass/Presets/`
- Linux: `~/.config/Donk/Donk Bass/Presets/`

## What's new

See the [changelog](CHANGELOG.md).

## Building from source

You need CMake 3.22+, a C++17 compiler and JUCE (https://github.com/juce-framework/JUCE).

**Windows** (Visual Studio with the C++ desktop workload):

1. Put JUCE somewhere and point `JUCE_DIR` in `CMakeLists.txt` at it (or pass `-DJUCE_DIR="C:/path/to/JUCE"`).
2. Run `build.bat`. It builds Release and copies the plugin into `C:\Program Files\Common Files\VST3` (asks for admin rights for that).

Or by hand:

```
cmake -S . -B build -A x64
cmake --build build --config Release
```

If `CMakeLists.txt` changed since your last build, delete the `build` folder first.

**Mac / Linux:**

```
cmake -S . -B build -DJUCE_DIR=/path/to/JUCE -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

On Linux you need the usual JUCE packages (see `.github/workflows/build-all.yml` for the list).

Every push to `main` builds all three platforms in GitHub Actions; publishing a release attaches the zips to it.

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
