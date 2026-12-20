#include "PluginEditor.h"

using namespace lowroll;

namespace
{
    constexpr float tlX = 300.0f, tlR = 1156.0f; // timeline columns shared by the chord lane and the roll

    // Roman numeral relative to the key's scale (F in A minor is VI, not bVI)
    juce::String romanFor (const Chord& c, int key, int scale)
    {
        if (! c.valid()) return {};
        static const char* num[] = { "I", "II", "III", "IV", "V", "VI", "VII" };
        const auto& sc = scaleIntervals (scale);
        const int rel = ((c.root - key) % 12 + 12) % 12;
        juce::String s;
        for (size_t d = 0; d < sc.size() && sc.size() == 7; ++d)
            if (sc[d] == rel) { s = num[d]; break; }
        if (s.isEmpty())
        {   // outside the scale: flat or sharp of the nearest degree
            static const int majorDeg[] = { 0, 2, 4, 5, 7, 9, 11 };
            for (int d = 0; d < 7; ++d)
            {
                if (majorDeg[d] == (rel + 1) % 12) { s = juce::String ("b") + num[d]; break; }
                if (majorDeg[d] == (rel + 11) % 12) { s = juce::String ("#") + num[d]; break; }
            }
        }
        if (isMinorish (c.quality)) s = s.toLowerCase();
        if (c.quality == QDim || c.quality == QHalfDim) s += juce::String (juce::CharPointer_UTF8 ("\xc2\xb0"));
        else if (seventhOf (c.quality) >= 0) s += (c.quality == QMaj7 || c.quality == QMaj9) ? "maj7" : "7";
        return s;
    }

    bool scaleIsMinor (int scale) { return scale == 0 || scale == 1 || scale == 2 || scale == 5 || scale == 6; }

    juce::Colour roleColour (char role)
    {
        switch (role)
        {
            case RRoot: return lr::lime;
            case ROctave: return lr::lime.interpolatedWith (lr::cream, 0.35f);
            case RFifth: return lr::cream;
            case RThird: case RSeventh: case RNinth: return lr::gold;
            case RGhost: return lr::dim;
            default: return lr::chromeHi; // approach, passing, walk
        }
    }

    //==========================================================================
    // A button that turns into a file when you drag it out of the plugin
    class DragFileButton : public juce::TextButton
    {
    public:
        DragFileButton (const juce::String& t, std::function<juce::File()> m, const juce::String& tip) : juce::TextButton (t), make (std::move (m))
        {
            setTooltip (tip);
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (dragging || e.getDistanceFromDragStart() < 6) return;
            dragging = true;
            auto f = make();
            if (f.existsAsFile())
                juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
        }
        void mouseUp (const juce::MouseEvent& e) override { dragging = false; juce::TextButton::mouseUp (e); }
        std::function<juce::File()> make;
    private:
        bool dragging = false;
    };

    //==========================================================================
    class PatternView : public juce::Component
    {
    public:
        explicit PatternView (LowRollProcessor& p) : proc (p) {}
        float hop = 0.0f, hopPhase = 0.0f;

        void paint (juce::Graphics& g) override
        {
            auto area = getLocalBounds().toFloat();
            g.setColour (juce::Colour (0xff050606));
            g.fillRoundedRectangle (area, 10);
            const auto& pat = proc.getUiPattern();
            const double loop = pat.bars * pat.stepsPerBar * 0.25;
            const float w = area.getWidth(), h = area.getHeight();
            auto xOf = [&] (double beat) { return (float) (beat / loop) * w; };
            // chord bands
            for (size_t i = 0; i < pat.chords.size(); ++i)
            {
                const auto& sp = pat.chords[i];
                const float x0 = xOf (sp.start), x1 = xOf (sp.start + sp.length);
                g.setColour (lr::lime.withAlpha (i % 2 ? 0.035f : 0.06f));
                g.fillRect (x0, 0.0f, x1 - x0, h);
            }
            // grid
            const int steps = pat.bars * pat.stepsPerBar;
            for (int s = 0; s <= steps; ++s)
            {
                const float x = xOf (s * 0.25);
                const bool bar = s % pat.stepsPerBar == 0, beat = s % 4 == 0;
                g.setColour (lr::cream.withAlpha (bar ? 0.28f : beat ? 0.1f : 0.04f));
                g.drawVerticalLine ((int) x, 0, h);
            }
            // kick lane
            for (int b = 0; b < pat.bars; ++b)
                for (int k : pat.kickSteps)
                {
                    const float x = xOf ((b * pat.stepsPerBar + k) * 0.25) + 3;
                    g.setGradientFill (lr::chrome ({ x, h - 12, 7, 7 }));
                    g.fillEllipse (x, h - 11, 7, 7);
                }
            if (pat.notes.empty()) return;
            int lo = 127, hi = 0;
            for (auto& n : pat.notes) { lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
            lo -= 2; hi += 2;
            const float top = 10.0f, bottom = h - 18.0f;
            const float laneH = (bottom - top) / (float) std::max (1, hi - lo + 1);
            const float lift = -std::abs (std::sin (hopPhase)) * hop * 14.0f; // hydraulics
            auto yOf = [&] (int pitch) { return bottom - (pitch - lo + 1) * laneH + lift; };
            // slides
            for (size_t i = 1; i < pat.notes.size(); ++i)
                if (pat.notes[i].slide)
                {
                    const auto& a = pat.notes[i - 1]; const auto& b = pat.notes[i];
                    juce::Path p;
                    p.startNewSubPath (xOf (a.start + a.length) - 2, yOf (a.pitch) + laneH * 0.5f);
                    p.quadraticTo (xOf (b.start), yOf (a.pitch) + laneH * 0.5f, xOf (b.start) + 2, yOf (b.pitch) + laneH * 0.5f);
                    g.setColour (lr::cream.withAlpha (0.45f));
                    g.strokePath (p, juce::PathStrokeType (1.4f));
                }
            for (auto& n : pat.notes)
            {
                auto r = juce::Rectangle<float> (xOf (n.start) + 1, yOf (n.pitch) + 1, std::max (3.0f, xOf (n.start + n.length) - xOf (n.start) - 2), std::max (4.0f, laneH - 2));
                const auto c = roleColour (n.role);
                if (! n.ghost) { g.setColour (c.withAlpha (0.25f)); g.fillRoundedRectangle (r.expanded (2.5f), 4); }
                g.setColour (c.withAlpha (0.35f + 0.65f * n.velocity));
                g.fillRoundedRectangle (n.ghost ? r.reduced (0, r.getHeight() * 0.25f) : r, 3);
                g.setColour (juce::Colours::white.withAlpha (0.35f));
                g.fillRect (r.getX() + 2, r.getY() + 1, std::max (0.0f, r.getWidth() - 4), 1.0f);
            }
            // chord names
            const bool flats = keyUsesFlats ((int) proc.apvts.getRawParameterValue ("key")->load(), scaleIsMinor ((int) proc.apvts.getRawParameterValue ("scale")->load()));
            g.setFont (lr::mono (10.5f, true, 0.1f));
            for (auto& sp : pat.chords)
            {
                g.setColour (lr::gold.withAlpha (0.9f));
                g.drawText (chordName (sp.chord, flats), (int) xOf (sp.start) + 5, 2, 120, 14, juce::Justification::centredLeft);
            }
            // playhead
            const double pos = proc.playPositionBeats.load();
            if (pos >= 0)
            {
                const float x = xOf (std::fmod (pos, loop));
                g.setColour (lr::lime.withAlpha (0.25f)); g.fillRect (x - 3, 0.0f, 6.0f, h);
                g.setColour (lr::lime); g.fillRect (x - 0.75f, 0.0f, 1.5f, h);
            }
        }
    private:
        LowRollProcessor& proc;
    };

