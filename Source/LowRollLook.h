#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// LOWROLL brand: near-black, chrome, acid lime, halftone, spaced mono type.
namespace brand
{
    const juce::Colour bg        { 0xff111113 };
    const juce::Colour bgLift    { 0xff1c1d21 };
    const juce::Colour panel     { 0xff17181b };
    const juce::Colour panelEdge { 0xff2a2b30 };
    const juce::Colour lime      { 0xffc0f73b };
    const juce::Colour limeDim   { 0xff6f8f22 };
    const juce::Colour text      { 0xffe9eaee };
    const juce::Colour dim       { 0xff8b8d96 };
    const juce::Colour faint     { 0xff4a4c54 };
    const juce::Colour chromeHi  { 0xfff4f5f8 };
    const juce::Colour chromeMid { 0xffa9adb6 };
    const juce::Colour chromeLo  { 0xff4b4e56 };

    inline juce::Font mono (float size, bool bold = false, float spacing = 0.12f)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size,
                                              bold ? juce::Font::bold : juce::Font::plain))
                   .withExtraKerningFactor (spacing);
    }

    inline juce::ColourGradient chromeGradient (juce::Rectangle<float> r)
    {
        juce::ColourGradient g (chromeHi, r.getX(), r.getY(), chromeLo, r.getX(), r.getBottom(), false);
        g.addColour (0.45, chromeMid);
        g.addColour (0.52, chromeLo);
        g.addColour (0.60, chromeMid.brighter (0.3f));
        return g;
    }

    // Halftone dot field that fades in toward the bottom, with a faint lime tint
    inline void drawHalftone (juce::Graphics& g, juce::Rectangle<int> area, float spacing = 9.0f)
    {
        const float top = (float) area.getY(), h = (float) area.getHeight();
        for (float y = top; y < (float) area.getBottom(); y += spacing)
        {
            const float t = (y - top) / h;            // 0 at top, 1 at bottom
            const float alpha = t * t * 0.35f;
            if (alpha < 0.01f) continue;
            const float r = 0.6f + 0.9f * t;
            for (float x = (float) area.getX() + spacing * 0.5f; x < (float) area.getRight(); x += spacing)
            {
                const float cx = (x - area.getCentreX()) / (area.getWidth() * 0.5f);
                const float limeMix = juce::jlimit (0.0f, 1.0f, t * (1.0f - std::abs (cx)) * 0.9f);
                g.setColour (faint.interpolatedWith (limeDim, limeMix).withAlpha (alpha));
                g.fillEllipse (x - r, y - r, 2 * r, 2 * r);
            }
        }
    }
}

