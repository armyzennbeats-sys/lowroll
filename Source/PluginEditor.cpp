#include "PluginEditor.h"
#include "BinaryData.h"

using namespace brand;

namespace
{
    constexpr int editorW = 960, editorH = 620;
}

//==============================================================================
void PatternView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 10.0f);
    g.setColour (panelEdge);
    g.drawRoundedRectangle (area.reduced (0.5f), 10.0f, 1.0f);
    area = area.reduced (16.0f, 12.0f);

    const auto& pat = proc.getUiPattern();
    const int bars = std::max (1, pat.bars);
    const double beats = bars * 4.0;
    const int steps = bars * 16;
    const float stepW = area.getWidth() / (float) steps;

    // kick row and bar numbers
    const float kickRow = 12.0f;
    auto roll = area.withTrimmedTop (kickRow + 6.0f);
    for (int s = 0; s < steps; ++s)
    {
        const float x = area.getX() + (float) s * stepW;
        for (int k : pat.kickSteps)
            if (s % 16 == k)
            {
                g.setColour (dim.withAlpha (0.8f));
                g.fillEllipse (x + stepW * 0.5f - 2.5f, area.getY() + 3.0f, 5.0f, 5.0f);
            }
        if (s % 16 == 0)
        {
            g.setColour (faint);
            g.setFont (mono (9.0f));
            g.drawText (juce::String (s / 16 + 1), (int) x + 3, (int) area.getBottom() - 10, 20, 12, juce::Justification::left);
        }
    }

    for (int b = 1; b < bars; ++b)
    {
        g.setColour (panelEdge);
        g.drawVerticalLine ((int) (roll.getX() + (float) (b * 16) * stepW), roll.getY(), roll.getBottom());
    }

    // grey rest dashes on empty steps, like the brand header
    std::vector<bool> busy ((size_t) steps, false);
    for (auto& n : pat.notes)
    {
        const int s0 = (int) std::floor (n.start / 0.25);
        const int s1 = (int) std::ceil ((n.start + n.length) / 0.25);
        for (int s = std::max (0, s0); s < std::min (steps, s1); ++s) busy[(size_t) s] = true;
    }
    const float midY = roll.getCentreY();
    for (int s = 0; s < steps; ++s)
    {
        if (busy[(size_t) s]) continue;
        g.setColour (juce::Colour (0xff2c2d33));
        g.fillRoundedRectangle (roll.getX() + (float) s * stepW + 2.0f, midY - 2.0f, stepW - 4.0f, 4.0f, 2.0f);
    }

    if (pat.notes.empty()) return;
    int lo = 127, hi = 0;
    for (auto& n : pat.notes) { lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
    const int span = std::max (6, hi - lo);
    const float usable = roll.getHeight() - 20.0f;

    for (auto& n : pat.notes)
    {
        const float x = roll.getX() + (float) (n.start / beats) * roll.getWidth() + 1.0f;
        const float w = std::max (4.0f, (float) (n.length / beats) * roll.getWidth() - 3.0f);
        const float h = 12.0f + 12.0f * n.velocity;   // louder = taller, like the brand blocks
        const float yc = roll.getBottom() - 10.0f - usable * (float) (n.pitch - lo) / (float) span;
        auto block = juce::Rectangle<float> (x, yc - h * 0.5f, w, h);
        if (n.ghost)
        {
            g.setColour (lime.withAlpha (0.35f));
            g.fillRoundedRectangle (block, 2.0f);
            continue;
        }
        g.setColour (lime.withAlpha (0.18f));
        g.fillRoundedRectangle (block.expanded (2.0f), 4.0f);
        g.setColour (lime);
        g.fillRoundedRectangle (block, 2.0f);
        if (n.slide)
        {
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.setFont (mono (9.0f, true, 0.0f));
            g.drawText ("/", block.toNearestInt(), juce::Justification::centred);
        }
    }

    const double posBeats = proc.playPositionBeats.load();
    if (posBeats >= 0.0)
    {
        const float x = roll.getX() + (float) (std::fmod (posBeats, beats) / beats) * roll.getWidth();
        g.setColour (text.withAlpha (0.8f));
        g.fillRect (x, roll.getY(), 1.5f, roll.getHeight());
    }
}

