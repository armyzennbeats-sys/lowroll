Plugins are now listed under the vendor name **World Is Bond** in your DAW (Logic: AU Instruments > World Is Bond). Existing projects keep working.

## LOWROLL 2.0
- **Chord aware**: the bassline follows a chord progression, not just the key. Pick one of 17 progressions,
  drop an audio loop or MIDI file to find its chords (tempo, key, every chord change, with alternatives), edit
  any chord, or play chords in live with FOLLOW.
- **All 10 genres retuned** from research (Beatport chart tempos, production guides, genre histories): see docs/GENRES.md.
- **Simple / Complex**, **Rolls**, per-style swing, DRAG CHORDS and DRAG AUDIO.
- **Rock-solid timing**: placed from FL's song position, sample-accurate, through tempo changes, loops, jumps and time signatures; no hanging notes when you change the bassline mid-play.
- New look with a touch of West Coast lowrider.

## Install on Mac (recommended, no Apple warning)

Quit your DAW, open **Terminal** and paste:

```
curl -fsSL https://raw.githubusercontent.com/armyzennbeats-sys/lowroll/main/install.sh | bash
```

This installs or updates **LowRoll**, **LowFlow** and **Cordz**. Then rescan plugins in your DAW
(FL Studio: Options > Manage plugins > Find installed plugins).

## Manual download

If you download `LowRoll-macOS.zip` below with a web browser, macOS will say it
"can't be opened because Apple cannot check it for malicious software".
After copying `LowRoll.vst3` into `~/Library/Audio/Plug-Ins/VST3/`, run this in Terminal to allow it:

```
xattr -cr ~/Library/Audio/Plug-Ins/VST3/LowRoll.vst3
```