    //==========================================================================
    // Chord cards: one mini plaque per chord, click to change it
    class ChordLane : public juce::Component
    {
    public:
        explicit ChordLane (LowRollProcessor& p) : proc (p) {}

        void paint (juce::Graphics& g) override
        {
            const auto& pat = proc.getUiPattern();
            const double loop = pat.bars * pat.stepsPerBar * 0.25;
            const float w = (float) getWidth(), h = (float) getHeight();
            if (pat.chords.empty())
            {
                g.setColour (lr::dim);
                g.setFont (lr::mono (12.0f, false, 0.12f));
                g.drawFittedText ("KEY ONLY - pick a chord progression, or drop an audio loop or MIDI file anywhere on LowRoll to make the bassline follow your chords",
                                  getLocalBounds().reduced (20, 0), juce::Justification::centred, 2);
                return;
            }
            const int key = (int) proc.apvts.getRawParameterValue ("key")->load();
            const int scale = (int) proc.apvts.getRawParameterValue ("scale")->load();
            const bool flats = keyUsesFlats (key, scaleIsMinor (scale));
            for (size_t i = 0; i < pat.chords.size(); ++i)
            {
                const auto& sp = pat.chords[i];
                auto r = juce::Rectangle<float> ((float) (sp.start / loop) * w + 3, 4, (float) (sp.length / loop) * w - 6, h - 8);
                const bool hover = (int) i == hovered;
                g.setColour (juce::Colours::black.withAlpha (0.5f));
                g.fillRoundedRectangle (r.translated (0, 3), 9);
                juce::ColourGradient face (hover ? juce::Colour (0xff253015) : juce::Colour (0xff1a1d20), r.getX(), r.getY(), juce::Colour (0xff0b0c0d), r.getX(), r.getBottom(), false);
                g.setGradientFill (face);
                g.fillRoundedRectangle (r, 9);
                g.setGradientFill (lr::chrome (r));
                g.drawRoundedRectangle (r, 9, hover ? 2.4f : 1.6f);
                g.setColour (lr::cream);
                g.setFont (lr::sans (r.getWidth() > 90 ? 20.0f : 15.0f, true));
                g.drawText (chordName (sp.chord, flats), r.reduced (8, 0).withHeight (r.getHeight() * 0.62f), juce::Justification::centredLeft);
                g.setColour (lr::gold);
                g.setFont (lr::mono (10.5f, true, 0.12f));
                g.drawText (romanFor (sp.chord, key, scale), r.reduced (9, 0).withTrimmedTop (r.getHeight() * 0.58f).withTrimmedBottom (6), juce::Justification::centredLeft);
                if (sp.confidence < 0.999f && sp.chord.valid())
                {   // how sure the analysis is
                    auto bar = juce::Rectangle<float> (r.getRight() - 46, r.getBottom() - 12, 36, 4);
                    g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (bar, 2);
                    g.setColour (sp.confidence > 0.6f ? lr::lime : sp.confidence > 0.35f ? lr::gold : juce::Colour (0xffff6a3d));
                    g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * sp.confidence), 2);
                }
                g.setColour (lr::dim.withAlpha (hover ? 1.0f : 0.0f));
                g.setFont (lr::mono (9.5f, false));
                g.drawText ("CHANGE", r.reduced (8, 6), juce::Justification::topRight);
            }
            // live chord badge
            if (proc.apvts.getRawParameterValue ("follow")->load() > 0.5f)
            {
                Chord live; live.root = proc.liveChordRoot.load(); live.quality = proc.liveChordQuality.load(); live.bass = proc.liveChordBass.load();
                auto badge = juce::Rectangle<float> (w - 150, 0, 150, 18);
                g.setColour (juce::Colours::black.withAlpha (0.75f)); g.fillRoundedRectangle (badge, 9);
                g.setColour (live.valid() ? lr::lime : lr::dim);
                g.setFont (lr::mono (10.5f, true, 0.12f));
                g.drawText (live.valid() ? "LIVE  " + juce::String (chordName (live, keyUsesFlats ((int) proc.apvts.getRawParameterValue ("key")->load(), scaleIsMinor ((int) proc.apvts.getRawParameterValue ("scale")->load())))) : "FOLLOW: play chords in", badge, juce::Justification::centred);
            }
        }

