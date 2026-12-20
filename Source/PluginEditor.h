#pragma once
#include "PluginProcessor.h"
#include "LowriderLook.h"

class LowRollCanvas;

class LowRollEditor : public juce::AudioProcessorEditor,
                      public juce::DragAndDropContainer,
                      public juce::FileDragAndDropTarget,
                      private juce::Timer
{
public:
    explicit LowRollEditor (LowRollProcessor&);
    ~LowRollEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override {}

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

    void setUiScale (float s);
    float getUiScale() const { return uiScale; }
    juce::PropertiesFile& settings() { return *props; }

    static constexpr int designW = 1200, designH = 780;

private:
    void timerCallback() override;

    LowRollProcessor& proc;
    LowriderLook look;
    std::unique_ptr<juce::PropertiesFile> props;
    std::unique_ptr<LowRollCanvas> canvas;
    juce::TooltipWindow tooltips { this, 700 };
    float uiScale = 0.8f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LowRollEditor)
};
