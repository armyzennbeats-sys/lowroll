#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const char* const genParamIds[] = { "style", "roll", "bars", "density", "length", "slide", "swing", "velocity", "key",
                                        "scale", "octave", "kick", "kickspace", "fills", "complexity", "rolls", "prog" };

    juce::StringArray toStringArray (const std::vector<std::string>& v)
    {
        juce::StringArray a;
        for (auto& s : v) a.add (s);
        return a;
    }
    juce::StringArray progNames()
    {
        juce::StringArray a;
        for (auto& p : lowroll::progressions()) a.add (p.name);
        return a;
    }

    const int barChoices[] = { 1, 2, 4, 8 };
}

LowRollProcessor::LowRollProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "LowRoll", createLayout())
{
    for (auto* id : genParamIds)
        apvts.addParameterListener (id, this);

    activeNotes.reserve (4096);
    pendingNotes.reserve (4096);
    regenerateNow();
    startTimerHz (20);
}

LowRollProcessor::~LowRollProcessor()
{
    alive->store (false);
    stopTimer();
    for (auto* id : genParamIds)
        apvts.removeParameterListener (id, this);
}

juce::AudioProcessorValueTreeState::ParameterLayout LowRollProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; });
    auto swingText = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (50.0f + v * 25.0f)) + "%"; });

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "style", 1 }, "Style", toStringArray (lowroll::styleNames()), 0));
    layout.add (std::make_unique<AudioParameterInt>    (ParameterID { "roll", 1 }, "Roll", 1, 9999, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "bars", 1 }, "Bars", StringArray { "1", "2", "4", "8" }, 2));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "density", 1 }, "Density", NormalisableRange<float> (0.f, 1.f), 0.5f, pct));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "length", 1 }, "Length", NormalisableRange<float> (0.f, 1.f), 0.5f, pct));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "slide", 1 }, "Slide", NormalisableRange<float> (0.f, 1.f), 0.4f, pct));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "swing", 1 }, "Swing", NormalisableRange<float> (0.f, 1.f), lowroll::styleSwing (0), swingText));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "velocity", 1 }, "Velocity", NormalisableRange<float> (0.f, 1.f), 0.6f, pct));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key", toStringArray (lowroll::keyNames()), 9));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale", toStringArray (lowroll::scaleNames()), 0));
    layout.add (std::make_unique<AudioParameterInt>    (ParameterID { "octave", 1 }, "Octave", -2, 2, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "kick", 1 }, "Kick", toStringArray (lowroll::kickModeNames()), 0));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "kickspace", 1 }, "Kick space", NormalisableRange<float> (0.f, 1.f), 0.85f, pct));
    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { "fills", 1 }, "Fills", true));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "complexity", 1 }, "Simple / Complex", NormalisableRange<float> (0.f, 1.f), lowroll::styleComplexity (0), pct));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "rolls", 1 }, "Rolls", NormalisableRange<float> (0.f, 1.f), 0.0f, pct));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "prog", 1 }, "Chords", progNames(), 0));
    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { "follow", 1 }, "Follow played chords", false));

    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { "synth", 1 }, "Built-in synth", true));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "wave", 1 }, "Sound", StringArray { "Saw", "Square", "Saw + Sub", "Sine + Click", "808", "Log Drum" }, 2));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "cutoff", 1 }, "Cutoff", NormalisableRange<float> (40.f, 8000.f, 0.f, 0.3f), 350.f,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v >= 1000.f ? String (v / 1000.f, 1) + " kHz" : String (roundToInt (v)) + " Hz"; })));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "reso", 1 }, "Resonance", NormalisableRange<float> (0.f, 1.f), 0.35f, pct));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "envamt", 1 }, "Env amount", NormalisableRange<float> (0.f, 1.f), 0.45f, pct));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "decay", 1 }, "Decay", NormalisableRange<float> (0.03f, 1.5f, 0.f, 0.5f), 0.22f,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 1000.f)) + " ms"; })));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "sustain", 1 }, "Sustain", NormalisableRange<float> (0.f, 1.f), 0.55f, pct));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "glide", 1 }, "Glide", NormalisableRange<float> (5.f, 300.f, 0.f, 0.5f), 60.f,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " ms"; })));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "drive", 1 }, "Drive", NormalisableRange<float> (0.f, 1.f), 0.25f, pct));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "volume", 1 }, "Volume", NormalisableRange<float> (-36.f, 6.f), -6.f,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
    return layout;
}