        int indexAt (juce::Point<int> p) const
        {
            const auto& pat = proc.getUiPattern();
            const double loop = pat.bars * pat.stepsPerBar * 0.25;
            for (size_t i = 0; i < pat.chords.size(); ++i)
            {
                const auto& sp = pat.chords[i];
                const float x0 = (float) (sp.start / loop) * getWidth(), x1 = (float) ((sp.start + sp.length) / loop) * getWidth();
                if (p.x >= x0 && p.x < x1) return (int) i;
            }
            return -1;
        }
        void mouseMove (const juce::MouseEvent& e) override { const int i = indexAt (e.getPosition()); if (i != hovered) { hovered = i; repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { hovered = -1; repaint(); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            const int idx = indexAt (e.getPosition());
            if (idx < 0) return;
            const auto& pat = proc.getUiPattern();
            const auto span = pat.chords[(size_t) idx];
            // the pattern may repeat dropped / edited chords to fill the loop: edit the stored one
            int target = idx;
            if (proc.getChordSource() != LowRollProcessor::ChordSource::Preset && proc.customChordCount() > 0)
                target = idx % proc.customChordCount();
            juce::PopupMenu m;
            std::vector<Chord> options;
            const bool flats = keyUsesFlats ((int) proc.apvts.getRawParameterValue ("key")->load(), scaleIsMinor ((int) proc.apvts.getRawParameterValue ("scale")->load()));
            auto add = [&] (juce::PopupMenu& menu, const Chord& c, const juce::String& label = {})
            {
                options.push_back (c);
                menu.addItem ((int) options.size(), label.isNotEmpty() ? label : juce::String (chordName (c, flats)), true, c == span.chord);
            };
            m.addSectionHeader ("Change " + juce::String (chordName (span.chord, flats)));
            for (auto& alt : span.alternatives) add (m, alt, juce::String (chordName (alt, flats)) + "   (also likely)");
            juce::PopupMenu same;
            for (int q : { QMaj, QMin, Q7, QMaj7, QMin7, QMin9, QMaj9, QSus4, QSus2, Q6, QDim, QHalfDim })
            {
                Chord c = span.chord; c.quality = q; if (c.root < 0) c.root = 0;
                add (same, c);
            }
            m.addSubMenu ("Same root", same);
            juce::PopupMenu roots;
            for (int r = 0; r < 12; ++r)
            {
                juce::PopupMenu sub;
                for (int q : { QMaj, QMin, Q7, QMaj7, QMin7, QSus4 })
                {
                    Chord c; c.root = r; c.quality = q;
                    add (sub, c);
                }
                roots.addSubMenu (pcName (r, flats), sub);
            }
            m.addSubMenu ("Other root", roots);
            if (span.chord.valid())
            {
                juce::PopupMenu bass;
                for (int iv : intervalsOf (span.chord.quality))
                {
                    Chord c = span.chord; c.bass = iv == 0 ? -1 : (span.chord.root + iv) % 12;
                    add (bass, c, iv == 0 ? juce::String ("Root in the bass") : juce::String (chordName (c, flats)));
                }
                m.addSubMenu ("Bass note", bass);
            }
            const int resetId = 9000;
            if (proc.getChordSource() != LowRollProcessor::ChordSource::Preset)
            {
                m.addSeparator();
                m.addItem (resetId, "Back to the progression menu");
            }
            juce::Component::SafePointer<ChordLane> self (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [self, options, target] (int r)
            {
                if (self == nullptr || r == 0) return;
                if (r == resetId) { self->proc.usePreset(); return; }
                if (r >= 1 && r <= (int) options.size()) self->proc.setChordAt (target, options[(size_t) r - 1]);
            });
        }
    private:
        LowRollProcessor& proc;
        int hovered = -1;
    };

    //==========================================================================
    class Speedo : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Speedo (LowRollProcessor& p) : proc (p) {}
        void paint (juce::Graphics& g) override
        {
            const int style = (int) proc.apvts.getRawParameterValue ("style")->load();
            const auto range = styleTempoRange (style);
            lr::drawSpeedo (g, getLocalBounds().toFloat().reduced (2), proc.hostBpm.load(), range.first, range.second);
        }
    private:
        LowRollProcessor& proc;
    };

    //==========================================================================
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
        juce::String name;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::Rectangle<int> labelArea;
    };
}

