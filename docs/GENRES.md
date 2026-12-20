# LOWROLL genre specs (v2)

How each style is tuned, and where each rule came from. Tempo ranges were cross-checked against
Beatport genre charts in December 2026 (BPM and key metadata of the current top tracks) as well as
production guides and genre histories. Where a source gives a number we use it; where it describes a
feel, the setting below is our reading of it and is marked *(our reading)*.

The big change in v2 is **chord awareness**: every bass note is written as a *role* (root, fifth,
octave, third, seventh, approach, passing note) and turned into a pitch from the chord that is playing
at that moment. Chords come from a progression you pick, a MIDI or audio file you drop in, or chords
you play into LowRoll live.

| Style | Tempo (plugin hint) | Kick | Swing (MPC %) | Bass character |
|---|---|---|---|---|
| Tech House | 124-132 | 4x4 | 57 | Offbeat 16ths, rolling root/5th/octave figure, chromatic walk fills |
| Latin Tech House | 125-129 | 4x4 | 58 | Tumbao anticipation (beat 2& and 4), clave-locked, pushes into the next chord |
| Minimal Deep Tech | 124-132 | 4x4 | 56 | Few long sliding notes, or the 3-note rolling figure; roots and fifths |
| Minimal Bass | 124-130 | 4x4 | 55 | Short bouncy sub notes, lots of space, octave hops |
| Funk / Disco House | 118-128 | 4x4 | 54 | Plays with the kick, octave jumps, minor 7th, dead notes, 16th push before chord changes |
| UK Garage | 130-138 | 2-step (1 and 3&) | 62-66 | Long subby notes with slides, 2-4 bar phrases from very few notes, heavy shuffle |
| Amapiano | 110-115 | soft 4x4 | 58 | Log drum talking around the beat, root/3rd/5th + octave leaps, glide between notes |
| Afro House | 120-125 | 4x4 | 56 | Rolling syncopated motif, 3-against-4 groupings, follows chord root with passing notes |
| Miami Bass | 120-135 | broken electro | 52 | Long booming 808 notes on the kick pattern, simple root-heavy |
| Progressive House | 121-127 | 4x4 | 51 | Offbeat 8ths, rolling 16ths and 3+3+2 syncopation, mostly root and octave |

## Tech House
- Tempo: classic guides give 124-128; the Beatport Tech House top 100 in Dec 2026 sits mostly at
  128-132 BPM, so the hint now reads 124-132.
- Rolling bassline (Producer School, "Chris Stussy 3-note pattern"): 16-slot grid with tonic on the
  kick, fifth / tonic / octave / tonic on slots 5-8 and 13-16; downbeat notes ~60 % of a 16th,
  offbeats 90-100 %, fillers 70-80 %; velocities ~110 on downbeats, ~90 on offbeats, 70-80 others;
  swing 56-58 %; bar 4 fill = chromatic walk from the fifth up to the next tonic.
  -> rolling templates (marked to play *with* the kick), velocity and length tables, chromatic fills.
- Splice: minor key, occasional chromatic passing tones and grit. -> passing/approach roles.
- Offbeat bass between kicks (Attack Magazine) -> classic offbeat templates.

## Latin Tech House
- Latin house is "120 and higher, many popular tracks 125-128" (Native Instruments); Latin Tech
  releases in Beatport's Tech House chart sit at 128-129.
- Tumbao is the basic Afro-Cuban bass rhythm, locked to the clave (Wikipedia: Tumbao; Grooves &
  Sushi: tumbao lines up with the 3-side of son clave). Bass anticipates the next chord tone
  (Clark College Latin rhythm clinic). -> templates on clave steps (0, 3, 6, 10, 12) and the
  tumbao "2&, 4" figure, plus chord anticipation: notes near the end of a chord take the next chord.

## Minimal Deep Tech
- Beatport Minimal / Deep Tech: 124-132 (Rossi., Chris Stussy, Toman releases 124-132).
- Restraint, negative space, groove from note length (beatstorapon, Samplesound guides).
  -> long held notes with slides, low density, 2-bar motifs, plus the Stussy rolling figure.

