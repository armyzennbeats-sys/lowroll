#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const char* const genParamIds[] = { "style", "roll", "bars", "density", "length", "slide", "swing",
                                        "velocity", "key", "scale", "octave", "kick", "kickspace", "fills" };

    juce::StringArray toStringArray (const std::vector<std::string>& v)
    {
        juce::StringArray a;
        for (auto& s : v) a.add (s);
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

    activeNotes.reserve (2048);
    pendingNotes.reserve (2048);
    regenerateNow();
    startTimerHz (20);
}

LowRollProcessor::~LowRollProcessor()
{
    stopTimer();
    for (auto* id : genParamIds)
        apvts.removeParameterListener (id, this);
}

juce::AudioProcessorValueTreeState::ParameterLayout LowRollProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; });

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "style", 1 }, "Style", toStringArray (lowroll::styleNames()), 0));
    layout.add (std::make_unique<AudioParameterInt>    (ParameterID { "roll", 1 }, "Roll", 1, 9999, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "bars", 1 }, "Bars", StringArray { "1", "2", "4", "8" }, 2));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "density", 1 }, "Density", NormalisableRange<float> (0.f, 1.f), 0.5f, pct));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "length", 1 }, "Length", NormalisableRange<float> (0.f, 1.f), 0.5f, pct));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "slide", 1 }, "Slide", NormalisableRange<float> (0.f, 1.f), 0.4f, pct));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "swing", 1 }, "Swing", NormalisableRange<float> (0.f, 1.f), 0.15f, pct));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "velocity", 1 }, "Velocity", NormalisableRange<float> (0.f, 1.f), 0.6f, pct));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key", toStringArray (lowroll::keyNames()), 9));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale", toStringArray (lowroll::scaleNames()), 0));
    layout.add (std::make_unique<AudioParameterInt>    (ParameterID { "octave", 1 }, "Octave", -2, 2, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "kick", 1 }, "Kick", toStringArray (lowroll::kickModeNames()), 0));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "kickspace", 1 }, "Kick space", NormalisableRange<float> (0.f, 1.f), 0.85f, pct));
    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { "fills", 1 }, "Fills", true));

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
lowroll::Settings LowRollProcessor::readSettings() const
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    lowroll::Settings s;
    s.style     = (int) get ("style");
    s.roll      = (int) get ("roll");
    s.bars      = barChoices[juce::jlimit (0, 3, (int) get ("bars"))];
    s.density   = get ("density");
    s.length    = get ("length");
    s.slide     = get ("slide");
    s.swing     = get ("swing");
    s.velocity  = get ("velocity");
    s.key       = (int) get ("key");
    s.scale     = (int) get ("scale");
    s.octave    = (int) get ("octave");
    s.kickMode  = (int) get ("kick");
    s.kickSpace = get ("kickspace");
    s.fills     = get ("fills") > 0.5f;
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

void LowRollProcessor::parameterChanged (const juce::String&, float)
{
    dirty = true;
}

void LowRollProcessor::timerCallback()
{
    if (dirty.exchange (false))
        regenerateNow();
}

void LowRollProcessor::regenerateNow()
{
    uiPattern = lowroll::generate (readSettings());
    ++patternVersion;

    const juce::SpinLock::ScopedLockType lock (patternLock);
    pendingNotes.assign (uiPattern.notes.begin(), uiPattern.notes.end());
    pendingBars = uiPattern.bars;
    pendingReady = true;
}

//==============================================================================
void LowRollProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = newSampleRate;
    synth.prepare (newSampleRate);
    wasRunning = false;
    midiHeld.fill (false);
}

bool LowRollProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void LowRollProcessor::sendAllOff (juce::MidiBuffer& midi, int sampleOffset)
{
    for (int n = 0; n < 128; ++n)
    {
        if (midiHeld[(size_t) n])
        {
            midi.addEvent (juce::MidiMessage::noteOff (1, n), sampleOffset);
            midiHeld[(size_t) n] = false;
        }
    }
    synth.allNotesOff();
}

void LowRollProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    midi.clear(); // incoming MIDI is not used; the output carries the bassline

    {
        const juce::SpinLock::ScopedTryLockType lock (patternLock);
        if (lock.isLocked() && pendingReady)
        {
            if (pendingNotes.size() <= activeNotes.capacity())
                activeNotes.assign (pendingNotes.begin(), pendingNotes.end());
            activeBars = pendingBars;
            pendingReady = false;
        }
    }

    // Where are we?
    bool running = false;
    double ppqStart = 0.0;
    double bpm = 124.0;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (pos->getIsPlaying())
            {
                if (auto ppq = pos->getPpqPosition())
                {
                    running = true;
                    ppqStart = *ppq;
                }
            }
        }
    }
    bpm = juce::jlimit (20.0, 400.0, bpm);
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
    auto* left  = buffer.getWritePointer (0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    float scratch[2048];

    auto renderRange = [&] (int from, int to)
    {
        while (from < to)
        {
            const int n = std::min (to - from, 2048);
            if (synthOn && synth.isActive())
            {
                if (right != nullptr)
                    synth.render (left + from, right + from, n, synthParams);
                else
                {
                    std::fill (scratch, scratch + n, 0.0f);
                    synth.render (left + from, scratch, n, synthParams);
                }
            }
            from += n;
        }
    };

    if (! running)
    {
        if (wasRunning) sendAllOff (midi, 0);
        wasRunning = false;
        playPositionBeats = -1.0;
        renderRange (0, numSamples);
        return;
    }

    if (wasRunning && std::abs (ppqStart - expectedNextPpq) > 0.01)
        sendAllOff (midi, 0); // the host jumped
    wasRunning = true;

    const double ppqEnd = ppqStart + numSamples * ppqPerSample;
    expectedNextPpq = ppqEnd;
    const double loopLen = activeBars * 4.0;
    playPositionBeats = ppqStart - std::floor (ppqStart / loopLen) * loopLen;

    struct Ev { int sample; bool on; int pitch; float vel; bool slide; };
    std::array<Ev, 512> events;
    int numEvents = 0;
    auto toSample = [&] (double ppq) { return juce::jlimit (0, numSamples - 1, (int) ((ppq - ppqStart) / ppqPerSample)); };

    const long firstLoop = (long) std::floor (ppqStart / loopLen) - 1;
    const long lastLoop  = (long) std::floor (ppqEnd / loopLen);
    for (const auto& n : activeNotes)
    {
        for (long k = firstLoop; k <= lastLoop && numEvents < (int) events.size() - 2; ++k)
        {
            const double on = (double) k * loopLen + n.start;
            const double off = on + n.length;
            if (on >= ppqStart && on < ppqEnd)
                events[(size_t) numEvents++] = { toSample (on), true, n.pitch, n.velocity, n.slide };
            if (off >= ppqStart && off < ppqEnd)
                events[(size_t) numEvents++] = { toSample (off), false, n.pitch, 0.0f, false };
        }
    }
    std::sort (events.begin(), events.begin() + numEvents, [] (const Ev& a, const Ev& b)
    {
        if (a.sample != b.sample) return a.sample < b.sample;
        return ! a.on && b.on; // offs first
    });

    int pos = 0;
    for (int i = 0; i < numEvents; ++i)
    {
        const auto& e = events[(size_t) i];
        renderRange (pos, e.sample);
        pos = e.sample;
        if (e.on)
        {
            synth.noteOn (e.pitch, e.vel, e.slide);
            midi.addEvent (juce::MidiMessage::noteOn (1, e.pitch, e.vel), e.sample);
            midiHeld[(size_t) e.pitch] = true;
        }
        else
        {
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
juce::File LowRollProcessor::writeMidiFile() const
{
    constexpr int ticksPerBeat = 960;
    juce::MidiMessageSequence seq;
    for (const auto& n : uiPattern.notes)
    {
        const double on = n.start * ticksPerBeat;
        const double off = (n.start + n.length) * ticksPerBeat;
        seq.addEvent (juce::MidiMessage::noteOn (1, n.pitch, n.velocity), on);
        seq.addEvent (juce::MidiMessage::noteOff (1, n.pitch), off);
    }
    seq.updateMatchedPairs();

    juce::MidiFile file;
    file.setTicksPerQuarterNote (ticksPerBeat);
    file.addTrack (seq);

    auto s = readSettings();
    auto name = juce::String ("LowRoll ") + juce::String (lowroll::styleNames()[(size_t) s.style]).replace (" / ", " and ")
              + " Roll " + juce::String (s.roll) + " " + juce::String (lowroll::keyNames()[(size_t) s.key])
              + " " + juce::String (lowroll::scaleNames()[(size_t) s.scale]) + ".mid";
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("LowRoll MIDI");
    dir.createDirectory();
    auto out = dir.getChildFile (name.replaceCharacters ("#", "s"));
    out.deleteFile();
    if (auto stream = out.createOutputStream())
        file.writeTo (*stream);
    return out;
}

//==============================================================================
void LowRollProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void LowRollProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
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