//==============================================================================
class LowRollCanvas : public juce::Component, private juce::Timer
{
public:
    LowRollCanvas (LowRollProcessor& p, LowRollEditor& ed)
        : proc (p), editor (ed), pattern (p), lane (p), speedo (p),
          dragMidi ("DRAG MIDI", [&p] { return p.writeMidiFile(); }, "Drag the bassline onto a track as MIDI"),
          dragChords ("DRAG CHORDS", [&p] { return p.writeChordsMidiFile(); }, "Drag the chords as MIDI, voiced for keys or pads"),
          dragAudio ("DRAG AUDIO", [&p] { return p.renderAudioFile(); }, "Drag the bassline as audio, rendered with the built-in synth at your project tempo")
    {
        paint_ = lr::makePaint (LowRollEditor::designW, LowRollEditor::designH);
        wordmark = juce::ImageCache::getFromMemory (BinaryData::wordmark_png, BinaryData::wordmark_pngSize);
        icon = juce::ImageCache::getFromMemory (BinaryData::icon_png, BinaryData::icon_pngSize);
        auto& s = proc.apvts;

        // ---- header ----
        for (auto& n : styleNames()) styleBox.addItem (n, styleBox.getNumItems() + 1);
        styleBox.onChange = [this] { if (! syncing) proc.setStyleFromUser (styleBox.getSelectedItemIndex()); };
        styleBox.setTooltip ("Genre: rhythm, notes, swing and feel are tuned per style (see docs/GENRES.md)");
        addAndMakeVisible (styleBox); styleBox.setBounds (420, 40, 222, 34);

        prevButton.onClick = [this] { setRoll (currentRoll() - 1); };
        nextButton.onClick = [this] { setRoll (currentRoll() + 1); };
        for (auto* b : { &prevButton, &nextButton }) addAndMakeVisible (b);
        prevButton.setBounds (654, 40, 34, 34); nextButton.setBounds (762, 40, 34, 34);
        rollLabel.setJustificationType (juce::Justification::centred);
        rollLabel.setFont (lr::sans (18.0f, true));
        rollLabel.setColour (juce::Label::textColourId, lr::cream);
        rollLabel.setEditable (false, true);
        rollLabel.onTextChange = [this] { setRoll (rollLabel.getText().getIntValue()); };
        rollLabel.setTooltip ("Double-click to type a roll number");
        addAndMakeVisible (rollLabel); rollLabel.setBounds (692, 40, 66, 34);

        generateButton.getProperties().set ("candy", true);
        generateButton.setButtonText ("ROLL IT");
        generateButton.setTooltip ("New bassline (a new roll number). Same roll = same bassline, every time.");
        generateButton.onClick = [this] { setRoll (1 + juce::Random::getSystemRandom().nextInt (9998)); pattern.hop = 1.0f; pattern.hopPhase = 0.0f; };
        addAndMakeVisible (generateButton); generateButton.setBounds (812, 18, 170, 60);

        addAndMakeVisible (speedo); speedo.setBounds (996, 6, 84, 84);
        speedo.setTooltip ("Your DAW tempo. Lime = where this style usually sits.");
        previewButton.setClickingTogglesState (true);
        previewButton.onClick = [this] { proc.previewOn = previewButton.getToggleState(); };
        previewButton.setTooltip ("Hear the bassline without pressing play in your DAW");
        addAndMakeVisible (previewButton); previewButton.setBounds (1090, 54, 86, 28);

        // ---- chords plaque ----
        progBox.onChange = [this] { onProgChosen(); };
        progBox.setTooltip ("Chords the bassline follows. Pick a progression, or drop audio / MIDI to find the chords in your loop.");
        addAndMakeVisible (progBox); progBox.setBounds (44, 158, 244, 30);
        followButton.setButtonText ("FOLLOW");
        followButton.setTooltip ("Play or sequence chords into LowRoll's channel (FL: in LowRoll's piano roll) and the bassline follows them as you play");
        followAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "follow", followButton);
        addAndMakeVisible (followButton); followButton.setBounds (44, 194, 128, 28);
        loadButton.setTooltip ("Pick an audio loop or MIDI file to find its chords (you can also drag one onto LowRoll)");
        loadButton.onClick = [this] { chooseFile(); };
        addAndMakeVisible (loadButton); loadButton.setBounds (184, 194, 104, 30);
        addAndMakeVisible (lane); lane.setBounds ((int) tlX, 130, (int) (tlR - tlX), 70);