//==============================================================================
lowroll::ChordTrack LowRollProcessor::currentChords() const
{
    const int bars = barChoices[juce::jlimit (0, 3, (int) apvts.getRawParameterValue ("bars")->load())];
    if (chordSource == ChordSource::Preset)
        return lowroll::progressionTrack ((int) apvts.getRawParameterValue ("prog")->load(),
                                          (int) apvts.getRawParameterValue ("key")->load(), bars);
    // tile the dropped / edited chords over the loop
    lowroll::ChordTrack out;
    const double loop = bars * 4.0, len = customBars * 4.0;
    if (customChords.empty() || len <= 0) return out;
    for (double offset = 0; offset < loop - 1e-6; offset += len)
        for (auto sp : customChords)
        {
            if (sp.start + offset >= loop - 1e-6) break;
            sp.start += offset;
            sp.length = std::min (sp.length, loop - sp.start);
            out.push_back (sp);
        }
    return out;
}

lowroll::Settings LowRollProcessor::readSettings() const
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    lowroll::Settings s;
    s.style      = (int) get ("style");
    s.roll       = (int) get ("roll");
    s.bars       = barChoices[juce::jlimit (0, 3, (int) get ("bars"))];
    s.density    = get ("density");
    s.length     = get ("length");
    s.slide      = get ("slide");
    s.swing      = get ("swing");
    s.velocity   = get ("velocity");
    s.key        = (int) get ("key");
    s.scale      = (int) get ("scale");
    s.octave     = (int) get ("octave");
    s.kickMode   = (int) get ("kick");
    s.kickSpace  = get ("kickspace");
    s.fills      = get ("fills") > 0.5f;
    s.complexity = get ("complexity");
    s.rolls      = get ("rolls");
    s.stepsPerBar = hostStepsPerBar.load();
    s.chords     = currentChords();
    return s;
}

BassSynth::Params LowRollProcessor::readSynthParams() const
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    BassSynth::Params p;
    p.wave      = (int) get ("wave");
    p.cutoff    = get ("cutoff");
    p.resonance = get ("reso");
    p.envAmount = get ("envamt");
    p.decay     = get ("decay");
    p.sustain   = get ("sustain");
    p.glideMs   = get ("glide");
    p.drive     = get ("drive");
    p.gain      = juce::Decibels::decibelsToGain (get ("volume"));
    return p;
}

void LowRollProcessor::parameterChanged (const juce::String& id, float)
{
    if (id == "prog") progTouched = true;
    dirty = true;
}

void LowRollProcessor::timerCallback()
{
    if (hostStepsPerBar.load() != lastStepsPerBar) { lastStepsPerBar = hostStepsPerBar.load(); dirty = true; }
    if (progTouched.exchange (false) && ! restoringState && chordSource != ChordSource::Preset)
        chordSource = ChordSource::Preset;   // picking a progression replaces dropped / edited chords
    if (dirty.exchange (false))
        regenerateNow();
}

void LowRollProcessor::regenerateNow()
{
    uiPattern = lowroll::generate (readSettings());
    ++patternVersion;

    const juce::SpinLock::ScopedLockType lock (patternLock);
    pendingNotes.assign (uiPattern.notes.begin(), uiPattern.notes.end());
    pendingLoopBeats = uiPattern.bars * uiPattern.stepsPerBar * 0.25;
    pendingReady = true;
}

