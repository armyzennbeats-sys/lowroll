#pragma once
#include <vector>
#include <string>
#include "Harmony.h"

namespace lowroll
{
    // Note roles: how a bass note relates to the chord playing under it
    enum Role : char
    {
        RRoot = 'r', RFifth = 'f', ROctave = 'o', RThird = 't', RSeventh = 's', RNinth = 'n',
        RApproach = 'a', RPassing = 'p', RWalk = 'w', RGhost = 'g'
    };

    struct Note
    {
        double start  = 0.0;  // in beats (quarter notes) from the pattern start
        double length = 0.25; // in beats
        int    pitch  = 36;   // MIDI note number
        float  velocity = 0.8f;
        bool   slide  = false; // glide into this note from the previous one
        bool   ghost  = false;
        char   role   = RRoot;
        int    rel    = 0;     // semitones above the chord's root pitch (for live chord following)
    };

    struct Settings
    {
        int   style     = 0;
        int   roll      = 1;
        int   bars      = 4;
        float density   = 0.5f;
        float length    = 0.5f;
        float slide     = 0.4f;
        float swing     = 0.15f;
        float velocity  = 0.6f;
        float complexity = 0.4f; // 0 = roots and octaves only ... 1 = sevenths, approach and passing notes
        float rolls     = 0.0f;  // chance of splitting notes into quick double hits
        int   key       = 9;     // 0 = C
        int   scale     = 0;
        int   octave    = 0;
        int   kickMode  = 0;     // 0 style default, 1 four on the floor, 2 two-step, 3 none, 4 electro
        float kickSpace = 0.85f;
        bool  fills     = true;
        int   stepsPerBar = 16;  // 16 for 4/4; follows the DAW's time signature
        ChordTrack chords;       // empty = key only
    };

    struct Pattern
    {
        std::vector<Note> notes;
        int bars = 4;
        int stepsPerBar = 16;
        std::vector<int> kickSteps; // steps within a bar where the kick hits
        ChordTrack chords;          // the chords the bassline was written to
    };

    Pattern generate (const Settings& s);
    int engineSelfCheck(); // number of malformed style templates (tests)

    // Pitch for a note when following a chord played live (real-time safe)
    int followPitch (const Note& n, const Chord& c, int octave, int& prevRootPitch);

    const std::vector<std::string>& styleNames();
    const std::vector<std::string>& styleTempos();  // typical tempo per style, e.g. "124-132 BPM"
    std::pair<int, int> styleTempoRange (int style);
    const std::vector<std::string>& styleSounds();  // suggested built-in sound per style
    float styleSwing (int style);                    // default swing knob value per style
    float styleComplexity (int style);
    const std::vector<std::string>& scaleNames();
    const std::vector<std::string>& keyNames();
    const std::vector<std::string>& kickModeNames();
    const std::vector<int>& scaleIntervals (int scale);
}
