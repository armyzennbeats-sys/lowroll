#include "PluginEditor.h"

namespace
{
    const juce::Colour bg          { 0xff141418 };
    const juce::Colour panel       { 0xff1e1e24 };
    const juce::Colour accent      { 0xffff5a36 };
    const juce::Colour accent2     { 0xff36c2ff };
    const juce::Colour textColour  { 0xffe8e8ec };
    const juce::Colour dimText     { 0xff8a8a96 };

    juce::Font uiFont (float size, bool bold = false)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }
}

//==============================================================================
void PatternView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 8.0f);
    area = area.reduced (10.0f, 8.0f);

    const auto& pat = proc.getUiPattern();
    const int bars = std::max (1, pat.bars);
    const double beats = bars * 4.0;
    const int steps = bars * 16;
    const float stepW = area.getWidth() / (float) steps;

    // grid and kick markers
    const float kickRow = 10.0f;
    auto roll = area.withTrimmedTop (kickRow + 4.0f);
    for (int s = 0; s <= steps; ++s)
    {
        const float x = area.getX() + (float) s * stepW;
        g.setColour (s % 16 == 0 ? juce::Colour (0xff4a4a56) : s % 4 == 0 ? juce::Colour (0xff32323c) : juce::Colour (0xff25252c));
        g.drawVerticalLine ((int) x, roll.getY(), roll.getBottom());
        if (s < steps)
        {
            for (int k : pat.kickSteps)
            {
                if (s % 16 == k)
                {
                    g.setColour (dimText);
                    g.fillEllipse (x + stepW * 0.5f - 3.0f, area.getY() + 2.0f, 6.0f, 6.0f);
                }
            }
        }
    }

    if (pat.notes.empty()) return;
    int lo = 127, hi = 0;
    for (auto& n : pat.notes) { lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
    lo -= 2; hi += 2;
    const float rowH = roll.getHeight() / (float) std::max (1, hi - lo + 1);

    for (auto& n : pat.notes)
    {
        const float x = roll.getX() + (float) (n.start / beats) * roll.getWidth();
        const float w = std::max (3.0f, (float) (n.length / beats) * roll.getWidth() - 1.0f);
        const float y = roll.getBottom() - (float) (n.pitch - lo + 1) * rowH;
        auto c = n.slide ? accent2 : accent;
        g.setColour (c.withAlpha (n.ghost ? 0.45f : 0.4f + 0.6f * n.velocity));
        g.fillRoundedRectangle (x, y, w, std::max (3.0f, rowH - 1.0f), 2.0f);
    }

    const double posBeats = proc.playPositionBeats.load();
    if (posBeats >= 0.0)
    {
        const float x = roll.getX() + (float) (std::fmod (posBeats, beats) / beats) * roll.getWidth();
        g.setColour (textColour.withAlpha (0.7f));
        g.drawVerticalLine ((int) x, roll.getY(), roll.getBottom());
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
    lnf.setColourScheme ({ bg, panel, panel, juce::Colour (0xff3a3a44), textColour, accent,
                           juce::Colours::white, panel, textColour });
    lnf.setColour (juce::Slider::rotarySliderFillColourId, accent);
    lnf.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff34343e));
    lnf.setColour (juce::Slider::thumbColourId, textColour);
    lnf.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2a2a32));
    lnf.setColour (juce::TextButton::buttonOnColourId, accent);
    lnf.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff2a2a32));
    lnf.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3a3a44));
    setLookAndFeel (&lnf);

    addCombo (style, "style", "Style");
    addCombo (bars, "bars", "Bars");
    addCombo (key, "key", "Key");
    addCombo (scale, "scale", "Scale");
    addCombo (kick, "kick", "Kick");
    addCombo (wave, "wave", "Sound");

    addKnob (density, "density", "Density", accent);
    addKnob (length, "length", "Length", accent);
    addKnob (slide, "slide", "Slide", accent2);
    addKnob (swing, "swing", "Swing", accent);
    addKnob (velocity, "velocity", "Velocity", accent);
    addKnob (kickSpace, "kickspace", "Kick space", accent);
    addKnob (octave, "octave", "Octave", accent);

    addKnob (cutoff, "cutoff", "Cutoff", accent2);
    addKnob (reso, "reso", "Reso", accent2);
    addKnob (envAmt, "envamt", "Env amt", accent2);
    addKnob (decay, "decay", "Decay", accent2);
    addKnob (sustain, "sustain", "Sustain", accent2);
    addKnob (glide, "glide", "Glide", accent2);
    addKnob (drive, "drive", "Drive", accent2);
    addKnob (volume, "volume", "Volume", accent2);

    rollSlider.setSliderStyle (juce::Slider::LinearBar);
    rollSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 80, 30);
    rollSlider.setColour (juce::Slider::trackColourId, juce::Colour (0xff2a2a32));
    rollSlider.setTooltip ("Each number is a different bassline. Drag or type a number.");
    addAndMakeVisible (rollSlider);
    rollAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "roll", rollSlider);
    rollLabel.setText ("Roll", juce::dontSendNotification);
    rollLabel.setFont (uiFont (12.0f));
    rollLabel.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (rollLabel);

    for (auto* b : { &prevButton, &nextButton, &diceButton, &saveButton, &previewButton })
        addAndMakeVisible (b);
    addAndMakeVisible (dragButton);

    prevButton.onClick = [this] { setRoll ((int) proc.apvts.getRawParameterValue ("roll")->load() - 1); };
    nextButton.onClick = [this] { setRoll ((int) proc.apvts.getRawParameterValue ("roll")->load() + 1); };
    diceButton.onClick = [this] { setRoll (random.nextInt ({ 1, 10000 })); };
    diceButton.setColour (juce::TextButton::buttonColourId, accent);
    diceButton.setTooltip ("Roll a random new bassline");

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

    addAndMakeVisible (fillsButton);
    addAndMakeVisible (synthButton);
    fillsAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "fills", fillsButton);
    synthAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "synth", synthButton);
    synthButton.setTooltip ("Turn off to use only the MIDI output with your own synth");

    addAndMakeVisible (patternView);

    styleInfo.setFont (uiFont (11.0f));
    styleInfo.setColour (juce::Label::textColourId, dimText);
    styleInfo.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (styleInfo);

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
    addAndMakeVisible (styleSoundButton);

    setSize (900, 560);
    startTimerHz (30);
}