//==============================================================================
void DragMidiButton::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging && e.getDistanceFromDragStart() > 6)
    {
        dragging = true;
        auto file = proc.writeMidiFile();
        if (file.existsAsFile())
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
    }
}

//==============================================================================
LowRollEditor::LowRollEditor (LowRollProcessor& p)
    : AudioProcessorEditor (&p), proc (p), dragButton (p), patternView (p)
{
    setLookAndFeel (&look);
    wordmark = juce::ImageCache::getFromMemory (BinaryData::wordmark_png, BinaryData::wordmark_pngSize);
    icon     = juce::ImageCache::getFromMemory (BinaryData::icon_png, BinaryData::icon_pngSize);

    addCombo (style, "style", "Style");
    addCombo (bars, "bars", "Bars");
    addCombo (key, "key", "Key");
    addCombo (scale, "scale", "Scale");
    addCombo (kick, "kick", "Kick");
    addCombo (wave, "wave", "Sound");

    addKnob (density, "density", "Density", false);
    addKnob (length, "length", "Length", false);
    addKnob (slide, "slide", "Slide", false);
    addKnob (swing, "swing", "Swing", false);
    addKnob (velocity, "velocity", "Velocity", false);
    addKnob (kickSpace, "kickspace", "Kick space", false);
    addKnob (octave, "octave", "Octave", false);

    addKnob (cutoff, "cutoff", "Cutoff", true);
    addKnob (reso, "reso", "Reso", true);
    addKnob (envAmt, "envamt", "Env amt", true);
    addKnob (decay, "decay", "Decay", true);
    addKnob (sustain, "sustain", "Sustain", true);
    addKnob (glide, "glide", "Glide", true);
    addKnob (drive, "drive", "Drive", true);
    addKnob (volume, "volume", "Volume", true);

    rollSlider.setSliderStyle (juce::Slider::LinearBar);
    rollSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 80, 30);
    rollSlider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    rollSlider.setColour (juce::Slider::textBoxTextColourId, text);
    rollSlider.setTooltip ("Each number is a different bassline. Drag or type a number.");
    addAndMakeVisible (rollSlider);
    rollAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "roll", rollSlider);
    styleCaption (rollLabel, "Roll");

    for (auto* b : { &prevButton, &nextButton, &generateButton, &saveButton, &previewButton, &styleSoundButton })
        addAndMakeVisible (b);
    addAndMakeVisible (dragButton);

    prevButton.onClick = [this] { setRoll ((int) proc.apvts.getRawParameterValue ("roll")->load() - 1); };
    nextButton.onClick = [this] { setRoll ((int) proc.apvts.getRawParameterValue ("roll")->load() + 1); };
    generateButton.onClick = [this] { setRoll (random.nextInt ({ 1, 10000 })); };
    generateButton.setColour (juce::TextButton::buttonColourId, lime);
    generateButton.setColour (juce::TextButton::textColourOffId, juce::Colours::black);
    generateButton.setTooltip ("Roll a random new bassline");

    previewButton.setClickingTogglesState (true);
    previewButton.setTooltip ("Play the bassline while your DAW is stopped");
    previewButton.onClick = [this] { proc.previewOn = previewButton.getToggleState(); };
    previewButton.setToggleState (proc.previewOn.load(), juce::dontSendNotification);

    saveButton.setTooltip ("Save the bassline as a MIDI file");
    saveButton.onClick = [this]
    {
        auto src = proc.writeMidiFile();
        chooser = std::make_unique<juce::FileChooser> ("Save bassline as MIDI",
            juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (src.getFileName()), "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
                              [src] (const juce::FileChooser& fc)
                              {
                                  auto dest = fc.getResult();
                                  if (dest != juce::File())
                                      src.copyFileTo (dest.withFileExtension ("mid"));
                              });
    };

    styleSoundButton.setTooltip ("Switch the built-in synth to the sound that suits this style");
    styleSoundButton.onClick = [this]
    {
        const int st = (int) proc.apvts.getRawParameterValue ("style")->load();
        const juce::String wanted (lowroll::styleSounds()[(size_t) juce::jlimit (0, (int) lowroll::styleSounds().size() - 1, st)]);
        if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("wave")))
        {
            const int idx = param->choices.indexOf (wanted);
            if (idx >= 0)
            {
                param->beginChangeGesture();
                param->setValueNotifyingHost (param->convertTo0to1 ((float) idx));
                param->endChangeGesture();
            }
        }
    };

    addAndMakeVisible (fillsButton);
    addAndMakeVisible (synthButton);
    fillsAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "fills", fillsButton);
    synthAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "synth", synthButton);
    synthButton.setTooltip ("Turn off to use only the MIDI output with your own synth");

    styleInfo.setFont (mono (10.5f, false, 0.16f));
    styleInfo.setColour (juce::Label::textColourId, dim);
    styleInfo.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (styleInfo);

    addAndMakeVisible (patternView);

    setSize (editorW, editorH);
    startTimerHz (30);
}

