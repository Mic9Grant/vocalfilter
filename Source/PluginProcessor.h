// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — audio processor
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "dsp/VocalEngine.h"

class VocalFilterProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    VocalFilterProcessor();
    ~VocalFilterProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- used by the editor / tests
    juce::AudioProcessorValueTreeState apvts;
    static juce::String pid (int m, const char* what) { return "m" + juce::String (m) + "_" + what; }
    int moduleType (int m) const;
    void applyPreset (int index);          // -1 = init (everything off)
    void resetModuleToDefaults (int m, int type);
    juce::String currentPresetName() const { return presetName; }
    int currentPresetIndex() const { return presetIndex; }
    bool loadImpulseResponse (const juce::File& f);
    juce::String impulseResponseName() const { return irFile.existsAsFile() ? irFile.getFileName() : juce::String ("Built-in (synthetic)"); }
    void rebuildIrNow();                    // builds the convolution IR immediately (message thread)
    bool hasSidechain() const;
    float meterIn() const { return engine.meterIn.load(); }
    float meterOut() const { return engine.meterOut.load(); }
    float detectedPitch() const { return engine.meterPitch.load(); }
    double lastBpm() const { return bpmSeen.load(); }
    vf::Engine& getEngine() { return engine; }
    static juce::String formatKnob (const vf::cat::Knob& k, float real);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout (VocalFilterProcessor* self);
    void timerCallback() override;
    void readParams();

    vf::Engine engine;
    std::atomic<float>* onP[15] {}; std::atomic<float>* typeP[15] {}; std::atomic<float>* knobP[15][3] {}; std::atomic<float>* mixP[15] {};
    std::atomic<float>* inP = nullptr; std::atomic<float>* outP = nullptr; std::atomic<float>* gmixP = nullptr; std::atomic<float>* keyP = nullptr;
    std::atomic<float>* scaleP = nullptr; std::atomic<float>* seedP = nullptr; std::atomic<float>* orderP = nullptr; std::atomic<float>* limP = nullptr;
    std::vector<vf::MidiInEvent> midiIn;
    vf::MidiOutQueue midiOut;
    juce::AudioBuffer<float> monoScratch;
    juce::MidiBuffer midiScratch;
    std::atomic<double> bpmSeen { 120.0 };
    juce::String presetName { "Init" };
    int presetIndex = -1;
    juce::File irFile;
    float irBuiltLen = -1, irBuiltTone = -1;
    double irBuiltSr = 0;
    juce::String irBuiltPath;
    uint64_t lastSeed = 0;
    double currentSr = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalFilterProcessor)
};