LowRollEditor::~LowRollEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void LowRollEditor::addKnob (Knob& k, const juce::String& paramId, const juce::String& name, juce::Colour colour)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    k.slider.setColour (juce::Slider::rotarySliderFillColourId, colour);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (k.slider);
    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, k.slider);
    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (uiFont (12.0f));
    k.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (k.label);
}

void LowRollEditor::addCombo (Combo& c, const juce::String& paramId, const juce::String& name)
{
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (param->choices, 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, paramId, c.box);
    c.label.setText (name, juce::dontSendNotification);
    c.label.setFont (uiFont (12.0f));
    c.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (c.label);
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
            styleInfo.setText ("Typical tempo " + juce::String (tempos[(size_t) st]) + "   |   Suggested sound: "
                                   + juce::String (sounds[(size_t) st]), juce::dontSendNotification);
    }
    patternView.repaint();
    lastVersion = proc.getPatternVersion();
}

void LowRollEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (textColour);
    g.setFont (uiFont (24.0f, true));
    g.drawText ("LOWROLL", 18, 12, 160, 30, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (uiFont (12.0f));
    g.drawText ("house bassline generator", 140, 18, 200, 20, juce::Justification::centredLeft);

    g.setColour (dimText);
    g.setFont (uiFont (11.0f, true));
    g.drawText ("BASSLINE", 18, 296, 200, 14, juce::Justification::centredLeft);
    g.drawText ("SOUND", 18, 426, 200, 14, juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xff2a2a32));
    g.drawHorizontalLine (418, 18.0f, (float) getWidth() - 18.0f);
}

void LowRollEditor::resized()
{
    const int w = getWidth();

    // top bar
    style.label.setBounds (360, 4, 80, 14);
    style.box.setBounds (360, 18, 170, 28);
    rollLabel.setBounds (544, 4, 60, 14);
    prevButton.setBounds (544, 18, 28, 28);
    rollSlider.setBounds (574, 18, 70, 28);
    nextButton.setBounds (646, 18, 28, 28);
    diceButton.setBounds (680, 18, 62, 28);
    previewButton.setBounds (w - 152, 18, 134, 28);
    styleInfo.setBounds (360, 46, 420, 12);

    // pattern
    patternView.setBounds (18, 62, w - 36, 176);

    // action row
    dragButton.setBounds (18, 248, 140, 34);
    saveButton.setBounds (166, 248, 100, 34);
    int x = 290;
    for (auto* c : { &bars, &key, &scale, &kick })
    {
        const int cw = c == &kick ? 150 : (c == &scale ? 150 : 70);
        c->label.setBounds (x, 240, cw, 12);
        c->box.setBounds (x, 254, cw, 28);
        x += cw + 10;
    }
    fillsButton.setBounds (x, 254, 70, 28);

    // bassline knobs
    const int knobW = 84, knobH = 78;
    x = 18;
    for (auto* k : { &density, &length, &slide, &swing, &velocity, &kickSpace, &octave })
    {
        k->label.setBounds (x, 312, knobW, 14);
        k->slider.setBounds (x, 326, knobW, knobH);
        x += knobW + 8;
    }

    // sound
    wave.label.setBounds (18, 444, 120, 12);
    wave.box.setBounds (18, 458, 120, 28);
    synthButton.setBounds (18, 494, 140, 26);
    styleSoundButton.setBounds (18, 524, 130, 26);
    x = 160;
    for (auto* k : { &cutoff, &reso, &envAmt, &decay, &sustain, &glide, &drive, &volume })
    {
        k->label.setBounds (x, 442, knobW, 14);
        k->slider.setBounds (x, 456, knobW, knobH);
        x += knobW + 2;
    }
}