        // ---- pattern + musical setup ----
        addAndMakeVisible (pattern); pattern.setBounds ((int) tlX, 256, (int) (tlR - tlX), 168);
        auto combo = [&] (juce::ComboBox& c, const char* id, juce::Rectangle<int> r, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& att)
        {
            if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id)))
                c.addItemList (param->choices, 1);
            addAndMakeVisible (c); c.setBounds (r);
            att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, id, c);
        };
        combo (keyBox, "key", { 44, 290, 116, 30 }, keyAtt);
        combo (scaleBox, "scale", { 168, 290, 120, 30 }, scaleAtt);
        combo (barsBox, "bars", { 44, 348, 116, 30 }, barsAtt);
        for (int o = -2; o <= 2; ++o) octaveBox.addItem ((o > 0 ? "+" : "") + juce::String (o) + " oct", o + 3);
        octaveBox.onChange = [this] { if (! syncing) if (auto* prm = proc.apvts.getParameter ("octave")) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) (octaveBox.getSelectedId() - 3))); };
        addAndMakeVisible (octaveBox); octaveBox.setBounds (168, 348, 120, 30);

        // ---- groove switch box ----
        const char* gIds[] = { "density", "length", "slide", "swing", "complexity", "rolls", "velocity", "kickspace" };
        const char* gNames[] = { "DENSITY", "LENGTH", "SLIDE", "SWING", "SIMPLE/COMPLEX", "ROLLS", "VELOCITY", "KICK SPACE" };
        const char* gTips[] = { "How many notes", "How long notes ring", "Glides between notes", "MPC-style swing (50% = straight). Each style sets its own when you pick it.",
                                "Simple = roots and octaves only. Complex = fifths, thirds, sevenths, approach and passing notes that lead into the next chord.",
                                "Quick double hits", "Accent depth", "How far the bass stays out of the kick's way" };
        for (int i = 0; i < 8; ++i)
        {
            auto& k = grooveKnobs[(size_t) i];
            k.name = gNames[i];
            k.slider.setTooltip (gTips[i]);
            k.slider.setPopupDisplayEnabled (true, true, this);
            k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, gIds[i], k.slider);
            const int col = i % 4, row = i / 4;
            k.slider.setBounds (54 + col * 136, 494 + row * 108, 96, 74);
            k.labelArea = { 30 + col * 136, 568 + row * 108, 144, 30 };
            addAndMakeVisible (k.slider);
        }
        combo (kickBox, "kick", { 610, 516, 158, 30 }, kickAtt);
        fillsButton.setButtonText ("FILLS");
        fillsAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "fills", fillsButton);
        addAndMakeVisible (fillsButton); fillsButton.setBounds (610, 566, 150, 28);
        feelButton.setTooltip ("Put swing and Simple/Complex back to this style's own feel");
        feelButton.onClick = [this] { proc.setStyleFromUser ((int) proc.apvts.getRawParameterValue ("style")->load()); };
        addAndMakeVisible (feelButton); feelButton.setBounds (610, 614, 158, 34);

        // ---- sound ----
        combo (waveBox, "wave", { 816, 496, 190, 30 }, waveAtt);
        synthButton.setButtonText ("SYNTH");
        synthButton.setTooltip ("Built-in bass synth on/off (MIDI out keeps playing)");
        synthAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "synth", synthButton);
        addAndMakeVisible (synthButton); synthButton.setBounds (1024, 497, 130, 28);
        styleSoundButton.setTooltip ("Pick the built-in sound that suits this style");
        styleSoundButton.onClick = [this]
        {
            const int style = (int) proc.apvts.getRawParameterValue ("style")->load();
            const auto want = juce::String (styleSounds()[(size_t) style]);
            if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("wave")))
                prm->setValueNotifyingHost (prm->convertTo0to1 ((float) prm->choices.indexOf (want)));
        };
        addAndMakeVisible (styleSoundButton); styleSoundButton.setBounds (1040, 458, 120, 26);
        const char* sIds[] = { "cutoff", "reso", "envamt", "decay", "sustain", "glide", "drive", "volume" };
        const char* sNames[] = { "CUTOFF", "RESO", "ENV", "DECAY", "SUSTAIN", "GLIDE", "DRIVE", "VOLUME" };
        for (int i = 0; i < 8; ++i)
        {
            auto& k = soundKnobs[(size_t) i];
            k.name = sNames[i];
            k.slider.setPopupDisplayEnabled (true, true, this);
            k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, sIds[i], k.slider);
            const int col = i % 4, row = i / 4;
            k.slider.setBounds (822 + col * 84, 542 + row * 86, 70, 58);
            k.labelArea = { 812 + col * 84, 598 + row * 86, 90, 20 };
            addAndMakeVisible (k.slider);
        }

        // ---- drag strip ----
        for (auto* b : { (juce::TextButton*) &dragMidi, (juce::TextButton*) &dragChords, (juce::TextButton*) &dragAudio, &saveButton, &sizeButton })
            addAndMakeVisible (b);
        dragMidi.getProperties().set ("candy", true);
        dragMidi.setBounds (24, 730, 172, 40);
        dragChords.setBounds (204, 730, 172, 40);
        dragAudio.setBounds (384, 730, 172, 40);
        saveButton.setBounds (564, 730, 120, 40);
        saveButton.onClick = [this] { saveMidi(); };
        sizeButton.setBounds (1100, 734, 76, 32);
        sizeButton.setTooltip ("Window size");
        sizeButton.onClick = [this]
        {
            juce::PopupMenu m;
            for (auto sc : { 0.7f, 0.8f, 1.0f, 1.2f })
                m.addItem (juce::roundToInt (sc * 100), juce::String (juce::roundToInt (sc * 100)) + "%", true, std::abs (editor.getUiScale() - sc) < 0.01f);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&sizeButton), [this] (int r) { if (r > 0) editor.setUiScale (r / 100.0f); });
        };

        refreshProgBox();
        syncFromParams();
        startTimerHz (30);
    }

    void paint (juce::Graphics& g) override
    {
        g.drawImageAt (paint_, 0, 0);

        // header
        g.setOpacity (1.0f);
        g.drawImage (icon, juce::Rectangle<float> (24, 16, 60, 60), juce::RectanglePlacement::centred);
        g.drawImage (wordmark, juce::Rectangle<float> (94, 24, 300, 38), juce::RectanglePlacement::centred);
        g.setColour (lr::lime);
        g.setFont (lr::script (18.0f));
        g.drawText ("rollin' basslines, house & dance", 98, 62, 320, 24, juce::Justification::centredLeft);
        g.setColour (lr::cream.withAlpha (0.8f));
        g.setFont (lr::mono (10.0f, true, 0.3f));
        g.drawText ("STYLE", 420, 20, 120, 16, juce::Justification::centredLeft);
        g.drawText ("ROLL", 654, 20, 140, 16, juce::Justification::centredLeft);
        g.setGradientFill (lr::chrome ({ 692, 40, 66, 34 }));
        g.fillRoundedRectangle (692, 40, 66, 34, 7);
        g.setColour (juce::Colour (0xff0c0d0f));
        g.fillRoundedRectangle (694.5f, 42.5f, 61, 29, 5);
        // tempo readout next to the speedometer
        const double bpm = proc.hostBpm.load();
        const int style = (int) proc.apvts.getRawParameterValue ("style")->load();
        const auto range = styleTempoRange (style);
        g.setColour (lr::cream);
        g.setFont (lr::sans (18.0f, true));
        g.drawText (bpm > 0 ? juce::String (bpm, std::abs (bpm - std::round (bpm)) < 0.05 ? 0 : 1) + " BPM" : "-- BPM", 1086, 10, 100, 22, juce::Justification::centredLeft);
        const bool inRange = bpm >= range.first - 0.5 && bpm <= range.second + 0.5;
        g.setColour (inRange ? lr::lime : lr::gold);
        g.setFont (lr::mono (9.0f, true, 0.1f));
        g.drawText (inRange ? "IN THE POCKET" : juce::String (range.first) + "-" + juce::String (range.second) + " SUITS IT", 1086, 32, 100, 14, juce::Justification::centredLeft);
        lr::drawFlourish (g, { 842, 82, 110, 12 }, lr::cream.withAlpha (0.35f), lr::lime.withAlpha (0.25f), 0.9f);

        // chords plaque
        lr::drawPanel (g, { 24, 108, 1152, 120 }, {});
        g.setColour (lr::lime);
        g.fillRoundedRectangle (46, 134, 14, 3, 1.5f);
        g.setColour (lr::text);
        g.setFont (lr::mono (14.0f, true, 0.28f));
        g.drawText ("CHORDS", 68, 124, 100, 22, juce::Justification::centredLeft);
        g.setColour (lr::lime);
        g.setFont (lr::mono (10.0f, true, 0.2f));
        g.drawText (chordSourceText(), 160, 128, 138, 16, juce::Justification::centredLeft);
        lr::drawFlourish (g, { 560, 110, 80, 9 }, lr::cream.withAlpha (0.3f), lr::lime.withAlpha (0.2f), 0.8f);
        // status line
        g.setColour (statusWarn ? lr::gold : lr::dim);
        g.setFont (lr::mono (10.0f, false, 0.08f));
        g.drawText (status, (int) tlX + 6, 201, (int) (tlR - tlX) - 10, 14, juce::Justification::centredLeft);

        // pattern panel
        lr::drawPanel (g, { 24, 238, 1152, 200 }, {});
        g.setColour (lr::lime);
        g.fillRoundedRectangle (46, 260, 14, 3, 1.5f);
        g.setColour (lr::text);
        g.setFont (lr::mono (14.0f, true, 0.28f));
        g.drawText ("THE ROLL", 68, 250, 200, 22, juce::Justification::centredLeft);
        g.setColour (lr::cream.withAlpha (0.7f));
        g.setFont (lr::mono (9.5f, true, 0.25f));
        g.drawText ("KEY", 46, 278, 80, 12, juce::Justification::centredLeft);
        g.drawText ("SCALE", 170, 278, 80, 12, juce::Justification::centredLeft);
        g.drawText ("BARS", 46, 336, 80, 12, juce::Justification::centredLeft);
        g.drawText ("OCTAVE", 170, 336, 80, 12, juce::Justification::centredLeft);
        // role legend
        struct L { const char* t; char r; };
        const L legend[] = { { "ROOT", RRoot }, { "5TH", RFifth }, { "3RD/7TH", RThird }, { "LEAD-IN", RApproach } };
        float lx = 46;
        g.setFont (lr::mono (9.0f, true, 0.08f));
        for (auto& l : legend)
        {
            g.setColour (roleColour (l.r)); g.fillRoundedRectangle (lx, 400, 9, 9, 2);
            g.setColour (lr::cream.withAlpha (0.75f));
            const float tw = juce::GlyphArrangement::getStringWidth (lr::mono (9.0f, true, 0.08f), l.t);
            g.drawText (l.t, (int) lx + 12, 397, (int) tw + 4, 14, juce::Justification::centredLeft);
            lx += tw + 24;
        }

        // groove + sound
        lr::drawPanel (g, { 24, 450, 760, 270 }, "Groove", {});
        lr::drawPanel (g, { 796, 450, 380, 270 }, "Sound", {});
        g.setColour (lr::cream.withAlpha (0.7f));
        g.setFont (lr::mono (9.5f, true, 0.25f));
        g.drawText ("KICK", 612, 502, 80, 12, juce::Justification::centredLeft);
        for (auto* set : { &grooveKnobs, &soundKnobs })
            for (auto& k : *set)
            {
                g.setColour (lr::cream);
                g.setFont (lr::mono (set == &grooveKnobs ? 10.5f : 9.5f, true, 0.15f));
                g.drawText (k.name, k.labelArea.withHeight (14), juce::Justification::centred);
                g.setColour (lr::dim);
                g.setFont (lr::mono (9.5f, false, 0.05f));
                g.drawText (k.slider.getTextFromValue (k.slider.getValue()), k.labelArea.withTrimmedTop (14), juce::Justification::centred);
            }
        // drag strip hint
        g.setColour (lr::dim);
        g.setFont (lr::mono (10.0f, false, 0.08f));
        g.drawFittedText ("Drag onto FL Studio's playlist or a pattern.  Drop an audio loop or MIDI file anywhere on LowRoll to find its chords.",
                          700, 732, 390, 36, juce::Justification::centredLeft, 2);

        if (dropHover)
        {
            g.setColour (juce::Colours::black.withAlpha (0.72f));
            g.fillRect (getLocalBounds());
            auto r = getLocalBounds().toFloat().reduced (60, 120);
            g.setColour (lr::lime.withAlpha (0.8f));
            g.drawRoundedRectangle (r, 18, 1.5f);
            g.setColour (lr::cream.withAlpha (0.3f));
            g.drawRoundedRectangle (r.reduced (8), 12, 0.8f);
            g.setColour (lr::text);
            g.setFont (lr::sans (44.0f, true));
            g.drawText ("DROP IT", r.withTrimmedBottom (r.getHeight() * 0.35f), juce::Justification::centred);
            g.setColour (lr::lime);
            g.setFont (lr::script (28.0f));
            g.drawText ("LowRoll finds the tempo, key and every chord", r.withTrimmedTop (r.getHeight() * 0.55f), juce::Justification::centredTop);
        }
    }

    void setDropHover (bool b) { dropHover = b; repaint(); }

