#pragma once
#include "PluginProcessor.h"

class PatternView : public juce::Component
{
public:
    explicit PatternView (LowRollProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    LowRollProcessor& proc;
};

// Drag this onto a track or channel in your DAW to drop the bassline as MIDI
class DragMidiButton : public juce::TextButton
{
public:
    explicit DragMidiButton (LowRollProcessor& p) : juce::TextButton ("Drag MIDI"), proc (p)
    {
        setTooltip ("Drag onto your DAW to drop the bassline as MIDI");
    }
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override { dragging = false; juce::TextButton::mouseUp (e); }
private:
    LowRollProcessor& proc;
    bool dragging = false;
};

class LowRollEditor : public juce::AudioProcessorEditor,
                      public juce::DragAndDropContainer,
                      private juce::Timer
{
public:
    explicit LowRollEditor (LowRollProcessor&);
    ~LowRollEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setRoll (int value);

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    struct Combo
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };

    void addKnob (Knob& k, const juce::String& paramId, const juce::String& name, juce::Colour colour);
    void addCombo (Combo& c, const juce::String& paramId, const juce::String& name);

    LowRollProcessor& proc;
    juce::LookAndFeel_V4 lnf;
    juce::TooltipWindow tooltips { this, 600 };

    Combo style, bars, key, scale, kick, wave;
    Knob density, length, slide, swing, velocity, kickSpace, octave;
    Knob cutoff, reso, envAmt, decay, sustain, glide, drive, volume;
    juce::Slider rollSlider;
    juce::Label rollLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> rollAttachment;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, diceButton { "Roll!" }, saveButton { "Save MIDI" };
    juce::TextButton previewButton { "Preview" };
    juce::TextButton styleSoundButton { "Use style sound" };
    juce::Label styleInfo;
    int lastStyle = -1;
    juce::ToggleButton fillsButton { "Fills" }, synthButton { "Built-in synth" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> fillsAttachment, synthAttachment;
    DragMidiButton dragButton;
    PatternView patternView;
    std::unique_ptr<juce::FileChooser> chooser;
    int lastVersion = -1;
    juce::Random random;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LowRollEditor)
};
