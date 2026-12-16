cmake_minimum_required(VERSION 3.22)

project(DonkBass VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Static runtime: no Visual C++ redistributable needed on other machines
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE is already installed - no FetchContent / git.
# (The GitHub builds pass their own -DJUCE_DIR=... so this path is only used on your PC.)
set(JUCE_DIR "C:/We vibe coders now/JUCE" CACHE PATH "Path to your JUCE folder")

# Formats per platform: Windows = VST3 (copied into Program Files unless DONK_INSTALL=OFF), Mac = VST3 + AU, Linux = VST3 + LV2
if(APPLE)
    set(DONK_FORMATS VST3 AU)
    set(DONK_COPY FALSE)
elseif(UNIX)
    set(DONK_FORMATS VST3 LV2)
    set(DONK_COPY FALSE)
else()
    set(DONK_FORMATS VST3)
    # build.bat installs into Program Files; the GitHub build passes -DDONK_INSTALL=OFF
    option(DONK_INSTALL "Copy the built plugin into C:/Program Files/Common Files/VST3" ON)
    set(DONK_COPY ${DONK_INSTALL})
endif()
add_subdirectory("${JUCE_DIR}" JUCE)

juce_add_plugin(DonkBass
    COMPANY_NAME                "Squatvia"
    PLUGIN_MANUFACTURER_CODE    Sqtv
    PLUGIN_CODE                 Dbs1
    FORMATS                     ${DONK_FORMATS}
    LV2URI                      "https://github.com/uameeYT/donk-bass"
    PRODUCT_NAME                "Donk Bass"
    VST3_CATEGORIES             Instrument Synth
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    COPY_PLUGIN_AFTER_BUILD     ${DONK_COPY}
    VST3_COPY_DIR               "C:/Program Files/Common Files/VST3")

# Credit logo is embedded in the plugin (BinaryData.h). The title and the plague doctor are drawn in code.
# FACTORY PRESETS: every .donkbass file in the Factory folder is baked in too (name them "01 Name" ... "10 Name").
# Add / swap files there and rebuild, no code changes needed.
file(GLOB DONK_FACTORY_PRESETS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Factory/*.donkbass")
# FONT: Oswald (OFL) - drop Oswald-SemiBold.ttf + Oswald-Medium.ttf (and OFL.txt) into Assets and rebuild.
file(GLOB DONK_FONTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/*.ttf")
juce_add_binary_data(DonkAssets SOURCES
    Assets/uamee_logo.png
    ${DONK_FONTS}
    ${DONK_FACTORY_PRESETS})

target_sources(DonkBass PRIVATE
    Source/DonkDSP.h
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp
    # the editor's parts: #included by PluginEditor.cpp (listed here only so the IDE shows them; not compiled alone)
    Source/Editor_Controls.inc
    Source/Editor_Widgets.inc
    Source/Editor_Buttons.inc
    Source/Editor_Main.inc
    Source/Editor_Paint.inc
    Source/Editor_Routing.inc)
set_source_files_properties(
    Source/Editor_Controls.inc Source/Editor_Widgets.inc Source/Editor_Buttons.inc
    Source/Editor_Main.inc Source/Editor_Paint.inc Source/Editor_Routing.inc
    PROPERTIES HEADER_FILE_ONLY TRUE)

target_compile_definitions(DonkBass PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    # smaller plugin: only WAV is ever written (the drag-out export), no other audio formats
    JUCE_USE_FLAC=0
    JUCE_USE_OGGVORBIS=0
    JUCE_USE_MP3AUDIOFORMAT=0
    JUCE_USE_LAME_AUDIO_FORMAT=0
    JUCE_USE_WINDOWS_MEDIA_FORMAT=0)

target_link_libraries(DonkBass
    PRIVATE
        DonkAssets
        juce::juce_audio_processors      # (was juce_audio_utils: no audio devices / keyboard / thumbnails needed)
        juce::juce_audio_formats         # WAV export
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags  # link-time optimisation: smaller, slightly faster Release build
        juce::juce_recommended_warning_flags)