private:
    juce::String chordSourceText() const
    {
        switch (proc.getChordSource())
        {
            case LowRollProcessor::ChordSource::File: return "FROM FILE";
            case LowRollProcessor::ChordSource::Custom: return "EDITED";
            case LowRollProcessor::ChordSource::Preset:
            default: return proc.analyzing ? "LISTENING..." : "PRESET";
        }
    }

    int currentRoll() const { return (int) proc.apvts.getRawParameterValue ("roll")->load(); }
    void setRoll (int v)
    {
        if (v < 1) v = 9999; else if (v > 9999) v = 1;
        if (auto* p = proc.apvts.getParameter ("roll")) p->setValueNotifyingHost (p->convertTo0to1 ((float) v));
    }

    void refreshProgBox()
    {
        syncing = true;
        progBox.clear (juce::dontSendNotification);
        const int style = (int) proc.apvts.getRawParameterValue ("style")->load();
        const auto& list = progressions();
        progBox.addItem (list[0].name, 1);
        progBox.addSectionHeading ("Suits " + juce::String (styleNames()[(size_t) style]));
        for (int i = 1; i < (int) list.size(); ++i)
            if (list[(size_t) i].genres & (1u << style)) progBox.addItem (list[(size_t) i].name + "   (" + (list[(size_t) i].minorKey ? "minor" : "major") + ")", i + 1);
        progBox.addSectionHeading ("More chords");
        for (int i = 1; i < (int) list.size(); ++i)
            if (! (list[(size_t) i].genres & (1u << style))) progBox.addItem (list[(size_t) i].name + "   (" + (list[(size_t) i].minorKey ? "minor" : "major") + ")", i + 1);
        if (proc.getChordSource() != LowRollProcessor::ChordSource::Preset)
        {
            progBox.addSeparator();
            progBox.addItem (proc.getChordSourceName(), 1000);
            progBox.setSelectedId (1000, juce::dontSendNotification);
        }
        else
            progBox.setSelectedId ((int) proc.apvts.getRawParameterValue ("prog")->load() + 1, juce::dontSendNotification);
        lastProgStyle = style;
        lastSource = (int) proc.getChordSource();
        lastSourceName = proc.getChordSourceName();
        syncing = false;
    }

    void onProgChosen()
    {
        if (syncing) return;
        const int id = progBox.getSelectedId();
        if (id <= 0 || id >= 1000) return;
        const int idx = id - 1;
        if (auto* p = proc.apvts.getParameter ("prog")) p->setValueNotifyingHost (p->convertTo0to1 ((float) idx));
        // minor progressions want a minor scale, major ones a major scale
        const auto& pr = progressions()[(size_t) idx];
        if (idx > 0)
        {
            const int scale = (int) proc.apvts.getRawParameterValue ("scale")->load();
            const bool scaleMinor = scale == 0 || scale == 1 || scale == 2 || scale == 5 || scale == 6;
            if (scaleMinor != pr.minorKey)
                if (auto* p = proc.apvts.getParameter ("scale")) p->setValueNotifyingHost (p->convertTo0to1 (pr.minorKey ? 0.0f : 3.0f));
        }
        proc.usePreset();
    }

    void chooseFile()
    {
        chooser = std::make_unique<juce::FileChooser> ("Find the chords in...", juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                       "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a;*.mid;*.midi");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f.existsAsFile()) proc.analyzeFile (f);
        });
    }

    void saveMidi()
    {
        auto src = proc.writeMidiFile();
        chooser = std::make_unique<juce::FileChooser> ("Save MIDI", juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile (src.getFileName()), "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [src] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f != juce::File()) src.copyFileTo (f.withFileExtension ("mid"));
        });
    }

    void syncFromParams()
    {
        syncing = true;
        const int style = (int) proc.apvts.getRawParameterValue ("style")->load();
        if (styleBox.getSelectedItemIndex() != style) styleBox.setSelectedItemIndex (style, juce::dontSendNotification);
        const int oct = (int) proc.apvts.getRawParameterValue ("octave")->load();
        if (octaveBox.getSelectedId() != oct + 3) octaveBox.setSelectedId (oct + 3, juce::dontSendNotification);
        rollLabel.setText (juce::String (currentRoll()), juce::dontSendNotification);
        previewButton.setToggleState (proc.previewOn.load(), juce::dontSendNotification);
        syncing = false;
    }

    void updateStatus()
    {
        juce::String s; bool warn = false;
        if (proc.analyzing) s = "Listening to your file...";
        else if (proc.getChordSource() == LowRollProcessor::ChordSource::File && proc.lastAnalysis.ok)
        {
            const auto& a = proc.lastAnalysis;
            s = a.sourceName + "  |  " + pcName (a.key.root, keyUsesFlats (a.key.root, a.key.minor)) + (a.key.minor ? " minor" : " major") + "  |  " + juce::String (a.bars) + (a.bars == 1 ? " bar" : " bars");
            if (a.fromAudio)
            {
                s << "  |  " << juce::String (a.bpm, 1) << " BPM";
                const double host = proc.hostBpm.load();
                if (host > 0 && std::abs (host - a.bpm) > 0.5)
                {
                    s << "  -  set your project to " << juce::String (a.bpm, 1) << " BPM so the loop lines up";
                    warn = true;
                }
            }
            if (a.melodyOnly) s << "  |  chords guessed from a melody";
            s << "  |  click a chord to change it";
        }
        else if (proc.lastAnalysis.error.isNotEmpty() && proc.getChordSource() != LowRollProcessor::ChordSource::File && lastShownAnalysis == proc.analysisVersion)
        { s = proc.lastAnalysis.error; warn = true; }
        else if (proc.getChordSource() == LowRollProcessor::ChordSource::Custom) s = "Edited chords  |  click a chord to change it";
        else if (! proc.getUiPattern().chords.empty()) s = "Click a chord to change it, or drop your own loop / MIDI to follow its chords";
        if (s != status || warn != statusWarn) { status = s; statusWarn = warn; repaint ((int) tlX, 200, (int) (tlR - tlX) + 8, 16); }
    }

    void timerCallback() override
    {
        syncFromParams();
        const int style = (int) proc.apvts.getRawParameterValue ("style")->load();
        if (style != lastProgStyle || (int) proc.getChordSource() != lastSource || proc.getChordSourceName() != lastSourceName)
        {
            refreshProgBox();
            repaint (40, 124, 260, 34);
        }
        else if (proc.getChordSource() == LowRollProcessor::ChordSource::Preset
                 && progBox.getSelectedId() != (int) proc.apvts.getRawParameterValue ("prog")->load() + 1)
            refreshProgBox();
        if (proc.analysisVersion != lastShownAnalysis) { lastShownAnalysis = proc.analysisVersion; repaint(); }
        updateStatus();

        if (proc.getPatternVersion() != lastVersion)
        {
            lastVersion = proc.getPatternVersion();
            pattern.repaint(); lane.repaint();
            repaint (24, 450, 1152, 270); // knob values
        }
        if (pattern.hop > 0.01f)
        {
            pattern.hopPhase += 0.55f; pattern.hop *= 0.9f;
            pattern.repaint();
        }
        else if (proc.playPositionBeats.load() >= 0 || wasPlaying) pattern.repaint();
        wasPlaying = proc.playPositionBeats.load() >= 0;
        const double bpm = proc.hostBpm.load();
        if (std::abs (bpm - lastBpm) > 0.01 || style != lastStyle)
        {
            lastBpm = bpm; lastStyle = style;
            speedo.repaint(); repaint (1084, 8, 100, 42);
        }
        const int live = proc.liveChordRoot.load() * 100 + proc.liveChordQuality.load();
        if (live != lastLive) { lastLive = live; lane.repaint(); }
        if (proc.analyzing.load() != lastAnalyzing) { lastAnalyzing = proc.analyzing.load(); repaint (40, 124, 260, 34); }
    }

    LowRollProcessor& proc;
    LowRollEditor& editor;
    juce::Image paint_, wordmark, icon;
    PatternView pattern;
    ChordLane lane;
    Speedo speedo;
    juce::ComboBox styleBox, progBox, keyBox, scaleBox, barsBox, octaveBox, kickBox, waveBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAtt, scaleAtt, barsAtt, kickAtt, waveAtt;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, generateButton, previewButton { "PREVIEW" };
    juce::TextButton loadButton { "LOAD LOOP" }, feelButton { "STYLE FEEL" }, styleSoundButton { "STYLE SOUND" }, saveButton { "SAVE MIDI" }, sizeButton { "SIZE" };
    juce::ToggleButton followButton, fillsButton, synthButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> followAttachment, fillsAttachment, synthAttachment;
    juce::Label rollLabel;
    std::array<Knob, 8> grooveKnobs, soundKnobs;
    DragFileButton dragMidi, dragChords, dragAudio;
    std::unique_ptr<juce::FileChooser> chooser;
    bool syncing = false, dropHover = false, wasPlaying = false, statusWarn = false, lastAnalyzing = false;
    int lastVersion = -1, lastProgStyle = -1, lastSource = -1, lastShownAnalysis = 0, lastStyle = -1, lastLive = -999;
    juce::String lastSourceName, status;
    double lastBpm = -1;
};