class LowRollLook : public juce::LookAndFeel_V4
{
public:
    LowRollLook()
    {
        using namespace brand;
        setColourScheme ({ bg, panel, panel, panelEdge, text, lime, juce::Colours::black, panel, text });
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::textColourId, text);
        setColour (juce::ComboBox::backgroundColourId, panel);
        setColour (juce::ComboBox::outlineColourId, panelEdge);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::ComboBox::arrowColourId, lime);
        setColour (juce::PopupMenu::backgroundColourId, bgLift);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, lime);
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::TextButton::buttonColourId, panel);
        setColour (juce::TextButton::buttonOnColourId, lime);
        setColour (juce::TextButton::textColourOffId, text);
        setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        setColour (juce::TooltipWindow::backgroundColourId, bgLift);
        setColour (juce::TooltipWindow::textColourId, text);
        setColour (juce::TooltipWindow::outlineColourId, panelEdge);
        setColour (juce::TextEditor::backgroundColourId, panel);
        setColour (juce::TextEditor::highlightColourId, limeDim);
        setColour (juce::CaretComponent::caretColourId, lime);
    }

    juce::Font getLabelFont (juce::Label&) override                 { return brand::mono (11.0f); }
    juce::Font getComboBoxFont (juce::ComboBox&) override           { return brand::mono (12.0f, false, 0.06f); }
    juce::Font getPopupMenuFont() override                          { return brand::mono (13.0f, false, 0.04f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override  { return brand::mono (12.0f, true, 0.18f); }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                           float startAngle, float endAngle, juce::Slider& slider) override
    {
        using namespace brand;
        auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (6.0f);
        const float size = std::min (bounds.getWidth(), bounds.getHeight());
        auto r = juce::Rectangle<float> (size, size).withCentre (bounds.getCentre());
        const float angle = startAngle + pos * (endAngle - startAngle);
        const auto c = r.getCentre();
        const float radius = size * 0.5f;
        const auto accent = slider.findColour (juce::Slider::rotarySliderFillColourId);

        // value track
        juce::Path track;
        track.addCentredArc (c.x, c.y, radius - 2.0f, radius - 2.0f, 0.0f, startAngle, endAngle, true);
        g.setColour (panelEdge);
        g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::Path value;
        value.addCentredArc (c.x, c.y, radius - 2.0f, radius - 2.0f, 0.0f, startAngle, angle, true);
        g.setColour (accent.withAlpha (0.25f));
        g.strokePath (value, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent);
        g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // chrome ring + dark face
        auto ring = r.reduced (radius * 0.22f);
        g.setGradientFill (chromeGradient (ring));
        g.fillEllipse (ring);
        auto face = ring.reduced (ring.getWidth() * 0.09f);
        g.setGradientFill (juce::ColourGradient (bgLift.brighter (0.08f), face.getX(), face.getY(),
                                                 bg, face.getX(), face.getBottom(), false));
        g.fillEllipse (face);

        // pointer
        const float pr = face.getWidth() * 0.5f;
        const juce::Point<float> tip (c.x + std::sin (angle) * pr * 0.72f, c.y - std::cos (angle) * pr * 0.72f);
        const juce::Point<float> base (c.x + std::sin (angle) * pr * 0.25f, c.y - std::cos (angle) * pr * 0.25f);
        g.setColour (accent);
        g.drawLine ({ base, tip }, 2.5f);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bgColour,
                               bool highlighted, bool down) override
    {
        using namespace brand;
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = b.getToggleState();
        auto fill = on ? b.findColour (juce::TextButton::buttonOnColourId) : bgColour;
        if (highlighted) fill = fill.brighter (0.08f);
        if (down) fill = fill.darker (0.15f);
        g.setColour (fill);
        g.fillRoundedRectangle (r, 6.0f);
        if (! on && fill != lime)
        {
            g.setColour (highlighted ? lime.withAlpha (0.6f) : panelEdge);
            g.drawRoundedRectangle (r, 6.0f, 1.0f);
        }
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool) override
    {
        using namespace brand;
        auto r = b.getLocalBounds().toFloat();
        auto pill = juce::Rectangle<float> (30.0f, 16.0f).withCentre ({ r.getX() + 17.0f, r.getCentreY() });
        const bool on = b.getToggleState();
        g.setColour (on ? lime : panelEdge);
        g.fillRoundedRectangle (pill, 8.0f);
        auto knob = juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ on ? pill.getRight() - 8.0f : pill.getX() + 8.0f, pill.getCentreY() });
        g.setColour (on ? juce::Colours::black : (highlighted ? text : dim));
        g.fillEllipse (knob);
        g.setColour (on ? text : dim);
        g.setFont (mono (11.0f, false, 0.14f));
        g.drawText (b.getButtonText().toUpperCase(), r.withTrimmedLeft (40.0f), juce::Justification::centredLeft);
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
    {
        using namespace brand;
        auto r = juce::Rectangle<float> (0, 0, (float) width, (float) height).reduced (0.5f);
        g.setColour (panel);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (box.isMouseOver (true) ? lime.withAlpha (0.6f) : panelEdge);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
        juce::Path arrow;
        const float ax = (float) width - 16.0f, ay = height * 0.5f;
        arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
        g.setColour (lime);
        g.fillPath (arrow);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 30, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float, float, float,
                           juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        if (style != juce::Slider::LinearBar)
        {
            LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, 0, 0, 0, style, s);
            return;
        }
        auto r = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (0.5f);
        g.setColour (brand::panel);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (s.isMouseOverOrDragging() ? brand::lime.withAlpha (0.6f) : brand::panelEdge);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
    }

    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        g.fillAll (brand::bgLift);
        g.setColour (brand::panelEdge);
        g.drawRect (0, 0, w, h);
    }
};