LowRollEditor::~LowRollEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void LowRollEditor::styleCaption (juce::Label& l, const juce::String& t)
{
    l.setText (t.toUpperCase(), juce::dontSendNotification);
    l.setFont (mono (10.0f, false, 0.22f));
    l.setColour (juce::Label::textColourId, dim);
    l.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (l);
}

void LowRollEditor::addKnob (Knob& k, const juce::String& paramId, const juce::String& name, bool soundSection)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
    k.slider.setColour (juce::Slider::rotarySliderFillColourId, soundSection ? chromeHi : lime);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setColour (juce::Slider::textBoxTextColourId, text);
    addAndMakeVisible (k.slider);
    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, k.slider);
    styleCaption (k.label, name);
    k.label.setJustificationType (juce::Justification::centred);
}

void LowRollEditor::addCombo (Combo& c, const juce::String& paramId, const juce::String& name)
{
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        for (int i = 0; i < param->choices.size(); ++i)
            c.box.addItem (param->choices[i].toUpperCase(), i + 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, paramId, c.box);
    styleCaption (c.label, name);
}

void LowRollEditor::setRoll (int value)
{
    if (value < 1) value = 9999;
    if (value > 9999) value = 1;
    if (auto* param = proc.apvts.getParameter ("roll"))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 ((float) value));
        param->endChangeGesture();
    }
}

void LowRollEditor::timerCallback()
{
    const int st = (int) proc.apvts.getRawParameterValue ("style")->load();
    if (st != lastStyle)
    {
        lastStyle = st;
        const auto& tempos = lowroll::styleTempos();
        const auto& sounds = lowroll::styleSounds();
        if (st >= 0 && st < (int) tempos.size())
            styleInfo.setText ("TYPICAL TEMPO  " + juce::String (tempos[(size_t) st]).toUpperCase()
                                   + "     SUGGESTED SOUND  " + juce::String (sounds[(size_t) st]).toUpperCase(),
                               juce::dontSendNotification);
    }
    patternView.repaint();
}

//==============================================================================
void LowRollEditor::drawSectionHeader (juce::Graphics& g, const juce::String& title, int x, int y, int width)
{
    g.setColour (text);
    g.setFont (mono (11.0f, true, 0.3f));
    const int tw = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), title)) + 14;
    g.drawText (title, x, y, tw, 14, juce::Justification::centredLeft);
    g.setColour (lime.withAlpha (0.25f));
    g.fillRect ((float) (x + tw), (float) y + 5.0f, (float) (width - tw), 4.0f);
    g.setColour (lime);
    g.fillRect ((float) (x + tw), (float) y + 6.5f, (float) (width - tw), 1.2f);
}