void LowRollProcessor::setChordAt (int index, const lowroll::Chord& c)
{
    // editing a chord turns whatever is showing into custom chords
    if (chordSource == ChordSource::Preset)
    {
        customChords = currentChords();
        customBars = barChoices[juce::jlimit (0, 3, (int) apvts.getRawParameterValue ("bars")->load())];
        chordSourceName = juce::String (lowroll::progressions()[(size_t) juce::jlimit (0, (int) lowroll::progressions().size() - 1,
                                        (int) apvts.getRawParameterValue ("prog")->load())].name) + " (edited)";
    }
    if (index < 0 || index >= (int) customChords.size()) return;
    customChords[(size_t) index].chord = c;
    customChords[(size_t) index].confidence = 1.0f;
    if (chordSource != ChordSource::File) chordSource = ChordSource::Custom;
    if (! chordSourceName.endsWith ("(edited)")) chordSourceName += " (edited)";
    dirty = true;
}

void LowRollProcessor::setCustomChords (const lowroll::ChordTrack& t, int bars, const juce::String& name, ChordSource src)
{
    customChords = t;
    customBars = juce::jmax (1, bars);
    chordSourceName = name;
    chordSource = src;
    dirty = true;
}

void LowRollProcessor::usePreset()
{
    chordSource = ChordSource::Preset;
    chordSourceName = {};
    dirty = true;
}

