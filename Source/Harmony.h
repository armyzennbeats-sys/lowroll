#pragma once
// LOWROLL harmony: chords, chord detection from pitch-class weights, key finding and
// progression presets. Plain C++, no JUCE, real-time safe where marked.
#include <array>
#include <string>
#include <vector>

namespace lowroll
{
    enum Quality { QMaj = 0, QMin, Q7, QMaj7, QMin7, QMin9, QMaj9, QSus4, QSus2, QDim, QHalfDim, Q6, QMin6, Q9, NumQualities };

    struct Chord
    {
        int root = -1;      // pitch class 0..11, -1 = no chord
        int quality = QMin;
        int bass = -1;      // slash bass pitch class, -1 = root

        bool valid() const { return root >= 0; }
        int  bassPc() const { return bass >= 0 ? bass : root; }
        bool operator== (const Chord& o) const { return root == o.root && quality == o.quality && bass == o.bass; }
        bool operator!= (const Chord& o) const { return ! (*this == o); }
    };

    // Chord-tone intervals (semitones above the root)
    int  thirdOf   (int quality);   // 3 or 4; sus4 -> 5, sus2 -> 2
    int  fifthOf   (int quality);   // 7; dim / m7b5 -> 6
    int  seventhOf (int quality);   // 10 / 11 / 9 (dim6), -1 if the chord has none
    int  ninthOf   (int quality);   // 2 if the chord has a 9th, else -1
    bool isMinorish (int quality);  // minor third
    std::vector<int> intervalsOf (int quality);

    std::string qualitySuffix (int quality);           // "m7", "maj7", ...
    std::string chordName (const Chord& c, bool flats = false);  // "Am7", "F/A", "Bbmaj7", "N.C."
    const char* pcName (int pc, bool flats = false);             // "C", "C#" / "Db" ...
    bool keyUsesFlats (int keyRoot, bool minor);                 // F, Bb, Eb ... major; D, G, C ... minor

    // A chord placed on the timeline of the loop, in beats
    struct ChordSpan
    {
        double start = 0.0, length = 4.0;
        Chord chord;
        float confidence = 1.0f;
        std::vector<Chord> alternatives;   // next best guesses (analysis)
    };
    using ChordTrack = std::vector<ChordSpan>;

    // Chord at a beat position (wraps the loop). Returns an invalid chord for an empty track.
    const ChordSpan* chordAt (const ChordTrack& t, double beat, double loopBeats);

    // ---- detection ----
    struct ChordGuess { Chord chord; float score = 0.0f; };
    // weights: energy per pitch class; bassPc: lowest prominent pitch class or -1.
    // Writes up to maxOut guesses (best first). Real-time safe (no allocation).
    int detectChord (const float weights[12], int bassPc, ChordGuess* out, int maxOut);
    // Chord from a set of held MIDI notes (live follow). Real-time safe.
    Chord chordFromNotes (const bool held[128]);

    // ---- key ----
    struct KeyGuess { int root = 9; bool minor = true; float confidence = 0.0f; };
    KeyGuess detectKey (const float weights[12]);
    // Key from a chord track (chord tones in the scale, tonic chords, the first chord) plus pitch-class energy
    KeyGuess keyFromChords (const ChordTrack& t, const float weights[12]);
    // Drop a 7th / 9th that is too quiet in the weights to be real
    int simplifyQuality (const Chord& c, const float weights[12]);

    // ---- progressions ----
    struct ProgStep { int degree; int quality; };      // degree = semitones above the key root
    struct Progression
    {
        std::string name;       // shown in the menu, e.g. "i7 - iv7"
        std::string feel;       // short description
        bool minorKey = true;
        std::vector<ProgStep> steps;
        unsigned genres = 0;    // bitmask of styles it suits
    };
    const std::vector<Progression>& progressions();
    // Lay a progression over the loop (one chord per bar, or per half/two bars as it fits)
    ChordTrack progressionTrack (int progIndex, int keyRoot, int bars);
}