void LowRollEditor::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds();

    // base, a soft radial lift behind the header, and the halftone field, like the lockup
    g.fillAll (bg);
    juce::ColourGradient lift (bgLift, (float) bounds.getCentreX(), 40.0f, bg, (float) bounds.getCentreX(), (float) editorH * 0.9f, true);
    g.setGradientFill (lift);
    g.fillRect (bounds);
    drawHalftone (g, bounds.withTrimmedTop (bounds.getHeight() / 2), 9.0f);

    // header: icon, chrome wordmark, divider
    g.setOpacity (1.0f);
    g.drawImage (icon, juce::Rectangle<float> (22.0f, 16.0f, 46.0f, 46.0f), juce::RectanglePlacement::centred);
    const float wmH = 30.0f;
    const float wmW = wmH * (float) wordmark.getWidth() / (float) std::max (1, wordmark.getHeight());
    g.drawImage (wordmark, juce::Rectangle<float> (80.0f, 24.0f, wmW, wmH), juce::RectanglePlacement::centred);
    g.setColour (panelEdge);
    g.fillRect (80.0f + wmW + 18.0f, 18.0f, 1.0f, 42.0f);

    // corner meta, as on the brand sheets
    g.setFont (mono (9.5f, false, 0.28f));
    g.setColour (faint);
    g.drawText ("LR / 001", editorW - 324, 2, 300, 12, juce::Justification::centredRight);
    g.drawText ("ROLLING BASSLINES  -  HOUSE / DANCE", editorW - 324, editorH - 16, 300, 12, juce::Justification::centredRight);

    drawSectionHeader (g, "BASSLINE", 24, 352, editorW - 48);
    drawSectionHeader (g, "SOUND", 24, 482, editorW - 48);
}

void LowRollEditor::resized()
{
    // header
    const int hx = 340;
    style.label.setBounds (hx, 12, 120, 14);
    style.box.setBounds (hx, 28, 190, 32);
    rollLabel.setBounds (hx + 204, 12, 60, 14);
    prevButton.setBounds (hx + 204, 28, 28, 32);
    rollSlider.setBounds (hx + 236, 28, 62, 32);
    nextButton.setBounds (hx + 302, 28, 28, 32);
    generateButton.setBounds (hx + 346, 24, 130, 40);
    previewButton.setBounds (editorW - 24 - 108, 24, 108, 40);

    styleInfo.setBounds (24, 76, editorW - 48, 14);
    patternView.setBounds (24, 96, editorW - 48, 186);

    // action row
    dragButton.setBounds (24, 302, 140, 36);
    saveButton.setBounds (172, 302, 110, 36);
    int x = 300;
    for (auto* c : { &bars, &key, &scale, &kick })
    {
        const int cw = (c == &bars || c == &key) ? 78 : 168;
        c->label.setBounds (x, 288, cw, 12);
        c->box.setBounds (x, 302, cw, 36);
        x += cw + 10;
    }
    fillsButton.setBounds (x + 4, 302, 90, 36);

    // bassline knobs
    const int knobW = 96, knobH = 86;
    const float pitch = (float) (editorW - 48) / 7.0f;
    int i = 0;
    for (auto* k : { &density, &length, &slide, &swing, &velocity, &kickSpace, &octave })
    {
        const int kx = 24 + (int) (pitch * (float) i++ + (pitch - (float) knobW) * 0.5f);
        k->label.setBounds (kx, 374, knobW, 14);
        k->slider.setBounds (kx, 388, knobW, knobH);
    }

    // sound
    wave.label.setBounds (24, 504, 150, 12);
    wave.box.setBounds (24, 518, 150, 32);
    synthButton.setBounds (24, 556, 160, 22);
    styleSoundButton.setBounds (24, 580, 150, 24);
    x = 196;
    for (auto* k : { &cutoff, &reso, &envAmt, &decay, &sustain, &glide, &drive, &volume })
    {
        k->label.setBounds (x, 502, 90, 14);
        k->slider.setBounds (x, 516, 90, 82);
        x += 92;
    }
}
