#pragma once
#include <vector>
#include <string>

namespace lowroll
{
    struct Note
    {
        double start  = 0.0;  // in beats (quarter notes) from the pattern start
        double length = 0.25; // in beats
        int    pitch  = 36;   // MIDI note number
        float  velocity = 0.8f;
        bool   slide  = false; // glide into this note from the previous one
        bool   ghost  = false;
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
        int   key       = 9;   // 0 = C
        int   scale     = 0;
        int   octave    = 0;
        int   kickMode  = 0;   // 0 style default, 1 four on the floor, 2 two-step, 3 none, 4 electro
        float kickSpace = 0.85f;
        bool  fills     = true;
    };

    struct Pattern
    {
        std::vector<Note> notes;
        int bars = 4;
        std::vector<int> kickSteps; // 16th steps within a bar where the kick hits
    };

    Pattern generate (const Settings& s);

    const std::vector<std::string>& styleNames();
    const std::vector<std::string>& styleTempos();  // typical tempo per style
    const std::vector<std::string>& styleSounds();  // suggested built-in sound per style
    const std::vector<std::string>& scaleNames();
    const std::vector<std::string>& keyNames();
    const std::vector<std::string>& kickModeNames();
}
