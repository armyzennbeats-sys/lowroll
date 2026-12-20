#pragma once
// Finds tempo, key and chord changes in a dropped audio loop or MIDI file.
#include <juce_audio_formats/juce_audio_formats.h>
#include "Harmony.h"

namespace lowroll
{
    struct Analysis
    {
        bool ok = false;
        juce::String error, sourceName;
        bool fromAudio = false;
        double bpm = 0.0;            // tempo found in the file (audio), 0 for MIDI
        bool matchesProject = false; // the loop is a whole number of bars at the project tempo
        int bars = 4;
        KeyGuess key;
        ChordTrack chords;           // beats from the loop start, with confidence and alternatives
        bool melodyOnly = false;     // MIDI with single notes: chords were inferred from the melody
    };

    // Chroma for a stretch of audio, for tests and the analyzer
    struct ChromaFrame { float pc[12]; float bass[12]; float energy; };

    Analysis analyzeMidiFile (const juce::File& file);
    Analysis analyzeAudioFile (const juce::File& file, double projectBpm);
    // Exposed for tests: analyse samples already in memory
    Analysis analyzeAudioBuffer (const juce::AudioBuffer<float>& buffer, double sampleRate, double projectBpm, const juce::String& name);

    // Shared last step: per-segment pitch-class energy -> smoothed chord track
    ChordTrack chordsFromSegments (const std::vector<std::array<float, 12>>& seg, const std::vector<int>& segBass,
                                   const std::vector<float>& segEnergy, double segBeats);

    bool isAnalyzableFile (const juce::File& f);
}