void LowRollProcessor::setStyleFromUser (int style)
{
    auto set = [this] (const char* id, float v) { if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    set ("style", (float) style);
    set ("swing", lowroll::styleSwing (style));
    set ("complexity", lowroll::styleComplexity (style));
}

//==============================================================================
void LowRollProcessor::analyzeFile (const juce::File& f)
{
    if (analyzing.exchange (true)) return;
    const double bpm = hostBpm.load();
    auto aliveFlag = alive;
    juce::Thread::launch ([this, f, bpm, aliveFlag]
    {
        auto result = f.hasFileExtension ("mid;midi") ? lowroll::analyzeMidiFile (f) : lowroll::analyzeAudioFile (f, bpm);
        juce::MessageManager::callAsync ([this, result, aliveFlag]
        {
            if (! aliveFlag->load()) return;
            lastAnalysis = result;
            ++analysisVersion;
            if (result.ok)
            {
                auto set = [this] (const char* id, float v) { if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
                set ("key", (float) result.key.root);
                set ("scale", result.key.minor ? 0.0f : 3.0f);
                const int bi = result.bars <= 1 ? 0 : result.bars <= 2 ? 1 : result.bars <= 4 ? 2 : 3;
                set ("bars", (float) bi);
                setCustomChords (result.chords, result.bars, result.sourceName, ChordSource::File);
                progTouched = false;
            }
            analyzing = false;
        });
    });
}

//==============================================================================
void LowRollProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = newSampleRate;
    synth.prepare (newSampleRate);
    wasRunning = false;
    numVoices = 0;
    midiHeld.fill (false);
    liveHeld.fill (false);
}

bool LowRollProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void LowRollProcessor::releaseAll (juce::MidiBuffer& midi, int sampleOffset)
{
    for (int n = 0; n < 128; ++n)
        if (midiHeld[(size_t) n])
        {
            midi.addEvent (juce::MidiMessage::noteOff (1, n), sampleOffset);
            midiHeld[(size_t) n] = false;
        }
    numVoices = 0;
    synth.allNotesOff();
}

void LowRollProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    // Incoming MIDI: chords played into LowRoll (for Follow). The output carries only the bassline.
    {
        bool changed = false;
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (m.isNoteOn()) { liveHeld[(size_t) m.getNoteNumber()] = true; changed = true; }
            else if (m.isNoteOff()) { liveHeld[(size_t) m.getNoteNumber()] = false; changed = true; }
            else if (m.isAllNotesOff() || m.isAllSoundOff()) { liveHeld.fill (false); changed = true; }
        }
        if (changed)
        {
            bool held[128];
            for (int i = 0; i < 128; ++i) held[i] = liveHeld[(size_t) i];
            liveChord = lowroll::chordFromNotes (held);
            liveChordRoot = liveChord.root; liveChordQuality = liveChord.quality; liveChordBass = liveChord.bass;
        }
    }
    midi.clear();

    {
        const juce::SpinLock::ScopedTryLockType lock (patternLock);
        if (lock.isLocked() && pendingReady)
        {
            if (pendingNotes.size() <= activeNotes.capacity())
                activeNotes.assign (pendingNotes.begin(), pendingNotes.end());
            activeLoopBeats = pendingLoopBeats;
            pendingReady = false;
        }
    }

    // Where are we? Everything is placed from the host's own beat position, so the bassline stays
    // locked to the DAW whatever the tempo, tempo changes, loop points or block size.
    bool running = false;
    double ppqStart = 0.0;
    double bpm = 120.0;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto ts = pos->getTimeSignature())
                if (ts->numerator > 0 && ts->denominator > 0)
                    hostStepsPerBar = juce::jlimit (4, 32, juce::roundToInt (ts->numerator * 16.0 / ts->denominator));
            if (pos->getIsPlaying())
                if (auto ppq = pos->getPpqPosition()) { running = true; ppqStart = *ppq; }
        }
    }
    bpm = juce::jlimit (20.0, 400.0, bpm);
    hostBpm = bpm;
    hostPlaying = running;
    const double ppqPerSample = bpm / 60.0 / sampleRate;

    if (! running && previewOn.load())
    {
        running = true;
        if (! wasRunning) previewPpq = 0.0;
        ppqStart = previewPpq;
        previewPpq += numSamples * ppqPerSample;
    }

    const auto synthParams = readSynthParams();
    const bool synthOn = apvts.getRawParameterValue ("synth")->load() > 0.5f;
    const bool follow = apvts.getRawParameterValue ("follow")->load() > 0.5f;
    const int octave = (int) apvts.getRawParameterValue ("octave")->load();
    auto* left  = buffer.getWritePointer (0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    float scratch[1024];

    auto renderRange = [&] (int from, int to)
    {
        while (from < to)
        {
            const int n = std::min (to - from, 1024);
            if (synthOn && synth.isActive())
            {
                if (right != nullptr) synth.render (left + from, right + from, n, synthParams);
                else { std::fill (scratch, scratch + n, 0.0f); synth.render (left + from, scratch, n, synthParams); }
            }
            from += n;
        }
    };

    if (! running)
    {
        if (wasRunning) releaseAll (midi, 0);
        wasRunning = false;
        playPositionBeats = -1.0;
        renderRange (0, numSamples);
        return;
    }

    const double ppqEnd = ppqStart + numSamples * ppqPerSample;
    // a jump (loop, locate, scrub) or a fresh start: stop what's sounding, then pick up notes already under way
    const bool jumped = wasRunning && std::abs (ppqStart - expectedNextPpq) > std::max (1.0e-3, 4.0 * ppqPerSample);
    const bool chase = ! wasRunning || jumped;
    if (jumped) releaseAll (midi, 0);
    wasRunning = true;
    expectedNextPpq = ppqEnd;

    const double loopLen = activeLoopBeats;
    playPositionBeats = ppqStart - std::floor (ppqStart / loopLen) * loopLen;

    struct Ev { int sample; bool on; int pitch; float vel; bool slide; double offPpq; const lowroll::Note* note; };
    std::array<Ev, 512> events;
    int numEvents = 0;
    auto toSample = [&] (double ppq) { return juce::jlimit (0, numSamples - 1, (int) std::floor ((ppq - ppqStart) / ppqPerSample)); };

    // note-offs: from what is actually sounding, so new patterns never leave a note hanging
    for (int v = 0; v < numVoices; ++v)
        if (voices[(size_t) v].offPpq < ppqEnd && numEvents < (int) events.size())
            events[(size_t) numEvents++] = { toSample (voices[(size_t) v].offPpq), false, voices[(size_t) v].pitch, 0.0f, false, 0.0, nullptr };

    const long firstLoop = (long) std::floor (ppqStart / loopLen) - 1;
    const long lastLoop  = (long) std::floor (ppqEnd / loopLen);
    for (const auto& n : activeNotes)
        for (long k = firstLoop; k <= lastLoop && numEvents < (int) events.size() - 2; ++k)
        {
            const double on = (double) k * loopLen + n.start;
            const double off = on + n.length;
            if (on >= ppqStart && on < ppqEnd)
                events[(size_t) numEvents++] = { toSample (on), true, n.pitch, n.velocity, n.slide, off, &n };
            else if (chase && on < ppqStart && off > ppqStart + 0.0625)
                events[(size_t) numEvents++] = { 0, true, n.pitch, n.velocity, false, off, &n };
        }
    std::sort (events.begin(), events.begin() + numEvents, [] (const Ev& a, const Ev& b)
    {
        if (a.sample != b.sample) return a.sample < b.sample;
        return ! a.on && b.on; // offs first
    });

    auto removeVoice = [this] (int pitch)
    {
        for (int v = 0; v < numVoices; ++v)
            if (voices[(size_t) v].pitch == pitch) { voices[(size_t) v] = voices[(size_t) --numVoices]; return; }
    };

    int pos = 0;
    for (int i = 0; i < numEvents; ++i)
    {
        const auto& e = events[(size_t) i];
        renderRange (pos, e.sample);
        pos = e.sample;
        if (e.on)
        {
            int pitch = e.pitch;
            if (follow && liveChord.valid() && e.note != nullptr)
                pitch = lowroll::followPitch (*e.note, liveChord, octave, liveRootPitch);
            if (midiHeld[(size_t) pitch]) { midi.addEvent (juce::MidiMessage::noteOff (1, pitch), e.sample); removeVoice (pitch); }
            synth.noteOn (pitch, e.vel, e.slide);
            midi.addEvent (juce::MidiMessage::noteOn (1, pitch, e.vel), e.sample);
            midiHeld[(size_t) pitch] = true;
            if (numVoices < (int) voices.size()) voices[(size_t) numVoices++] = { pitch, e.offPpq };
        }
        else
        {
            // only release if this voice is still due (a re-strike may have replaced it)
            bool due = false;
            for (int v = 0; v < numVoices; ++v)
                if (voices[(size_t) v].pitch == e.pitch && voices[(size_t) v].offPpq < ppqEnd) { due = true; break; }
            if (! due) continue;
            removeVoice (e.pitch);
            synth.noteOff (e.pitch);
            if (midiHeld[(size_t) e.pitch])
            {
                midi.addEvent (juce::MidiMessage::noteOff (1, e.pitch), e.sample);
                midiHeld[(size_t) e.pitch] = false;
            }
        }
    }
    renderRange (pos, numSamples);
}

