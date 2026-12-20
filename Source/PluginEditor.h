#pragma once
#include "PluginProcessor.h"
#include "LowRollLook.h"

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
    explicit DragMidiButton (LowRollProcessor& p) : juce::TextButton ("DRAG MIDI"), proc (p)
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

    void addKnob (Knob& k, const juce::String& paramId, const juce::String& name, bool soundSection);
    void addCombo (Combo& c, const juce::String& paramId, const juce::String& name);
    void styleCaption (juce::Label& l, const juce::String& text);
    void drawSectionHeader (juce::Graphics&, const juce::String& title, int x, int y, int width);

    LowRollProcessor& proc;
    LowRollLook look;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Image wordmark, icon;

    Combo style, bars, key, scale, kick, wave;
    Knob density, length, slide, swing, velocity, kickSpace, octave;
    Knob cutoff, reso, envAmt, decay, sustain, glide, drive, volume;
    juce::Slider rollSlider;
    juce::Label rollLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> rollAttachment;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, generateButton { "GENERATE" }, saveButton { "SAVE MIDI" };
    juce::TextButton previewButton { "PREVIEW" };
    juce::TextButton styleSoundButton { "USE STYLE SOUND" };
    juce::ToggleButton fillsButton { "Fills" }, synthButton { "Built-in synth" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> fillsAttachment, synthAttachment;
    DragMidiButton dragButton;
    PatternView patternView;
    juce::Label styleInfo;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Random random;
    int lastStyle = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LowRollEditor)
};
