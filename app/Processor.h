#pragma once
#include "Engine.h"
#include <juce_audio_utils/juce_audio_utils.h>

/** Connects the engine to JUCE: parameters, saved state, impulse responses. */
class Processor final : public juce::AudioProcessor, private juce::Timer
{
public:
    Processor();
    ~Processor() override;

    static juce::String rigParamId (int rig, int param);
    juce::RangedAudioParameter& rigParameter (int rig, int param) const;
    juce::RangedAudioParameter& globalParameter (int param) const;
    int currentRig() const;
    mdsp::RigValues readRig (int rig) const;

    // Impulse responses. An empty path means the built-in cabinet.
    juce::String loadIr (int rig, const juce::File& file); // returns an error message, empty when it worked
    void clearIr (int rig);
    juce::File irFile (int rig) const;

    mdsp::Engine engine;
    std::atomic<bool> inputMuted { false }, tuning { false };
    juce::AudioProcessorValueTreeState state;

    const juce::String getName() const override             { return JucePlugin_Name; }
    void prepareToPlay (double sampleRate, int blockSize) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    double getTailLengthSeconds() const override             { return 6.0; }
    bool acceptsMidi() const override                        { return false; }
    bool producesMidi() const override                       { return false; }
    bool hasEditor() const override                          { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    int getNumPrograms() override                            { return 1; }
    int getCurrentProgram() override                         { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override         { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    struct LoadedIr { std::vector<float> l, r; double rate = 0; juce::File file; };

    void timerCallback() override;
    void pushParameters();
    void refreshCabs (bool force);
    mdsp::GlobalValues readGlobals() const;

    std::array<std::array<std::atomic<float>*, mdsp::kNumRigParams>, mdsp::kNumRigs> rigRaw {};
    std::array<std::atomic<float>*, mdsp::kNumGlobalParams> globalRaw {};
    std::array<LoadedIr, mdsp::kNumRigs> irs;
    std::array<mdsp::RigValues, mdsp::kNumRigs> cabBuiltFor {};
    juce::CriticalSection cabLock; // never taken by processBlock
    juce::AudioBuffer<float> mono;
    float muteGain = 1;
    bool prepared = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};