//==============================================================================
LowRollEditor::LowRollEditor (LowRollProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    juce::PropertiesFile::Options o;
    o.applicationName = "LowRoll"; o.filenameSuffix = ".settings"; o.osxLibrarySubFolder = "Application Support"; o.folderName = "LowRoll";
    props = std::make_unique<juce::PropertiesFile> (o);
    setLookAndFeel (&look);
    canvas = std::make_unique<LowRollCanvas> (p, *this);
    canvas->setBounds (0, 0, designW, designH);
    addAndMakeVisible (*canvas);
    setUiScale ((float) props->getDoubleValue ("scale", 0.8));
    startTimerHz (2);
}

LowRollEditor::~LowRollEditor()
{
    setLookAndFeel (nullptr);
}

void LowRollEditor::setUiScale (float s)
{
    uiScale = s;
    props->setValue ("scale", (double) s);
    canvas->setTransform (juce::AffineTransform::scale (s));
    setSize (juce::roundToInt (designW * s), juce::roundToInt (designH * s));
}

void LowRollEditor::paint (juce::Graphics& g) { g.fillAll (lr::black); }
void LowRollEditor::timerCallback() {}

bool LowRollEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (isAnalyzableFile (juce::File (f))) return true;
    return false;
}
void LowRollEditor::fileDragEnter (const juce::StringArray&, int, int) { canvas->setDropHover (true); }
void LowRollEditor::fileDragExit (const juce::StringArray&) { canvas->setDropHover (false); }
void LowRollEditor::filesDropped (const juce::StringArray& files, int, int)
{
    canvas->setDropHover (false);
    for (auto& f : files)
        if (isAnalyzableFile (juce::File (f))) { proc.analyzeFile (juce::File (f)); break; }
}