//==============================================================================
namespace
{
    juce::String baseName (const lowroll::Settings& s)
    {
        return juce::String ("LowRoll ") + juce::String (lowroll::styleNames()[(size_t) s.style]).replace (" / ", " and ")
             + " Roll " + juce::String (s.roll) + " " + juce::String (lowroll::keyNames()[(size_t) s.key]).replace ("#", "s")
             + " " + juce::String (lowroll::scaleNames()[(size_t) s.scale]);
    }
    juce::File outDir()
    {
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("LowRoll MIDI");
        dir.createDirectory();
        return dir;
    }
    juce::File writeSeq (const juce::MidiMessageSequence& seq, const juce::String& name, double bpm, int stepsPerBar)
    {
        juce::MidiFile file;
        file.setTicksPerQuarterNote (960);
        juce::MidiMessageSequence meta;
        meta.addEvent (juce::MidiMessage::timeSignatureMetaEvent (juce::jmax (1, stepsPerBar / 4), 4), 0);
        if (bpm > 0) meta.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::lround (60000000.0 / bpm)), 0);
        meta.addEvent (juce::MidiMessage::textMetaEvent (3, name), 0);
        juce::MidiMessageSequence all = seq;
        all.addSequence (meta, 0);
        all.updateMatchedPairs();
        file.addTrack (all);
        auto out = outDir().getChildFile (name + ".mid");
        out.deleteFile();
        if (auto stream = out.createOutputStream()) file.writeTo (*stream);
        return out;
    }
}

