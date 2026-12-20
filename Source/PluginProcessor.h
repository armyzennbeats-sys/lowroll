#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include "Engine.h"
#include "BassSynth.h"

class LowRollProcessor : public juce::AudioProcessor,
                         private juce::AudioProcessorValueTreeState::Listener,
                         private juce::Timer
{
public:
    LowRollProcessor();
    ~LowRollProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "LowRoll"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Message thread only
    const lowroll::Pattern& getUiPattern() const { return uiPattern; }
    int getPatternVersion() const { return patternVersion; }
    juce::File writeMidiFile() const;
    void regenerateNow();

    std::atomic<bool>  previewOn { false };
    std::atomic<double> playPositionBeats { -1.0 }; // position inside the loop, -1 when stopped

private:
    juce::AudioProcessorEditor* createEditor() override;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String&, float) override;
    void timerCallback() override;
    lowroll::Settings readSettings() const;
    BassSynth::Params readSynthParams() const;
    void sendAllOff (juce::MidiBuffer& midi, int sampleOffset);

    // pattern handoff message thread -> audio thread
    lowroll::Pattern uiPattern;
    int patternVersion = 0;
    juce::SpinLock patternLock;
    std::vector<lowroll::Note> pendingNotes;
    int pendingBars = 4;
    bool pendingReady = false;

    // audio thread state
    std::vector<lowroll::Note> activeNotes;
    int activeBars = 4;
    BassSynth synth;
    double sampleRate = 44100.0;
    bool wasRunning = false;
    double expectedNextPpq = 0.0;
    double previewPpq = 0.0;
    std::array<bool, 128> midiHeld {};

    std::atomic<bool> dirty { true };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LowRollProcessor)
};
