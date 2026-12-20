#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include "Engine.h"
#include "BassSynth.h"
#include "Analyzer.h"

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

    // ---- message thread ----
    const lowroll::Pattern& getUiPattern() const { return uiPattern; }
    int getPatternVersion() const { return patternVersion; }
    void regenerateNow();
    juce::File writeMidiFile() const;           // the bassline
    juce::File writeChordsMidiFile() const;     // the chords it follows, voiced for keys
    juce::File renderAudioFile();               // the bassline through the built-in synth at the project tempo

    // Chords: a progression preset (the "prog" parameter), a dropped file, or edited by hand
    enum class ChordSource { Preset, File, Custom };
    ChordSource getChordSource() const { return chordSource; }
    juce::String getChordSourceName() const { return chordSourceName; }
    lowroll::ChordTrack currentChords() const;  // what the next generation uses
    int customChordCount() const { return (int) customChords.size(); }
    void setChordAt (int spanIndex, const lowroll::Chord& c);
    void setCustomChords (const lowroll::ChordTrack& t, int bars, const juce::String& name, ChordSource src);
    void usePreset();                           // back to the "prog" parameter
    void setStyleFromUser (int style);          // also sets the style's swing / complexity

    // Dropping a file: analysis runs in the background, then the chords, key and bars are applied
    void analyzeFile (const juce::File& f);
    std::atomic<bool> analyzing { false };
    lowroll::Analysis lastAnalysis;             // message thread
    int analysisVersion = 0;

    // ---- shared with the UI ----
    std::atomic<bool>   previewOn { false };
    std::atomic<double> playPositionBeats { -1.0 }; // position inside the loop, -1 when stopped
    std::atomic<double> hostBpm { 0.0 };
    std::atomic<int>    hostStepsPerBar { 16 };
    std::atomic<bool>   hostPlaying { false };
    std::atomic<int>    liveChordRoot { -1 }, liveChordQuality { 0 }, liveChordBass { -1 }; // chord played into LowRoll

    juce::AudioProcessorEditor* createEditor() override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String&, float) override;
    void timerCallback() override;
    lowroll::Settings readSettings() const;
    BassSynth::Params readSynthParams() const;
    void releaseAll (juce::MidiBuffer& midi, int sampleOffset);

    // pattern handoff message thread -> audio thread
    lowroll::Pattern uiPattern;
    int patternVersion = 0;
    juce::SpinLock patternLock;
    std::vector<lowroll::Note> pendingNotes;
    double pendingLoopBeats = 16.0;
    bool pendingReady = false;

    // chords (message thread)
    ChordSource chordSource = ChordSource::Preset;
    juce::String chordSourceName;
    lowroll::ChordTrack customChords;
    int customBars = 4;

    // audio thread state
    std::vector<lowroll::Note> activeNotes;
    double activeLoopBeats = 16.0;
    BassSynth synth;
    double sampleRate = 44100.0;
    bool wasRunning = false;
    double expectedNextPpq = 0.0;
    double previewPpq = 0.0;
    struct Voice { int pitch; double offPpq; };  // sounding notes and when they end (absolute ppq)
    std::array<Voice, 32> voices {};
    int numVoices = 0;
    std::array<bool, 128> midiHeld {};
    std::array<bool, 128> liveHeld {};
    lowroll::Chord liveChord;
    int liveRootPitch = -1;

    std::atomic<bool> dirty { true };
    std::atomic<bool> progTouched { false };
    bool restoringState = false;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    int lastStepsPerBar = 16;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LowRollProcessor)
};