juce::File LowRollProcessor::writeMidiFile() const
{
    constexpr int tpq = 960;
    juce::MidiMessageSequence seq;
    for (const auto& n : uiPattern.notes)
    {
        seq.addEvent (juce::MidiMessage::noteOn (1, n.pitch, n.velocity), std::round (n.start * tpq));
        seq.addEvent (juce::MidiMessage::noteOff (1, n.pitch), std::round ((n.start + n.length) * tpq));
    }
    auto s = readSettings();
    return writeSeq (seq, baseName (s), hostBpm.load(), uiPattern.stepsPerBar);
}

juce::File LowRollProcessor::writeChordsMidiFile() const
{
    constexpr int tpq = 960;
    juce::MidiMessageSequence seq;
    double prevAvg = 62.0;
    for (const auto& sp : uiPattern.chords)
    {
        if (! sp.chord.valid()) continue;
        // pick the inversion that moves least from the last chord, kept between E3 and E5
        std::vector<int> pcs;
        for (int iv : lowroll::intervalsOf (sp.chord.quality)) pcs.push_back ((sp.chord.root + iv) % 12);
        std::vector<int> notes; double bestDist = 1e9;
        for (size_t inv = 0; inv < pcs.size(); ++inv)
            for (int base = 52; base <= 64; base += 12)
            {
                std::vector<int> v; int last = base - 1;
                for (size_t k = 0; k < pcs.size(); ++k)
                {
                    const int pc = pcs[(inv + k) % pcs.size()];
                    int p = last + 1 + ((pc - (last + 1)) % 12 + 12) % 12;
                    v.push_back (p); last = p;
                }
                if (v.back() > 79) continue;
                double avg = 0; for (int x : v) avg += x; avg /= (double) v.size();
                if (std::abs (avg - prevAvg) < bestDist) { bestDist = std::abs (avg - prevAvg); notes = v; }
            }
        if (notes.empty()) continue;
        double avg = 0; for (int x : notes) avg += x; prevAvg = avg / (double) notes.size();
        for (int p : notes)
        {
            seq.addEvent (juce::MidiMessage::noteOn (1, p, 0.7f), std::round (sp.start * tpq));
            seq.addEvent (juce::MidiMessage::noteOff (1, p), std::round ((sp.start + sp.length) * tpq) - 1);
        }
    }
    auto s = readSettings();
    return writeSeq (seq, baseName (s) + " chords", hostBpm.load(), uiPattern.stepsPerBar);
}