## Minimal Bass
- Stripped-back sub that "needs to be dirty but properly separated from the kick" (NI micro-house
  guide). -> short notes, few per bar, high kick space, octave hops. *(our reading)*

## Funk / Disco House
- French / disco house 110-130 BPM (Wikipedia), disco house 118-128 (Melodigging); Beatport Nu Disco
  top tracks 120-129.
- Daft Punk basslines (Attack Magazine): chord changes land on the 16th *before* the downbeat; minor
  7th and octave; slides; dead notes; bass hitting with the kick and adding the octave between kicks.
  -> kick-locked octave templates, b7 role, ghost notes, 16th pushes into chord changes.
- Disco house: melodic syncopated lines with octave jumps and walking figures (Melodigging).

## UK Garage
- Around 130 BPM, 130-138 (Wikipedia, Orphiq); NI tutorial uses 132; Beatport UKG top 100 at 129-136.
- 2-step kick on beat 1 and halfway through beat 3 (NI, Reason Studios: steps 1 and 11).
- Swing: late 16ths give the shuffle (NI). Bass: big subby, repetitive; NI example uses only three
  notes over four bars; reese / "dred" basses from jungle (NI, Mixmag).
  -> long notes, high slide, 2-4 bar motifs with a low pitch-variety cap, MPC 62-66 % shuffle.

## Amapiano
- Tempo 110-115, most often ~112 (audio.com, Roland 108-115 with 112 start, Splice 110-115);
  Beatport Amapiano top 100 at 112-114.
- Log drum is "the 808 of amapiano", plays around the beat, melodic: root / 3rd / 5th, octave leaps,
  the glide between notes is the punch; short ~70 ms decay; follows the chord progression
  (Roland, musicproductionwiki, beatkey). Fills on the "and of 4".
- Chords: jazzy 7ths and 9ths on Rhodes; NI example Fm7 - C#maj7 - G#maj7 - Gm7.
  -> syncopated templates, glide ~0.95, 3rds and octave leaps, "i7 - VImaj7 - IIImaj7 - ii7" preset.

## Afro House
- 120-122 with 122 modal (Producer School 2026), NI range 110-125; Beatport Afro House 120-126.
- Percussion carries the groove; bass "tends to roll: syncopated, sustained, following the chord
  root with passing notes" (Orphiq). NI example: one-chord G minor groove, bass mostly G with a
  pickup to C and D. -> rolling syncopated motifs, dotted-8th (3-against-4) groupings, passing notes.

## Miami Bass
- 808 drums always; long sustained 808 kick; tempos 100-140, often 120-140 (Wikipedia, Dubspot);
  Dynamix II settled on 118 as a compromise (Roland). Broken electro beat (Electronic Music Wiki).
  -> bass on the electro kick steps (0, 6, 10), long notes, root-heavy; kick space 0.

## Progressive House
- 122-128 (EDMProd, Melodigging), NI suggests 126-128; Beatport Progressive top 100 at 121-127.
- Classic (Sasha & Digweed era): dub-influenced rolling basslines, offbeat 8ths with filter movement;
  modern: syncopated mid-bass patterns (EDMProd, Last.fm). -> offbeat, rolling and 3+3+2 templates.

## Chord awareness (from the user feedback and BassSauce)
- House-family basslines must follow the chord progression, not just the key (user feedback);
  "by using notes from your chords you know every note works with the progression", then add
  passing notes between roots (Plugin Boutique). Kerri Chandler sometimes holds a pedal bass under
  moving chords (Attack Magazine) -> "Pedal" option.
- Deep house harmony: minor 7 tonic, major 7 on IV/VI, parallel 7th/9th chords (Attack Magazine,
  D-Lish, Mode Audio) -> progression presets.
- BassSauce (heysungwoo.com and tutorial): drop a loop / audio / MIDI, it finds tempo, key and every
  chord change with confidence and 3 alternatives per chord, editable chord cards with a bass-note
  choice, "Simple <-> Complex" (roots only -> fifths, sevenths, approach notes), "On kick", "Rolls",
  "Follow my chords". LOWROLL implements its own version of each of these.
