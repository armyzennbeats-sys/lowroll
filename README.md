# LowRoll

v2: chord-aware basslines (progressions, dropped audio/MIDI analysis, live chord following), 10 researched genres, sample-accurate DAW sync. Genre notes: docs/GENRES.md.

A house bassline generator plugin (VST3 / AU / Standalone) with a built-in bass synth.

- 10 styles: Tech House, Latin Tech House, Minimal Deep Tech, Minimal Bass, Funk / Disco House, UK Garage,
  Amapiano, Afro House, Miami Bass, Progressive House
- Built-in synth sounds including an 808 boom and an Amapiano log drum
- Written around the kick: notes stay out of the kick's way
- Density, length, slide, swing, velocity, key, scale, octave, bars, fills
- Every Roll number is a fixed bassline you can come back to
- Plays in sync with your DAW, outputs MIDI, and drags out as a MIDI file

## Install (Mac)

One command installs or updates LowRoll, LowFlow and Cordz with no Apple warning:

```
curl -fsSL https://raw.githubusercontent.com/armyzennbeats-sys/lowroll/main/install.sh | bash
```

## Download

Every push to `main` builds the plugin on GitHub's macOS machines. Get the newest build from
**Releases** (`LowRoll-macOS.zip`) and follow `INSTALL.txt` inside.

## Build it yourself

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