juce::File LowRollProcessor::renderAudioFile()
{
    const double sr = 44100.0;
    const double bpm = hostBpm.load() > 20 ? hostBpm.load() : 124.0;
    const double loop = uiPattern.bars * uiPattern.stepsPerBar * 0.25;
    const int loopSamples = (int) std::lround (loop * 60.0 / bpm * sr);
    // render two loops and keep the second, so notes ringing over the loop point are in the file
    juce::AudioBuffer<float> buf (2, loopSamples * 2);
    buf.clear();
    BassSynth s;
    s.prepare (sr);
    auto params = readSynthParams();
    struct E { int t; bool on; int pitch; float vel; bool slide; };
    std::vector<E> ev;
    for (int k = 0; k < 2; ++k)
        for (auto& n : uiPattern.notes)
        {
            ev.push_back ({ (int) std::lround ((k * loop + n.start) * 60.0 / bpm * sr), true, n.pitch, n.velocity, n.slide });
            ev.push_back ({ (int) std::lround ((k * loop + n.start + n.length) * 60.0 / bpm * sr), false, n.pitch, 0, false });
        }
    std::stable_sort (ev.begin(), ev.end(), [] (const E& a, const E& b) { return a.t < b.t || (a.t == b.t && ! a.on && b.on); });
    int pos = 0;
    auto render = [&] (int to) { to = std::min (to, buf.getNumSamples()); if (to > pos) s.render (buf.getWritePointer (0) + pos, buf.getWritePointer (1) + pos, to - pos, params); pos = std::max (pos, to); };
    for (auto& e : ev)
    {
        render (e.t);
        if (e.on) s.noteOn (e.pitch, e.vel, e.slide); else s.noteOff (e.pitch);
    }
    render (buf.getNumSamples());
    juce::AudioBuffer<float> out (2, loopSamples);
    for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, 0, buf, ch, loopSamples, loopSamples);

    auto file = outDir().getChildFile (baseName (readSettings()) + " " + juce::String ((int) std::lround (bpm)) + "bpm.wav");
    file.deleteFile();
    juce::WavAudioFormat wav;
    if (auto os = file.createOutputStream())
    {
        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0));
        if (writer != nullptr)
        {
            os.release();
            writer->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
        }
    }
    return file;
}

//==============================================================================
void LowRollProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.removeChild (state.getChildWithName ("Chords"), nullptr);
    juce::ValueTree ch ("Chords");
    ch.setProperty ("source", (int) chordSource, nullptr);
    ch.setProperty ("name", chordSourceName, nullptr);
    ch.setProperty ("bars", customBars, nullptr);
    for (auto& sp : customChords)
    {
        juce::ValueTree c ("Span");
        c.setProperty ("start", sp.start, nullptr);
        c.setProperty ("length", sp.length, nullptr);
        c.setProperty ("root", sp.chord.root, nullptr);
        c.setProperty ("quality", sp.chord.quality, nullptr);
        c.setProperty ("bass", sp.chord.bass, nullptr);
        c.setProperty ("conf", sp.confidence, nullptr);
        juce::String alts;
        for (auto& a : sp.alternatives) alts << a.root << ":" << a.quality << ":" << a.bass << ";";
        c.setProperty ("alts", alts, nullptr);
        ch.appendChild (c, nullptr);
    }
    state.appendChild (ch, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void LowRollProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml (*xml);
    auto ch = tree.getChildWithName ("Chords");
    restoringState = true;
    customChords.clear();
    if (ch.isValid())
    {
        chordSource = (ChordSource) juce::jlimit (0, 2, (int) ch.getProperty ("source", 0));
        chordSourceName = ch.getProperty ("name").toString();
        customBars = juce::jmax (1, (int) ch.getProperty ("bars", 4));
        for (auto c : ch)
        {
            lowroll::ChordSpan sp;
            sp.start = c.getProperty ("start", 0.0);
            sp.length = c.getProperty ("length", 4.0);
            sp.chord.root = c.getProperty ("root", -1);
            sp.chord.quality = c.getProperty ("quality", 0);
            sp.chord.bass = c.getProperty ("bass", -1);
            sp.confidence = c.getProperty ("conf", 1.0f);
            for (auto& tok : juce::StringArray::fromTokens (c.getProperty ("alts").toString(), ";", ""))
            {
                auto parts = juce::StringArray::fromTokens (tok, ":", "");
                if (parts.size() == 3) { lowroll::Chord a; a.root = parts[0].getIntValue(); a.quality = parts[1].getIntValue(); a.bass = parts[2].getIntValue(); sp.alternatives.push_back (a); }
            }
            customChords.push_back (sp);
        }
        tree.removeChild (ch, nullptr);
    }
    else chordSource = ChordSource::Preset;
    apvts.replaceState (tree);
    progTouched = false;
    restoringState = false;
    dirty = true;
}

juce::AudioProcessorEditor* LowRollProcessor::createEditor()
{
    return new LowRollEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new LowRollProcessor();
}
