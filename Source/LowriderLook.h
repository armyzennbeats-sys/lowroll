#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

// LOWROLL x West Coast lowrider: candy lime flake paint, chrome, hand pinstriping,
// wire wheels with knock-off spinners, a car-club plaque, a hydraulic switch box.
namespace lr
{
    const juce::Colour black     { 0xff08090a };
    const juce::Colour panel     { 0xff111316 };
    const juce::Colour lime      { 0xffc0f73b };
    const juce::Colour limeDeep  { 0xff6f9a14 };
    const juce::Colour gold      { 0xffd9aa45 };
    const juce::Colour goldLo    { 0xff7f5a1c };
    const juce::Colour cream     { 0xfff2ead2 };
    const juce::Colour text      { 0xffe9eaee };
    const juce::Colour dim       { 0xff8b8f99 };
    const juce::Colour chromeHi  { 0xfff6f7fa };
    const juce::Colour chromeMid { 0xffa9adb6 };
    const juce::Colour chromeLo  { 0xff42454c };

    inline juce::Font mono (float size, bool bold = false, float spacing = 0.14f)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size, bold ? juce::Font::bold : juce::Font::plain))
                   .withExtraKerningFactor (spacing);
    }
    inline juce::Font sans (float size, bool bold = false)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }
    inline juce::Font script (float size)
    {
        static juce::Typeface::Ptr tf = juce::Typeface::createSystemTypefaceFor (BinaryData::YellowtailRegular_ttf, BinaryData::YellowtailRegular_ttfSize);
        return juce::Font (juce::FontOptions (tf).withHeight (size));
    }

    inline juce::ColourGradient chrome (juce::Rectangle<float> r, bool vertical = true)
    {
        juce::ColourGradient g (chromeHi, r.getX(), r.getY(), chromeLo, vertical ? r.getX() : r.getRight(), vertical ? r.getBottom() : r.getY(), false);
        g.addColour (0.42, chromeMid);
        g.addColour (0.5, chromeLo);
        g.addColour (0.58, chromeMid.brighter (0.35f));
        g.addColour (0.85, chromeHi.darker (0.15f));
        return g;
    }

    // Candy lime over black with metal flake and the brand halftone, made once
    inline juce::Image makePaint (int w, int h)
    {
        juce::Image img (juce::Image::RGB, w, h, false);
        juce::Graphics g (img);
        juce::ColourGradient base (juce::Colour (0xff15181a), w * 0.5f, h * 0.38f, juce::Colour (0xff050605), 0.0f, (float) h * 1.1f, true);
        g.setGradientFill (base);
        g.fillAll();
        // candy sheen bands
        for (int i = 0; i < 3; ++i)
        {
            juce::ColourGradient band (lime.withAlpha (0.0f), 0, h * (0.2f + 0.25f * i), lime.withAlpha (0.018f - 0.004f * i), w * 0.5f, h * (0.28f + 0.25f * i), false);
            band.addColour (1.0, lime.withAlpha (0.0f));
            g.setGradientFill (band);
            g.fillRect (0, 0, w, h);
        }
        // metal flake
        juce::Random rng (1964);
        for (int i = 0; i < w * h / 260; ++i)
        {
            const float x = rng.nextFloat() * w, y = rng.nextFloat() * h;
            const float b = rng.nextFloat();
            g.setColour ((b > 0.93f ? juce::Colours::white : lime).withAlpha (0.03f + 0.12f * b * b));
            g.fillRect (x, y, 1.0f, 1.0f);
        }
        // halftone rising from the bottom
        for (float y = h * 0.55f; y < h; y += 9.0f)
        {
            const float t = (y - h * 0.55f) / (h * 0.45f);
            const float r = 0.5f + 1.1f * t;
            for (float x = 4.5f; x < w; x += 9.0f)
            {
                const float cx = std::abs (x - w * 0.5f) / (w * 0.5f);
                g.setColour (lime.withAlpha (0.10f * t * (1.0f - 0.6f * cx)));
                g.fillEllipse (x - r, y - r, r * 2, r * 2);
            }
        }
        return img;
    }

    // Hand pinstripe flourish (mirrored scrolls, teardrops and a spear), two-tone like a striper would pull it
    inline juce::Path flourishPath (juce::Rectangle<float> r)
    {
        juce::Path half;
        auto P = [&r] (float x, float y) { return juce::Point<float> (r.getCentreX() + x * r.getWidth() * 0.5f, r.getCentreY() + y * r.getHeight()); };
        half.startNewSubPath (P (0.03f, 0.0f));
        half.cubicTo (P (0.22f, -0.42f), P (0.55f, -0.36f), P (0.70f, -0.06f));
        half.cubicTo (P (0.78f, 0.12f), P (0.64f, 0.26f), P (0.57f, 0.12f));
        half.cubicTo (P (0.53f, 0.04f), P (0.60f, -0.02f), P (0.64f, 0.04f));
        half.startNewSubPath (P (0.05f, 0.06f));
        half.cubicTo (P (0.30f, 0.34f), P (0.76f, 0.34f), P (0.97f, 0.04f));
        half.startNewSubPath (P (0.97f, 0.04f));
        half.cubicTo (P (0.93f, -0.06f), P (0.99f, -0.10f), P (1.0f, -0.02f));
        half.startNewSubPath (P (0.02f, -0.03f));
        half.cubicTo (P (0.08f, -0.20f), P (0.20f, -0.16f), P (0.16f, -0.05f));
        half.cubicTo (P (0.13f, 0.02f), P (0.06f, 0.01f), P (0.02f, -0.03f));
        juce::Path full = half;
        full.addPath (half, juce::AffineTransform::scale (-1.0f, 1.0f, r.getCentreX(), r.getCentreY()));
        // centre spear and teardrop
        full.startNewSubPath (P (0.0f, -0.46f));
        full.lineTo (P (0.035f, -0.18f)); full.lineTo (P (0.0f, -0.08f)); full.lineTo (P (-0.035f, -0.18f)); full.closeSubPath();
        full.addEllipse (P (-0.018f, 0.12f).x, P (0, 0.12f).y, r.getWidth() * 0.018f, r.getHeight() * 0.22f);
        return full;
    }

    inline void drawFlourish (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour main = cream, juce::Colour accent = lime, float weight = 1.5f)
    {
        auto p = flourishPath (r);
        g.setColour (accent.withAlpha (0.75f));
        g.strokePath (p, juce::PathStrokeType (weight * 0.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (1.2f, 1.6f));
        g.setColour (main.withAlpha (0.9f));
        g.strokePath (p, juce::PathStrokeType (weight, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Corner scroll for panels
    inline void drawCornerScroll (juce::Graphics& g, juce::Point<float> corner, float size, int quadrant, juce::Colour c = cream)
    {
        const float sx = (quadrant == 1 || quadrant == 2) ? -1.0f : 1.0f, sy = (quadrant >= 2) ? -1.0f : 1.0f;
        juce::Path p;
        p.startNewSubPath (0, size);
        p.cubicTo (0, size * 0.3f, size * 0.3f, 0, size, 0);
        p.startNewSubPath (size * 0.18f, size * 0.62f);
        p.cubicTo (size * 0.18f, size * 0.3f, size * 0.3f, size * 0.18f, size * 0.62f, size * 0.18f);
        p.cubicTo (size * 0.5f, size * 0.32f, size * 0.32f, size * 0.36f, size * 0.36f, size * 0.5f);
        p.applyTransform (juce::AffineTransform::scale (sx, sy).translated (corner));
        g.setColour (c.withAlpha (0.22f));
        g.strokePath (p, juce::PathStrokeType (1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    inline void drawChromeFrame (juce::Graphics& g, juce::Rectangle<float> r, float radius, float thickness)
    {
        juce::Path ring;
        ring.addRoundedRectangle (r, radius);
        ring.addRoundedRectangle (r.reduced (thickness), juce::jmax (0.0f, radius - thickness));
        ring.setUsingNonZeroWinding (false);
        g.setGradientFill (chrome (r));
        g.fillPath (ring);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawRoundedRectangle (r.reduced (thickness), juce::jmax (0.0f, radius - thickness), 1.0f);
    }

    // Chrome chain around a rectangle (the car-club plaque border)
    inline void drawChain (juce::Graphics& g, juce::Rectangle<float> r, float link = 13.0f)
    {
        auto drawLink = [&] (juce::Point<float> c, bool horizontal, bool flat)
        {
            const float lw = link * 0.95f, lh = link * 0.52f;
            auto box = horizontal ? juce::Rectangle<float> (lw, lh) : juce::Rectangle<float> (lh, lw);
            box = box.withCentre (c);
            if (flat)
            {
                g.setGradientFill (chrome (box, horizontal));
                g.fillRoundedRectangle (box.reduced (horizontal ? 0.0f : lh * 0.32f, horizontal ? lh * 0.32f : 0.0f), lh * 0.2f);
            }
            else
            {
                g.setGradientFill (chrome (box, ! horizontal));
                g.drawRoundedRectangle (box, lh * 0.5f, 2.2f);
                g.setColour (juce::Colours::black.withAlpha (0.4f));
                g.drawRoundedRectangle (box.reduced (1.6f), lh * 0.4f, 0.8f);
            }
        };
        auto edge = [&] (juce::Point<float> a, juce::Point<float> b, bool horizontal)
        {
            const float len = a.getDistanceFrom (b);
            const int n = juce::jmax (2, (int) (len / (link * 0.78f)));
            for (int i = 0; i <= n; ++i)
                drawLink (a + (b - a) * ((float) i / (float) n), horizontal, i % 2 == 1);
        };
        edge (r.getTopLeft(), r.getTopRight(), true);
        edge (r.getBottomLeft(), r.getBottomRight(), true);
        edge (r.getTopLeft(), r.getBottomLeft(), false);
        edge (r.getTopRight(), r.getBottomRight(), false);
    }

    // Car-club plaque silhouette: wide panel with scalloped corners and a raised crown in the middle
    inline juce::Path plaquePath (juce::Rectangle<float> r)
    {
        juce::Path p;
        const float c = 18.0f, crownW = r.getWidth() * 0.22f, crownH = 10.0f;
        const float x0 = r.getX(), y0 = r.getY() + crownH, x1 = r.getRight(), y1 = r.getBottom(), cx = r.getCentreX();
        p.startNewSubPath (x0 + c, y0);
        p.lineTo (cx - crownW * 0.5f - 14, y0);
        p.quadraticTo (cx - crownW * 0.5f, y0, cx - crownW * 0.5f + 8, y0 - crownH * 0.6f);
        p.quadraticTo (cx, r.getY() - 4, cx + crownW * 0.5f - 8, y0 - crownH * 0.6f);
        p.quadraticTo (cx + crownW * 0.5f, y0, cx + crownW * 0.5f + 14, y0);
        p.lineTo (x1 - c, y0);
        p.quadraticTo (x1 - c, y0 + c, x1, y0 + c);       // scalloped corners
        p.lineTo (x1, y1 - c);
        p.quadraticTo (x1 - c, y1 - c, x1 - c, y1);
        p.lineTo (x0 + c, y1);
        p.quadraticTo (x0 + c, y1 - c, x0, y1 - c);
        p.lineTo (x0, y0 + c);
        p.quadraticTo (x0 + c, y0 + c, x0 + c, y0);
        p.closeSubPath();
        return p;
    }

    inline void drawPlaque (juce::Graphics& g, juce::Rectangle<float> r)
    {
        auto p = plaquePath (r);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillPath (p, juce::AffineTransform::translation (0, 6));
        juce::ColourGradient face (juce::Colour (0xff15181c), r.getX(), r.getY(), juce::Colour (0xff0b0c0e), r.getX(), r.getBottom(), false);
        g.setGradientFill (face);
        g.fillPath (p);
        g.setGradientFill (chrome (r));
        g.strokePath (p, juce::PathStrokeType (4.0f));
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.strokePath (p, juce::PathStrokeType (1.0f), juce::AffineTransform::scale (0.994f, 0.985f, r.getCentreX(), r.getCentreY()));
    }

    // Panel: dark candy inset with chrome trim and corner scrolls
    inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, const juce::String& sub = {})
    {
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (r.translated (0, 5), 14);
        g.setColour (panel.withAlpha (0.86f));
        g.fillRoundedRectangle (r, 14);
        drawChromeFrame (g, r, 14, 1.6f);
        // a single fine pinstripe inside the trim
        g.setColour (cream.withAlpha (0.10f));
        g.drawRoundedRectangle (r.reduced (6.0f), 10, 0.8f);
        if (title.isNotEmpty())
        {
            g.setColour (lime);
            g.fillRoundedRectangle (r.getX() + 22, r.getY() + 22, 14, 3, 1.5f);
            g.setColour (text);
            g.setFont (mono (14.0f, true, 0.28f));
            g.drawText (title.toUpperCase(), (int) r.getX() + 44, (int) r.getY() + 12, 300, 22, juce::Justification::centredLeft);
            if (sub.isNotEmpty())
            {
                const float tw = juce::GlyphArrangement::getStringWidth (mono (14.0f, true, 0.28f), title.toUpperCase());
                g.setColour (dim);
                g.setFont (mono (10.0f, false, 0.22f));
                g.drawText (sub, (int) (r.getX() + 56 + tw), (int) r.getY() + 12, 300, 22, juce::Justification::centredLeft);
            }
        }
    }

    // Whitewall tyre + wire wheel + two-ear knock-off spinner; the lime arc is the value
    inline void drawWireWheel (juce::Graphics& g, juce::Rectangle<float> area, float pos, bool enabled = true)
    {
        const float r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
        const auto c = area.getCentre();
        const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
        const float ang = a0 + pos * (a1 - a0);
        // value arc on the outside
        juce::Path track; track.addCentredArc (c.x, c.y, r - 2.5f, r - 2.5f, 0, a0, a1, true);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::Path val; val.addCentredArc (c.x, c.y, r - 2.5f, r - 2.5f, 0, a0, ang, true);
        g.setColour (lime.withAlpha (0.3f));
        g.strokePath (val, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (enabled ? lime : dim);
        g.strokePath (val, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        // tyre
        const float tr = r - 8.0f;
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillEllipse (c.x - tr, c.y - tr + 4, tr * 2, tr * 2);
        g.setColour (juce::Colour (0xff121212));
        g.fillEllipse (c.x - tr, c.y - tr, tr * 2, tr * 2);
        const float ww = tr * 0.82f; // whitewall
        g.setColour (cream.withAlpha (0.28f));
        g.drawEllipse (c.x - ww, c.y - ww, ww * 2, ww * 2, tr * 0.07f);
        // rim
        const float rr = tr * 0.68f;
        g.setGradientFill (chrome ({ c.x - rr, c.y - rr, rr * 2, rr * 2 }));
        g.fillEllipse (c.x - rr, c.y - rr, rr * 2, rr * 2);
        g.setColour (juce::Colour (0xff1a1b1e));
        const float dish = rr * 0.86f;
        g.fillEllipse (c.x - dish, c.y - dish, dish * 2, dish * 2);
        // crossed spokes
        const int spokes = 24;
        for (int i = 0; i < spokes; ++i)
        {
            const float t = juce::MathConstants<float>::twoPi * (float) i / (float) spokes;
            const float t2 = t + (i % 2 ? 0.55f : -0.55f);
            g.setColour (chromeMid.withAlpha (0.55f));
            g.drawLine (c.x + std::cos (t) * rr * 0.22f, c.y + std::sin (t) * rr * 0.22f, c.x + std::cos (t2) * dish, c.y + std::sin (t2) * dish, 0.9f);
        }
        // hub + spinner (points at the value)
        const float hub = rr * 0.30f;
        g.setGradientFill (chrome ({ c.x - hub, c.y - hub, hub * 2, hub * 2 }));
        g.fillEllipse (c.x - hub, c.y - hub, hub * 2, hub * 2);
        juce::Path spinner;
        const float ear = rr * 0.62f, earW = rr * 0.17f;
        spinner.addRoundedRectangle (-earW * 0.5f, -ear, earW, ear * 2, earW * 0.5f);
        spinner.addEllipse (-hub * 0.7f, -hub * 0.7f, hub * 1.4f, hub * 1.4f);
        spinner.applyTransform (juce::AffineTransform::rotation (ang).translated (c));
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillPath (spinner, juce::AffineTransform::translation (1.0f, 2.0f));
        g.setGradientFill (chrome (area));
        g.fillPath (spinner);
        // pointer tip in lime
        const float px = std::sin (ang), py = -std::cos (ang);
        g.setColour (enabled ? lime : dim);
        g.fillEllipse (c.x + px * ear * 0.82f - 2.5f, c.y + py * ear * 0.82f - 2.5f, 5.0f, 5.0f);
    }

    // Hydraulic switch box toggle: chrome bat switch, lime LED when on
    inline void drawToggle (juce::Graphics& g, juce::Rectangle<float> r, bool on)
    {
        auto plate = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), 30.0f), r.getHeight());
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (plate.translated (0, 2), 6);
        g.setGradientFill (chrome (plate));
        g.fillRoundedRectangle (plate, 6);
        const auto c = plate.getCentre();
        g.setColour (juce::Colour (0xff1b1c1f));
        g.fillEllipse (c.x - 7, c.y - 7, 14, 14);
        // bat
        juce::Path bat;
        const float dir = on ? -1.0f : 1.0f;
        bat.addRoundedRectangle (c.x - 3.5f, c.y + (on ? -plate.getHeight() * 0.42f : 0.0f), 7.0f, plate.getHeight() * 0.42f, 3.5f);
        g.setGradientFill (chrome (plate, false));
        g.fillPath (bat);
        g.setGradientFill (chrome ({ c.x - 5, c.y + dir * plate.getHeight() * 0.40f - 5, 10, 10 }));
        g.fillEllipse (c.x - 5.5f, c.y + dir * plate.getHeight() * 0.40f - 5.5f, 11, 11);
        // LED
        const auto led = juce::Rectangle<float> (7, 7).withCentre ({ plate.getRight() + 9, plate.getY() + 7 });
        if (on) { g.setColour (lime.withAlpha (0.35f)); g.fillEllipse (led.expanded (4)); }
        g.setColour (on ? lime : juce::Colour (0xff2a2d2f));
        g.fillEllipse (led);
    }

    // Candy button with chrome bezel (GENERATE etc.)
    inline void drawCandyButton (juce::Graphics& g, juce::Rectangle<float> r, bool down, bool candy, bool highlighted)
    {
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (r.translated (0, down ? 1.5f : 4.0f), r.getHeight() * 0.32f);
        g.setGradientFill (chrome (r));
        g.fillRoundedRectangle (r, r.getHeight() * 0.32f);
        auto in = r.reduced (3.0f).translated (0, down ? 1.0f : 0.0f);
        if (candy)
        {
            juce::ColourGradient cg (lime.brighter (0.25f), in.getX(), in.getY(), limeDeep, in.getX(), in.getBottom(), false);
            cg.addColour (0.5, lime);
            g.setGradientFill (cg);
        }
        else
        {
            juce::ColourGradient cg (juce::Colour (0xff2a2d31), in.getX(), in.getY(), juce::Colour (0xff0e0f11), in.getX(), in.getBottom(), false);
            g.setGradientFill (cg);
        }
        g.fillRoundedRectangle (in, in.getHeight() * 0.3f);
        // flake
        juce::Random rng ((juce::int64) (r.getX() * 7 + r.getY()));
        for (int i = 0; i < (int) (in.getWidth() * in.getHeight() / 26); ++i)
        {
            g.setColour (juce::Colours::white.withAlpha (candy ? 0.08f * rng.nextFloat() : 0.03f * rng.nextFloat()));
            g.fillRect (in.getX() + rng.nextFloat() * in.getWidth(), in.getY() + rng.nextFloat() * in.getHeight(), 1.0f, 1.0f);
        }
        g.setColour (juce::Colours::white.withAlpha (highlighted ? 0.3f : 0.18f));
        g.fillRoundedRectangle (in.withHeight (in.getHeight() * 0.42f).reduced (4, 2), in.getHeight() * 0.2f);
    }

    // Speedometer for the DAW tempo, with the style's tempo range painted in lime
    inline void drawSpeedo (juce::Graphics& g, juce::Rectangle<float> r, double bpm, int lo, int hi)
    {
        const auto c = r.getCentre();
        const float R = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillEllipse (c.x - R, c.y - R + 3, R * 2, R * 2);
        g.setGradientFill (chrome (r));
        g.fillEllipse (c.x - R, c.y - R, R * 2, R * 2);
        const float f = R - 4;
        juce::ColourGradient face (juce::Colour (0xff1c2014), c.x, c.y - f, juce::Colour (0xff060706), c.x, c.y + f, false);
        g.setGradientFill (face);
        g.fillEllipse (c.x - f, c.y - f, f * 2, f * 2);
        const double minB = 80, maxB = 160;
        const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
        auto angOf = [&] (double b) { return a0 + (float) ((juce::jlimit (minB, maxB, b) - minB) / (maxB - minB)) * (a1 - a0); };
        juce::Path band; band.addCentredArc (c.x, c.y, f - 6, f - 6, 0, angOf (lo), angOf (hi), true);
        g.setColour (lime.withAlpha (0.85f));
        g.strokePath (band, juce::PathStrokeType (5.0f));
        for (int b = 80; b <= 160; b += 5)
        {
            const float a = angOf (b);
            const float len = b % 20 == 0 ? 8.0f : 4.0f;
            g.setColour (cream.withAlpha (b % 20 == 0 ? 0.9f : 0.5f));
            g.drawLine (c.x + std::sin (a) * (f - 3), c.y - std::cos (a) * (f - 3), c.x + std::sin (a) * (f - 3 - len), c.y - std::cos (a) * (f - 3 - len), 1.2f);
            if (b % 20 == 0)
            {
                g.setFont (mono (8.5f));
                g.drawText (juce::String (b), (int) (c.x + std::sin (a) * (f - 19) - 12), (int) (c.y - std::cos (a) * (f - 19) - 6), 24, 12, juce::Justification::centred);
            }
        }
        if (bpm > 0)
        {
            const float a = angOf (bpm);
            g.setColour (juce::Colour (0xffff5a36));
            g.drawLine (c.x, c.y, c.x + std::sin (a) * (f - 8), c.y - std::cos (a) * (f - 8), 2.2f);
        }
        g.setGradientFill (chrome ({ c.x - 6, c.y - 6, 12, 12 }));
        g.fillEllipse (c.x - 5, c.y - 5, 10, 10);
    }
}

class LowriderLook : public juce::LookAndFeel_V4
{
public:
    LowriderLook()
    {
        using namespace lr;
        setColourScheme ({ black, panel, panel, chromeLo, text, lime, juce::Colours::black, panel, text });
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff121416));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, lime);
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::headerTextColourId, gold);
        setColour (juce::ComboBox::textColourId, juce::Colour (0xff15171a));
        setColour (juce::ComboBox::arrowColourId, juce::Colour (0xff15171a));
        setColour (juce::Label::textColourId, text);
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff121416));
        setColour (juce::TooltipWindow::textColourId, text);
        setColour (juce::TooltipWindow::outlineColourId, lime.withAlpha (0.5f));
        setColour (juce::TextButton::textColourOffId, text);
        setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        setColour (juce::ToggleButton::textColourId, text);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider& s) override
    {
        lr::drawWireWheel (g, juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f), pos, s.isEnabled());
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (r.translated (0, 2), 7);
        g.setGradientFill (lr::chrome (r));
        g.fillRoundedRectangle (r, 7);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawRoundedRectangle (r.reduced (0.5f), 7, 1.0f);
        juce::Path arrow;
        const float ax = r.getRight() - 20, ay = r.getCentreY();
        arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
        g.setColour (box.findColour (juce::ComboBox::arrowColourId));
        g.fillPath (arrow);
    }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (12, 1, box.getWidth() - 34, box.getHeight() - 2);
        label.setFont (lr::sans (14.0f, true));
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return lr::sans (14.0f, true); }
    juce::Font getPopupMenuFont() override { return lr::sans (15.0f); }

    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        g.fillAll (juce::Colour (0xff111316));
        g.setColour (lr::lime.withAlpha (0.4f));
        g.drawRect (0, 0, w, h, 1);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        const bool candy = b.getProperties()["candy"] || b.getToggleState();
        lr::drawCandyButton (g, b.getLocalBounds().toFloat().reduced (1.0f), down, candy, over);
    }
    juce::Font getTextButtonFont (juce::TextButton& b, int h) override
    {
        return b.getProperties()["scriptFont"] ? lr::script ((float) h * 0.62f) : lr::mono (juce::jmin (13.0f, h * 0.42f), true, 0.18f);
    }
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down) override
    {
        const bool candy = b.getProperties()["candy"] || b.getToggleState();
        g.setFont (getTextButtonFont (b, b.getHeight()));
        g.setColour (candy ? juce::Colour (0xff10140a) : lr::text);
        g.drawText (b.getButtonText(), b.getLocalBounds().translated (0, down ? 1 : 0), juce::Justification::centred);
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool) override
    {
        auto r = b.getLocalBounds().toFloat();
        lr::drawToggle (g, r.removeFromLeft (30.0f), b.getToggleState());
        g.setColour (b.getToggleState() ? lr::lime : lr::text);
        g.setFont (lr::mono (11.5f, true, 0.18f));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (22), juce::Justification::centredLeft);
    }
};
