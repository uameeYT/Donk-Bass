#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DonkDSP.h"

class DonkBassProcessor : public juce::AudioProcessor, private juce::ValueTree::Listener
{
public:
    DonkBassProcessor();
    ~DonkBassProcessor() override { apvts.state.removeListener (this); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Donk Bass"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::String opPrefix (int op) { return op == 0 ? "car_" : (op == 1 ? "m1_" : (op == 2 ? "m2_" : "m3_")); }

    // ---- presets (message thread). Saved as files in  AppData\Roaming\Donk\Donk Bass\Presets  (created
    // automatically). Subfolders show up as sections in the preset list.
    static juce::File presetFolder();
    static juce::Array<juce::File> presetFiles();
    static bool isFactoryFile (const juce::File&);        // in Presets\Factory
    static juce::String presetDisplayName (const juce::File&);   // factory: "01 Name" -> "Name"
    static juce::String stripFactoryNumber (const juce::String& name, bool factory);
    struct FactoryPreset { juce::String fileName; const char* data; int size; };
    static std::vector<FactoryPreset> factoryPresets();   // baked into the plugin, sorted 01..10
    int installFactoryPresets (bool restoreAll);          // copies missing ones into Presets\Factory; returns how many
    void loadFirstFactoryPreset();
    bool applyPresetXml (const juce::XmlElement&, const juce::String& name, const juce::File& file);
    bool savePreset (const juce::String& name, bool overwrite);   // false = name taken (and overwrite not allowed)
    bool loadPreset (const juce::File& file);
    juce::String currentPresetName { "INIT" };
    juce::File currentPresetFile;
    void applyPatch (int index);                          // INIT: everything back to the defaults (CLASSIC DONK)

    // ---- workflow (message thread)
    void generateDonk (int style);                        // NEW DONK: 0 CLASSIC, 1 MODERN, 2 HEAVY. Plucky, same pitch + loudness
    void varyDonk();                                      // MORPH: small changes to the current sound
    bool deletePreset (const juce::File&);                // to the Recycle Bin
    static juce::File renderFolder();                     // AppData\Roaming\Donk\Donk Bass\Renders
    juce::File renderDonkWav (juce::File dest = {});      // C5, one beat at the song tempo, as heard -> WAV
    bool renamePreset (const juce::File&, const juce::String& newName);
    bool canStepHistory (int delta) const;                // NEW DONK history (< >), separate from UNDO
    void stepHistory (int delta);
    bool lockFx = false, lockAdv = false, lockMore = false, lockEasy = false;   // page locks (padlocks), saved with the project (not with presets)
    bool allLocked() const { return lockFx && lockAdv && lockMore && lockEasy; }
    // FX chain: the modules in it, in order (0 EQ 1 COMP 2 DRIVE 3 CHORUS 4 DELAY 5 WIDTH 6 REVERB 7 BRICKWALL
    // 8 PHASER 9 FLANGER 10 BITCRUSH 11 TRANSIENT 12 FREQ SHIFT). One of each.
    static constexpr int kNumFx = 13;
    static const char* const kFxNames[kNumFx];
    static const char* fxOnId (int module);
    std::vector<int> getFxChain() const;
    bool isInChain (int module) const;
    void setFxChain (const std::vector<int>&);
    void addFx (int module);
    void removeFx (int module);
    void moveFx (int module, int toSlot);
    int getUserOctave();                                  // OCT as shown on EASY (your octave, without the hidden shift)
    void setUserOctave (int index);
    int easyStyle = 1;                                    // the lit style on EASY (saved with the song); new instances: MODERN
    static const char* const kStyleNames[3];
    void switchAB (int slot);                             // 0 = A, 1 = B
    void copyToOtherSlot();
    int  getABSlot() const { return abCurrent; }

    juce::UndoManager undo { 1, 30 };                     // keeps the last 30 steps (not 30000); must be declared before apvts
    juce::AudioProcessorValueTreeState apvts;

    // ---- GUI feeds (written by the audio thread, read by the editor)
    std::atomic<bool>  dispActive[donk::kOps];
    std::atomic<int>   dispStage[donk::kOps];
    std::atomic<float> dispElapsed[donk::kOps], dispValue[donk::kOps], dispScale[donk::kOps];   // dispScale: real / drawn time (SYNC)
    static constexpr int kScopeSize = 4096;
    float scope[kScopeSize] {};
    std::atomic<int>   scopeWrite { 0 };
    std::atomic<float> scopeHz { 0.0f }, meterL { 0.0f }, meterR { 0.0f };
    std::atomic<int>   uiNoteOn { -1 }, uiNoteOff { -1 };              // PLAY pad
    std::atomic<int>   previewReq { -1 };                               // NEW DONK preview: hold length in samples
    std::atomic<bool>  hostPlaying { false };
    std::atomic<bool>  snapNext { false };                              // next block: jump to the new sound (no glides)
    static constexpr int kPreviewNote = 60;                             // C5
    int lastPage = 0, lastFx = -1;                                                   // editor page, kept while the editor is closed

    static const char* const kDelayDivNames[10];
    static const char* const kDriveTypeNames[7];
    static const char* const kDelayModeNames[3];
    static const char* const kVerbModeNames[3];

private:
    struct OpParams { std::atomic<float>* wave, *ratio, *fine, *fb, *a, *d, *s, *r, *ca, *cd, *cr; };
    OpParams ops[donk::kOps] {};
    std::atomic<float>* raw (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float>* p_[160] {};                         // everything else, looked up once by index (see .cpp)

    donk::Synth synth;
    donk::Fx fx;
    int flushLen = 240, flushLeft = -1, heldPreview = -1;   // NEW DONK over a ringing tail: fade out, clear, then play
    // offline engines for NEW DONK's silent test renders (pitch check, loudness): kept alive and reused, message thread only
    std::unique_ptr<donk::Synth> offSynth;
    std::unique_ptr<donk::Fx> offFx;
    std::vector<float> offL, offR, offDn;
    donk::Synth& offlineSynth() { if (offSynth == nullptr) offSynth = std::make_unique<donk::Synth>(); return *offSynth; }
    donk::Fx& offlineFx()       { if (offFx == nullptr) offFx = std::make_unique<donk::Fx>(); return *offFx; }
    std::atomic<double> bpm { 120.0 };                     // written by the audio thread, read by NEW DONK / export
    juce::ValueTree abSlots[2];
    int abCurrent = 0;
    void readParams();
    void buildParams (donk::Params&, donk::FxParams&, double tempo);
    float measureLoudnessDb (float* peakDbOut = nullptr);  // silent offline render of C5 through synth + FX
    static juce::ValueTree upgradeState (juce::ValueTree);  // old OCTAVE range -> new
    float makeupGain = 1.0f, makeupDbVal = 0.0f;           // fixed output makeup: INIT peaks at -1 dBFS
    int previewLeft = -1;                                  // audio thread
    void setP (const juce::String& id, float value);
    float getP (const juce::String& id) const;
    float detectPitchHz (float& clarity);
    void rollAdv (int style, int userOctaveIndex);
    void rollEasyMore (int style);
    void rollFx (int style);
    std::vector<std::pair<juce::String, float>> lockedValues() const;   // locked page values, kept through NEW DONK / MORPH
    void restoreLocked (const std::vector<std::pair<juce::String, float>>&);
    void keepDriveInChain (bool on);
    void deepFry (float fry);                             // DEEP FRYER past 50 %: distortion-heavy
    std::vector<juce::String> lockedIds;                  // while NEW DONK / MORPH roll: setP leaves these alone                      // EASY lock: GRIT's DRIVE stays in / out of the chain
    bool isMetalNow() const;
    bool pitchCheck (int userOctaveIndex, bool& retry);
    int userOctaveIndex();
    void finishNewSound (const juce::String& name, bool addToHistory = true);   // MORPH: false (not in the < > list)
    void historySeed();
    void previewIfStopped();
    void syncFxChain();
    void resetFxModule (int module);
    void chainFromGenerated (bool shuffle);
    void rollExtraFx (float chance);
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeRedirected (juce::ValueTree&) override { syncFxChain(); syncAutoGain(); }
    void syncAutoGain();
    std::atomic<float> autoGainLin { 1.0f };              // hidden level trim from NEW DONK & co (state property "autoGain", dB)
    float refLoudnessDb = -20.0f;                         // INIT's loudness: the target for generated donks
    std::atomic<juce::uint64> fxChainPacked { 0 };
    std::vector<juce::ValueTree> history;
    int histPos = -1;
    bool morphedSinceHistory = false;                       // MORPH changed the shown donk: < first goes back to it
    juce::Random rng;
    // WEIRDNESS (NEW DONK only, 0..1): every range rolled from gets up to 50 % wider (knob limits still apply), and
    // every maybe-chance is pulled toward 50 / 50 (0 % and 100 % stay: 'never' / 'always' keep each style's identity)
    float weird = 0.0f;
    float rr (float lo, float hi)
    {
        const float c = 0.5f * (lo + hi), h = 0.5f * (hi - lo) * (1.0f + 0.5f * weird);
        return c - h + rng.nextFloat() * 2.0f * h;
    }
    bool  ch (float p)
    {
        if (p > 0.0f && p < 1.0f) p += (0.5f - p) * 0.5f * weird;
        return rng.nextFloat() < p;
    }
    float pk (std::initializer_list<int> l) { return (float) *(l.begin() + rng.nextInt ((int) l.size())); }
    static float ratioIndex (float r)                     // nearest entry in the classic FM ratio table
    {
        int best = 0;
        for (int i = 1; i < donk::kNumRatios; ++i)
            if (std::abs (donk::kRatios[i] - r) < std::abs (donk::kRatios[best] - r)) best = i;
        return (float) best;
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DonkBassProcessor)
};
