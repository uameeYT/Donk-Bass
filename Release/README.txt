
 . .:.::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::.:. .

                __ __   _____       _____     ____     ____
               |  |  \  \__  \     /     \  _/ __ \  _/ __ \
               |  |  /   / __ \_  |  Y Y  \ \  ___/  \  ___/
               |____/   (____  /  |__|_|  /  \___  >  \___  >
                             \/         \/       \/       \/

 ` `:`::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::`:` `

                     -[  D O N K   B A S S   v1.0.0  ]-

       free FM synth for hardbass, UK bounce and donk off-beat basses
         VST3 / AU / LV2  .  Windows  .  Mac  .  Linux  .  by uamee



 .:[ INSTALL - WINDOWS ]:....................................................

  1. Copy the "Donk Bass.vst3" folder from this zip to:

         C:\Program Files\Common Files\VST3\

     (Windows may ask for administrator permission - click Continue.)

  2. Open your DAW and rescan plugins.
     FL Studio: Options > Manage plugins > Find more plugins.

  3. Load "Donk Bass" as an instrument and play.

  Windows 10/11 64-bit. No Visual C++ redistributable needed.

 .:[ INSTALL - MAC ]:........................................................

  Works on Apple Silicon and Intel Macs (macOS 10.13 or newer).

  1. Copy the plugins (in Finder: Go > Go to Folder... and paste the path):

         Donk Bass.vst3       ->  ~/Library/Audio/Plug-Ins/VST3/
         Donk Bass.component  ->  ~/Library/Audio/Plug-Ins/Components/

  2. The plugin is free and not signed by Apple, so macOS blocks it
     at first. Open Terminal and paste these two lines:

     xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Donk Bass.vst3"
     xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Donk Bass.component"

  3. Restart your DAW and rescan plugins.
     Logic Pro uses the .component (AU) version.

 .:[ INSTALL - LINUX ]:......................................................

  x86_64. Works in Bitwig, Reaper, Ardour and other VST3 / LV2 hosts.

     mkdir -p ~/.vst3 ~/.lv2
     cp -r "Donk Bass.vst3" ~/.vst3/
     cp -r "Donk Bass.lv2"  ~/.lv2/

  Then rescan plugins in your DAW.

 .:[ UPDATE ]:...............................................................

  Close your DAW, then replace the old plugin with the new one.
  Your saved presets are kept.

 .:[ PRESETS ]:..............................................................

  Your presets and the factory presets live here:

     Windows:  %APPDATA%\Donk\Donk Bass\Presets\
     Mac:      ~/Library/Donk/Donk Bass/Presets/
     Linux:    ~/.config/Donk/Donk Bass/Presets/

 .:[ UNINSTALL ]:............................................................

  Delete the plugin files you copied in. To remove presets too,
  delete the "Donk Bass" folder from the presets location above.

 .:[ LINKS ]:................................................................

  YouTube ..... https://www.youtube.com/@uamee
  Source ...... https://github.com/uameeYT

 .:[ LICENSE ]:..............................................................

  Donk Bass is free software, released under the GNU Affero General
  Public License v3.0. The source code is on GitHub.
  Built with JUCE (https://juce.com), used under the AGPLv3.
  Oswald font: SIL Open Font License.

 .:[ GREETZ ]:...............................................................

  silky  .  alan aztec  .  romanian gopnik  .  boris


 ` `:`::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::`:` `

