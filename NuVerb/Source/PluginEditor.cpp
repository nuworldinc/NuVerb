#include "PluginEditor.h"
#include "BinaryData.h"
#include <array>
#include <cmath>
#include <vector>

namespace
{
    const juce::Colour gold      { 0xffc9a227 };
    const juce::Colour goldLight { 0xffe8c96a };
    const juce::Colour goldDark  { 0xff7a5c14 };
    const juce::Colour panel     { 0xff17181c };
    const juce::Colour panelEdge { 0xff3a3d45 };
    const juce::Colour ink       { 0xfff2ead2 };
    const juce::Colour greyMid   { 0xff83848a };
    const juce::Colour greyBtn   { 0xff2f2f34 };
    const juce::Colour bypassRed { 0xffff4517 };
    const juce::Colour bypassRedLight { 0xffff7a4d };

    //==========================================================================
    /** Polished black-and-gold look: 3D gold rotary knobs (radial-gradient
        metal with rim, cap and pointer — no flat arc sliders), gradient
        pills, and the small bold button font. Disabled controls (bypass, or
        BRIGHTNESS in room modes) draw in honest greys — thumb/pointer too. */
    struct NuVerbLookAndFeel : public juce::LookAndFeel_V4
    {
        juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
        {
            return juce::Font (juce::jmin (11.5f, buttonHeight * 0.55f), juce::Font::bold);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b,
                                   const juce::Colour&, bool highlighted, bool down) override
        {
            auto bounds = b.getLocalBounds().toFloat().reduced (0.5f, 0.5f);
            const bool on = b.getToggleState();
            const bool enabled = b.isEnabled();
            const bool isBypass = (b.getComponentID() == "bypass");
            juce::Colour top, bottom, border;

            if (! enabled)
            {
                top = juce::Colour (0xff35353b); bottom = juce::Colour (0xff222227);
                border = juce::Colour (0xff55565c);
            }
            else if (isBypass && on)
            {
                top = bypassRedLight; bottom = juce::Colour (0xffe83a0c);
                border = bypassRedLight;
            }
            else if (on || (isBypass && ! on))
            {
                top = goldLight; bottom = gold;
                border = goldLight;
            }
            else
            {
                top = juce::Colour (0xff26272c); bottom = juce::Colour (0xff141518);
                border = panelEdge;
            }
            if (down && enabled) { top = top.darker (0.15f); bottom = bottom.darker (0.15f); }
            if (highlighted && enabled) { top = top.brighter (0.12f); bottom = bottom.brighter (0.08f); }

            g.setGradientFill (juce::ColourGradient (top, bounds.getCentreX(), bounds.getY(),
                                                     bottom, bounds.getCentreX(), bounds.getBottom(), false));
            g.fillRoundedRectangle (bounds, 6.0f);
            g.setColour (juce::Colours::white.withAlpha (enabled ? 0.20f : 0.05f));
            g.drawLine (bounds.getX() + 6.0f, bounds.getY() + 1.0f,
                        bounds.getRight() - 6.0f, bounds.getY() + 1.0f, 1.0f);
            g.setColour (border);
            g.drawRoundedRectangle (bounds, 6.0f, 1.2f);
        }

        void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                               float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                               juce::Slider& slider) override
        {
            const bool enabled = slider.isEnabled();
            auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
            const float diameter = juce::jmin (bounds.getWidth(), bounds.getHeight()) - 6.0f;
            if (diameter <= 8.0f) return;
            auto knob = juce::Rectangle<float> (bounds.getCentreX() - diameter * 0.5f,
                                                bounds.getCentreY() - diameter * 0.5f,
                                                diameter, diameter);
            const float cx = knob.getCentreX(), cy = knob.getCentreY();
            const float r = diameter * 0.5f;
            const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

            // Drop shadow.
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.fillEllipse (knob.translated (0.0f, 3.0f));

            // Value arc around the rim (dark groove + filled portion).
            juce::Path arc;
            arc.addCentredArc (cx, cy, r + 2.5f, r + 2.5f, 0.0f,
                               rotaryStartAngle, rotaryEndAngle, true);
            g.setColour (juce::Colour (0xff0a0a0c));
            g.strokePath (arc, juce::PathStrokeType (3.0f));
            if (sliderPos > 0.001f)
            {
                juce::Path filled;
                filled.addCentredArc (cx, cy, r + 2.5f, r + 2.5f, 0.0f,
                                      rotaryStartAngle, angle, true);
                g.setColour (enabled ? gold : juce::Colour (0xff5a5b61));
                g.strokePath (filled, juce::PathStrokeType (3.0f));
            }

            // Metal body: radial gradient, highlight toward top-left.
            const juce::Colour hi  = enabled ? goldLight : juce::Colour (0xff9a9ba1);
            const juce::Colour mid = enabled ? gold      : juce::Colour (0xff63646a);
            const juce::Colour lo  = enabled ? goldDark  : juce::Colour (0xff2e2e33);
            g.setGradientFill (juce::ColourGradient (hi, cx - r * 0.45f, cy - r * 0.5f,
                                                     lo, cx + r * 0.55f, cy + r * 0.6f, true));
            g.fillEllipse (knob);
            g.setColour (enabled ? goldDark : juce::Colour (0xff1d1d21));
            g.drawEllipse (knob, 1.4f);

            // Inner cap.
            auto cap = knob.reduced (diameter * 0.16f);
            g.setGradientFill (juce::ColourGradient (mid.brighter (0.25f), cap.getCentreX() - cap.getWidth() * 0.3f, cap.getY(),
                                                     mid.darker (0.3f), cap.getCentreX() + cap.getWidth() * 0.3f, cap.getBottom(), true));
            g.fillEllipse (cap);
            g.setColour (juce::Colours::white.withAlpha (enabled ? 0.28f : 0.08f));
            g.drawEllipse (cap, 1.0f);

            // Pointer line from cap edge toward the rim — same grey as the
            // knob when disabled (never a bright gold dot on a dead knob).
            const float px = cx + std::sin (angle) * r * 0.86f;
            const float py = cy - std::cos (angle) * r * 0.86f;
            g.setColour (enabled ? juce::Colour (0xff241a04) : juce::Colour (0xff17171a));
            g.drawLine (cx + std::sin (angle) * r * 0.30f, cy - std::cos (angle) * r * 0.30f,
                        px, py, 3.0f);
            g.setColour (enabled ? juce::Colour (0xff241a04) : juce::Colour (0xff83848a));
            g.fillEllipse (px - 3.0f, py - 3.0f, 6.0f, 6.0f);
        }
    };
    float smoothstep01 (float t)
    {
        t = juce::jlimit (0.0f, 1.0f, t);
        return t * t * (3.0f - 2.0f * t);
    }

    /** One row of the image, box-blurred horizontally (window 151, edges
        clamped) — the plate's low-frequency shading trend for that row,
        with the fine brushed grain removed. Channels are the raw bitmap
        channels (order-agnostic: every channel is treated identically). */
    void blurredRow (const juce::Image::BitmapData& d, int y,
                     std::vector<std::array<float, 3>>& out)
    {
        const int w = d.width, rad = 75, win = 2 * rad + 1;
        out.assign ((size_t) w, { 0.0f, 0.0f, 0.0f });
        auto* row = d.getLinePointer (y);
        auto px = [&] (int x) {
            x = juce::jlimit (0, w - 1, x);
            auto* p = row + x * d.pixelStride;
            return std::array<float, 3> { (float) p[0], (float) p[1], (float) p[2] };
        };
        std::array<float, 3> sum { 0.0f, 0.0f, 0.0f };
        for (int x = -rad; x <= rad; ++x) { auto v = px (x); for (int c = 0; c < 3; ++c) sum[c] += v[c]; }
        for (int x = 0; x < w; ++x)
        {
            for (int c = 0; c < 3; ++c) out[(size_t) x][c] = sum[c] / (float) win;
            auto a = px (x - rad), b = px (x + rad + 1);
            for (int c = 0; c < 3; ++c) sum[c] += b[c] - a[c];
        }
    }

    /** Pure Plate duplicate fix, done once on the loaded art: the approved
        plate render carries its own drawn BRIGHTNESS knob (marked +1.2) in
        the band x 838..1132, y 680..892 (below the driver, above the gold
        frame). Round 1 rebuilt the band by interpolating each row between
        its two edges, which read as a flat rectangular patch — no grain,
        smeared streaks, a straight top edge. Round 2 SYNTHESISES the band
        from the plate's own texture instead:
          - grain: two same-row donors, the clean plate mirrored in from
            the left edge and from the right edge, crossfaded with a
            smoothstep (each mirror is pixel-continuous at its own seam),
            with the deviation-from-trend re-normalised so grain contrast
            stays constant across the crossfade;
          - shading: the row's own low-frequency trend (151px box blur),
            interpolated between the bare plate just outside the band;
          - driver glow: the warm bulge measured on the blurred rows just
            above the band is added back with an exponential falloff, so
            the driver's glow flows into the band instead of stopping on
            a straight line;
          - the top seam is finally softened by blending the first rows
            toward a short vertical average taken across the seam.
        Driver (bottom edge y ~677), gold frame, screws and the caption
        sit outside the synthesised texture's visible seams and are
        pixel-untouched (the band's lowest rows only re-texture the frame
        bar's own top sliver from the frame bar itself). */
    juce::Image makeCleanPlate (const juce::Image& src)
    {
        if (! src.isValid()) return src;
        auto img = src.createCopy();
        const int x0 = 838, x1 = 1132, y0 = 680, y1 = 892;
        const int bw = x1 - x0;
        juce::Image::BitmapData sdata (src, juce::Image::BitmapData::readOnly);
        juce::Image::BitmapData data (img, juce::Image::BitmapData::readWrite);

        // Driver-glow excess along the top boundary: blurred rows just
        // above the band, minus the corner-to-corner baseline.
        std::vector<std::array<float, 3>> brow, topAvg ((size_t) bw, { 0.0f, 0.0f, 0.0f });
        for (int y = y0 - 6; y < y0 - 1; ++y)
        {
            blurredRow (sdata, y, brow);
            for (int i = 0; i < bw; ++i)
                for (int c = 0; c < 3; ++c) topAvg[(size_t) i][c] += brow[(size_t) (x0 + i)][c] * 0.2f;
        }
        std::vector<std::array<float, 3>> excess ((size_t) bw);
        for (int i = 0; i < bw; ++i)
        {
            float u = smoothstep01 ((float) i / (float) (bw - 1));
            for (int c = 0; c < 3; ++c)
                excess[(size_t) i][c] = topAvg[(size_t) i][c]
                    - ((1.0f - u) * topAvg[0][c] + u * topAvg[(size_t) (bw - 1)][c]);
        }

        std::vector<std::array<float, 3>> blur;
        for (int y = y0; y < y1; ++y)
        {
            blurredRow (sdata, y, blur);
            auto* srow = sdata.getLinePointer (y);
            auto* drow = data.getLinePointer (y);
            auto spx = [&] (int x, int c) { return (float) srow[x * sdata.pixelStride + c]; };
            const float rampY = (0.25f + 0.75f * smoothstep01 ((float) (y - y0) / 36.0f))
                              * (0.40f + 0.60f * smoothstep01 ((float) (y1 - 1 - y) / 24.0f));
            const float glowDecay = std::exp (-(float) (y - y0) / 45.0f);
            for (int i = 0; i < bw; ++i)
            {
                const int x = x0 + i;
                const float u = smoothstep01 ((float) i / (float) (bw - 1));
                const int sxL = 2 * x0 - 1 - x;   // mirror about the left edge
                const int sxR = 2 * x1 - 1 - x;   // mirror about the right edge
                const float gain = 1.0f / std::sqrt ((1.0f - u) * (1.0f - u) + u * u);
                auto* p = drow + x * data.pixelStride;
                for (int c = 0; c < 3; ++c)
                {
                    float blend  = (1.0f - u) * spx (sxL, c) + u * spx (sxR, c);
                    float btrend = (1.0f - u) * blur[(size_t) sxL][c] + u * blur[(size_t) sxR][c];
                    float trend  = (1.0f - u) * blur[(size_t) (x0 - 8)][c] + u * blur[(size_t) (x1 + 8)][c];
                    float v = trend + excess[(size_t) i][c] * glowDecay
                            + gain * rampY * (blend - btrend);
                    p[c] = (juce::uint8) juce::jlimit (0.0f, 255.0f, v);
                }
            }
        }

        // Seam softening: blend the first 17 band rows toward a 7-tap
        // vertical average of the combined image (original above the
        // seam, synthesised below), weight fading with depth.
        {
            const int rows = 17, rad = 3;
            std::vector<std::vector<std::array<float, 3>>> snap;
            for (int y = y0 - rad; y < y0 + rows + rad; ++y)
            {
                std::vector<std::array<float, 3>> r ((size_t) bw);
                auto* rowp = data.getLinePointer (y);
                for (int i = 0; i < bw; ++i)
                {
                    auto* p = rowp + (x0 + i) * data.pixelStride;
                    r[(size_t) i] = { (float) p[0], (float) p[1], (float) p[2] };
                }
                snap.push_back (std::move (r));
            }
            for (int i = 0; i < rows; ++i)
            {
                const float wgt = 0.75f * (1.0f - (float) i / (float) rows);
                auto* drow = data.getLinePointer (y0 + i);
                for (int x = 0; x < bw; ++x)
                {
                    auto* p = drow + (x0 + x) * data.pixelStride;
                    for (int c = 0; c < 3; ++c)
                    {
                        float avg = 0.0f;
                        for (int k = -rad; k <= rad; ++k) avg += snap[(size_t) (i + k + rad)][(size_t) x][c];
                        avg /= (float) (2 * rad + 1);
                        p[c] = (juce::uint8) juce::jlimit (0.0f, 255.0f,
                            (1.0f - wgt) * (float) p[c] + wgt * avg);
                    }
                }
            }
        }
        return img;
    }

    /** Concert Hall seating fix, done once on the loaded art: in the
        approved render the room picture starts at x 340 but the SPEAKER
        label (x 301..478, y 788..822) straddles that edge, half of it
        sitting on the render's dark side panel. The old seating started
        the crop at x 262 to keep the label whole, which dragged a ~7%
        dark slate band into the stage. Round 2 erases the baked label
        (same dual-mirror texture synthesis as the plate band, feathered
        top/bottom — the label sits over dark stage steps, and the fresh
        label is drawn over most of the patch anyway), then redraws
        SPEAKER in the same cream bold style, same baseline, shifted
        right so it sits fully inside the room (x 352..). The editor then
        crops the room at its true edge (x 340) full-bleed like the other
        rooms. Everything else in the render is pixel-untouched. */
    juce::Image makeConcertHallArt (const juce::Image& src)
    {
        if (! src.isValid()) return src;
        auto img = src.createCopy();
        const int ex0 = 295, ex1 = 478, ey0 = 780, ey1 = 830;
        {
            juce::Image::BitmapData sdata (src, juce::Image::BitmapData::readOnly);
            juce::Image::BitmapData data (img, juce::Image::BitmapData::readWrite);
            for (int y = ey0; y < ey1; ++y)
            {
                auto* srow = sdata.getLinePointer (y);
                auto* drow = data.getLinePointer (y);
                float feather = 1.0f;
                if (y < ey0 + 6)      feather = (float) (y - ey0 + 1) / 7.0f;
                else if (y > ey1 - 7) feather = (float) (ey1 - y) / 7.0f;
                for (int x = ex0; x < ex1; ++x)
                {
                    const float u = smoothstep01 ((float) (x - ex0) / (float) (ex1 - ex0 - 1));
                    const int sxL = 2 * ex0 - 1 - x;
                    const int sxR = 2 * ex1 - 1 - x;
                    auto* sp = srow + x * sdata.pixelStride;
                    auto* p = drow + x * data.pixelStride;
                    for (int c = 0; c < 3; ++c)
                    {
                        float fill = (1.0f - u) * (float) srow[sxL * sdata.pixelStride + c]
                                   + u * (float) srow[sxR * sdata.pixelStride + c];
                        p[c] = (juce::uint8) juce::jlimit (0.0f, 255.0f,
                            feather * fill + (1.0f - feather) * (float) sp[c]);
                    }
                }
            }
        }
        // Redrawn SPEAKER label: cream bold, soft dark shadow, original
        // baseline, fully inside the room picture.
        juce::Graphics g (img);
        g.setFont (juce::Font (40.0f, juce::Font::bold));
        g.setColour (juce::Colours::black.withAlpha (0.50f));
        g.drawText ("SPEAKER", 354, 786, 210, 44, juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xffe5cc96));
        g.drawText ("SPEAKER", 352, 784, 210, 44, juce::Justification::centredLeft);
        return img;
    }

    NuVerbLookAndFeel& nuverbLnf()
    {
        static NuVerbLookAndFeel lnf;
        return lnf;
    }

    void styleKnob (juce::Slider& s)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
        s.setColour (juce::Slider::textBoxTextColourId, ink);
        s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s.setLookAndFeel (&nuverbLnf());
    }
    void styleLabel (juce::Label& l)
    {
        l.setColour (juce::Label::textColourId, gold);
        l.setFont (juce::Font (11.0f, juce::Font::bold));
        l.setJustificationType (juce::Justification::centred);
    }
    void styleStripButton (juce::TextButton& b, bool isMode)
    {
        b.setClickingTogglesState (true);
        b.setRadioGroupId (isMode ? 1001 : 1002);
        b.setColour (juce::TextButton::buttonColourId, panel);
        b.setColour (juce::TextButton::buttonOnColourId, gold);
        b.setColour (juce::TextButton::textColourOffId, ink);
        b.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        b.setLookAndFeel (&nuverbLnf());
    }
}

//==============================================================================
NuVerbEditor::NuVerbEditor (NuVerbProcessor& p) : AudioProcessorEditor (&p), processor (p)
{
    setSize (940, 580);

    // Approved Dec 9 polished 3D face art, embedded via BinaryData. Each
    // image is a full-face render (1984x1280); the editor seats the render's
    // stage region (the 3D room / the plate) — see drawStageArt().
    faceArt[ReverbEngine::SmallRoom]   = juce::ImageCache::getFromMemory (BinaryData::face_small_room_png,        BinaryData::face_small_room_pngSize);
    faceArt[ReverbEngine::EchoRoom]    = juce::ImageCache::getFromMemory (BinaryData::face_echo_room_live_png,    BinaryData::face_echo_room_live_pngSize);
    faceArt[ReverbEngine::PurePlate]   = juce::ImageCache::getFromMemory (BinaryData::face_pure_plate_png,        BinaryData::face_pure_plate_pngSize);
    faceArt[ReverbEngine::Hall]        = juce::ImageCache::getFromMemory (BinaryData::face_hall_png,              BinaryData::face_hall_pngSize);
    faceArt[ReverbEngine::Church]      = juce::ImageCache::getFromMemory (BinaryData::face_church_png,            BinaryData::face_church_pngSize);
    faceArt[ReverbEngine::ConcertHall] = juce::ImageCache::getFromMemory (BinaryData::face_concert_hall_png,      BinaryData::face_concert_hall_pngSize);
    echoBypassArt = juce::ImageCache::getFromMemory (BinaryData::face_echo_room_bypassed_png, BinaryData::face_echo_room_bypassed_pngSize);
    faceArt[ReverbEngine::PurePlate] = makeCleanPlate (faceArt[ReverbEngine::PurePlate]);
    faceArt[ReverbEngine::ConcertHall] = makeConcertHallArt (faceArt[ReverbEngine::ConcertHall]);

    static const char* modeNames[6] = { "SMALL ROOM", "ECHO ROOM", "PURE PLATE", "HALL", "CHURCH", "CONCERT HALL" };
    for (int i = 0; i < 6; ++i)
    {
        modeButtons[i].setButtonText (modeNames[i]);
        styleStripButton (modeButtons[i], true);
        modeButtons[i].onClick = [this, i] { if (modeButtons[i].getToggleState()) { setChoiceParam ("mode", i); applyModeDefaults (i); } };
        addAndMakeVisible (modeButtons[i]);
    }
    static const char* sizeNames[3] = { "SMALL", "MEDIUM", "LARGE" };
    for (int i = 0; i < 3; ++i)
    {
        sizeButtons[i].setButtonText (sizeNames[i]);
        styleStripButton (sizeButtons[i], false);
        sizeButtons[i].onClick = [this, i] { if (sizeButtons[i].getToggleState()) setChoiceParam ("size", i); };
        addAndMakeVisible (sizeButtons[i]);
    }

    bypassButton.setComponentID ("bypass");
    bypassButton.setClickingTogglesState (true);
    bypassButton.setColour (juce::TextButton::buttonColourId, gold);
    bypassButton.setColour (juce::TextButton::buttonOnColourId, bypassRed);
    bypassButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff241a04));
    bypassButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    bypassButton.setLookAndFeel (&nuverbLnf());
    addAndMakeVisible (bypassButton);
    bypassAtt = std::make_unique<ButtonAttachment> (processor.parameters, "bypass", bypassButton);

    speakerBox.addItemList ({ "Grand Cabinet", "Focus Box", "Heritage Hi-Fi" }, 1);
    micBox.addItemList ({ "Warm Amber", "Clear Crystal", "Dark Velvet" }, 1);
    for (auto* box : { &speakerBox, &micBox })
    {
        box->setColour (juce::ComboBox::backgroundColourId, panel);
        box->setColour (juce::ComboBox::textColourId, ink);
        box->setColour (juce::ComboBox::outlineColourId, gold);
        box->setColour (juce::ComboBox::arrowColourId, gold);
        addAndMakeVisible (*box);
    }
    speakerAtt = std::make_unique<ComboAttachment> (processor.parameters, "speaker", speakerBox);
    micAtt     = std::make_unique<ComboAttachment> (processor.parameters, "mic", micBox);
    styleLabel (speakerLabel); styleLabel (micLabel); styleLabel (sizeLabel);
    addAndMakeVisible (speakerLabel); addAndMakeVisible (micLabel); addAndMakeVisible (sizeLabel);

    styleKnob (distanceSlider); styleKnob (decaySlider); styleKnob (mixSlider); styleKnob (brightnessSlider);
    distanceAtt   = std::make_unique<SliderAttachment> (processor.parameters, "distance", distanceSlider);
    decayAtt      = std::make_unique<SliderAttachment> (processor.parameters, "decay", decaySlider);
    mixAtt        = std::make_unique<SliderAttachment> (processor.parameters, "mix", mixSlider);
    brightnessAtt = std::make_unique<SliderAttachment> (processor.parameters, "brightness", brightnessSlider);
    for (auto* s : { &distanceSlider, &decaySlider, &mixSlider, &brightnessSlider }) addAndMakeVisible (*s);
    styleLabel (distanceLabel); styleLabel (decayLabel); styleLabel (mixLabel); styleLabel (brightnessLabel);
    addAndMakeVisible (distanceLabel); addAndMakeVisible (decayLabel);
    addAndMakeVisible (mixLabel); addAndMakeVisible (brightnessLabel);

    startTimerHz (12);
    timerCallback();
}

void NuVerbEditor::setChoiceParam (const juce::String& id, int index)
{
    if (auto* param = processor.parameters.getParameter (id))
    {
        auto range = param->getNormalisableRange();
        float norm = range.convertTo0to1 ((float) index);
        param->setValueNotifyingHost (norm);
    }
}

void NuVerbEditor::applyModeDefaults (int mode)
{
    // The room chooses its speaker; the singer keeps his mic (mic untouched).
    setChoiceParam ("speaker", NuVerbProcessor::defaultSpeakerForMode (mode));
    if (auto* param = processor.parameters.getParameter ("distance"))
        param->setValueNotifyingHost (param->getNormalisableRange().convertTo0to1 (
            NuVerbProcessor::defaultDistanceForMode (mode)));
}

void NuVerbEditor::applyBypassColours (bool bypass)
{
    // Bypass greys EVERYTHING except the BYPASS pill itself (the one live,
    // bright red-orange element), matching the approved BYPASSED face:
    // selected pills to dark grey (no olive-gold tint), headings, knob
    // labels and dropdown borders to grey. Knob bodies grey via the
    // LookAndFeel's disabled palette.
    for (int i = 0; i < 6; ++i)
    {
        modeButtons[i].setColour (juce::TextButton::buttonOnColourId, bypass ? greyBtn : gold);
        modeButtons[i].setColour (juce::TextButton::textColourOnId, bypass ? greyMid : juce::Colours::black);
    }
    for (int i = 0; i < 3; ++i)
    {
        sizeButtons[i].setColour (juce::TextButton::buttonOnColourId, bypass ? greyBtn : gold);
        sizeButtons[i].setColour (juce::TextButton::textColourOnId, bypass ? greyMid : juce::Colours::black);
    }
    const juce::Colour headCol = bypass ? greyMid : gold;
    sizeLabel.setColour (juce::Label::textColourId, headCol);
    speakerLabel.setColour (juce::Label::textColourId, headCol);
    micLabel.setColour (juce::Label::textColourId, headCol);
    distanceLabel.setColour (juce::Label::textColourId, headCol);
    decayLabel.setColour (juce::Label::textColourId, headCol);
    mixLabel.setColour (juce::Label::textColourId, headCol);
    brightnessLabel.setColour (juce::Label::textColourId, headCol);
    for (auto* box : { &speakerBox, &micBox })
    {
        box->setColour (juce::ComboBox::outlineColourId, bypass ? juce::Colour (0xff55565c) : gold);
        box->setColour (juce::ComboBox::arrowColourId, bypass ? greyMid : gold);
        box->setColour (juce::ComboBox::textColourId, bypass ? greyMid : ink);
    }
    for (auto* s : { &distanceSlider, &decaySlider, &mixSlider, &brightnessSlider })
        s->setColour (juce::Slider::textBoxTextColourId, bypass ? greyMid : ink);
}

void NuVerbEditor::timerCallback()
{
    int mode = (int) *processor.modeParam;
    bool bypass = processor.isBypassed();
    if (mode != lastModeSeen)
    {
        lastModeSeen = mode;
        for (int i = 0; i < 6; ++i) modeButtons[i].setToggleState (i == mode, juce::dontSendNotification);
        int size = (int) *processor.sizeParam;
        for (int i = 0; i < 3; ++i) sizeButtons[i].setToggleState (i == size, juce::dontSendNotification);
        bool isPlate = (mode == ReverbEngine::PurePlate);
        distanceSlider.setVisible (! isPlate);
        distanceLabel.setVisible (! isPlate);
        speakerBox.setVisible (! isPlate);
        micBox.setVisible (! isPlate);
        speakerLabel.setVisible (! isPlate);
        micLabel.setVisible (! isPlate);
        brightnessSlider.setEnabled (isPlate && ! bypass);
        brightnessLabel.setEnabled (isPlate);
        resized(); // plate mode re-lays the knob row centred (no DISTANCE hole)
        repaint();
    }
    int size = (int) *processor.sizeParam;
    if (size != lastSizeSeen)
    {
        lastSizeSeen = size;
        for (int i = 0; i < 3; ++i) sizeButtons[i].setToggleState (i == size, juce::dontSendNotification);
        repaint(); // plate scale / room scale follow the size switch
    }
    float dist = *processor.distanceParam;
    if (std::abs (dist - lastDistanceSeen) > 0.01f)
    {
        lastDistanceSeen = dist;
        repaint (stageBounds); // distance readout chip on the stage
    }
    if (bypass != lastBypassSeen)
    {
        lastBypassSeen = bypass;
        // Keep the pill's own toggle in step with the parameter even when
        // the value arrived without an APVTS notification (host restore /
        // snapshot), so the pill lights red-orange in bypass like the
        // approved BYPASSED face instead of staying gold.
        bypassButton.setToggleState (bypass, juce::dontSendNotification);
        for (int i = 0; i < 6; ++i) modeButtons[i].setEnabled (! bypass);
        for (int i = 0; i < 3; ++i) sizeButtons[i].setEnabled (! bypass);
        speakerBox.setEnabled (! bypass); micBox.setEnabled (! bypass);
        distanceSlider.setEnabled (! bypass); decaySlider.setEnabled (! bypass);
        mixSlider.setEnabled (! bypass); brightnessSlider.setEnabled (! bypass && lastModeSeen == ReverbEngine::PurePlate);
        applyBypassColours (bypass);
        repaint();
    }
}

//==============================================================================
void NuVerbEditor::resized()
{
    auto area = getLocalBounds().reduced (14);
    auto header = area.removeFromTop (44);
    bypassButton.setBounds (header.removeFromRight (110).reduced (2, 6));
    auto strip = area.removeFromTop (34);
    int mw = strip.getWidth() / 6;
    for (int i = 0; i < 6; ++i) modeButtons[i].setBounds (strip.removeFromLeft (mw).reduced (2));
    area.removeFromTop (8);
    auto controls = area.removeFromBottom (132);
    area.removeFromBottom (10);

    // Selector column on the right of the stage, mirroring the approved
    // faces' right panel (MICROPHONE / SPEAKER TYPE / SIZE stack).
    auto col = area.removeFromRight (250);
    stageBounds = area.reduced (0, 0);
    stageBounds.removeFromRight (10);

    sizeLabel.setBounds (col.removeFromTop (14));
    auto sizeRow = col.removeFromTop (24);
    int sw = sizeRow.getWidth() / 3;
    for (int i = 0; i < 3; ++i) sizeButtons[i].setBounds (sizeRow.removeFromLeft (sw).reduced (2, 1));
    col.removeFromTop (8);
    speakerLabel.setBounds (col.removeFromTop (14));
    speakerBox.setBounds (col.removeFromTop (24).reduced (2, 0));
    col.removeFromTop (8);
    micLabel.setBounds (col.removeFromTop (14));
    micBox.setBounds (col.removeFromTop (24).reduced (2, 0));

    // Knob row. Room modes: DISTANCE / DECAY / MIX / BRIGHTNESS in four
    // columns. Pure Plate: DISTANCE is hidden, so DECAY / MIX / BRIGHTNESS
    // re-lay into three centred columns — no empty DISTANCE hole.
    auto knobArea = controls;
    const bool isPlate = ((int) *processor.modeParam == ReverbEngine::PurePlate);
    if (isPlate)
    {
        int kw = knobArea.getWidth() / 3;
        auto placeKnob = [&] (juce::Slider& s, juce::Label& l) {
            auto c = knobArea.removeFromLeft (kw);
            l.setBounds (c.removeFromTop (16));
            s.setBounds (c.reduced (10, 0));
        };
        placeKnob (decaySlider, decayLabel);
        placeKnob (mixSlider, mixLabel);
        placeKnob (brightnessSlider, brightnessLabel);
    }
    else
    {
        int kw = knobArea.getWidth() / 4;
        auto placeKnob = [&] (juce::Slider& s, juce::Label& l) {
            auto c = knobArea.removeFromLeft (kw);
            l.setBounds (c.removeFromTop (16));
            s.setBounds (c.reduced (10, 0));
        };
        placeKnob (distanceSlider, distanceLabel);
        placeKnob (decaySlider, decayLabel);
        placeKnob (mixSlider, mixLabel);
        placeKnob (brightnessSlider, brightnessLabel);
    }
}

//==============================================================================
void NuVerbEditor::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds();

    // Brushed black panel: near-black base with fine horizontal brushing
    // and a soft vertical falloff — not a flat fill.
    g.fillAll (juce::Colour (0xff101114));
    for (int y = 0; y < bounds.getHeight(); y += 2)
    {
        float n = std::fmod (std::abs (std::sin ((double) y * 12.9898) * 43758.5453), 1.0);
        g.setColour (juce::Colours::white.withAlpha (0.012f + 0.020f * (float) n));
        g.drawHorizontalLine (y, 0.0f, (float) bounds.getWidth());
    }
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.30f), 0.0f, 0.0f,
                                             juce::Colours::transparentBlack, 0.0f, 130.0f, false));
    g.fillRect (bounds);
    g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, 0.0f, (float) bounds.getHeight() - 130.0f,
                                             juce::Colours::black.withAlpha (0.30f), 0.0f, (float) bounds.getHeight(), false));
    g.fillRect (bounds);

    // Gold framing: double outer frame + header / knob-row rules.
    g.setColour (gold.withAlpha (0.85f));
    g.drawRoundedRectangle (bounds.reduced (4).toFloat(), 10.0f, 1.6f);
    g.setColour (gold.withAlpha (0.35f));
    g.drawRoundedRectangle (bounds.reduced (8).toFloat(), 8.0f, 1.0f);
    g.setColour (gold.withAlpha (0.45f));
    g.drawLine (14.0f, 96.0f, (float) bounds.getWidth() - 14.0f, 96.0f, 1.0f);
    g.drawLine (14.0f, (float) bounds.getHeight() - 151.0f, (float) bounds.getWidth() - 14.0f,
                (float) bounds.getHeight() - 151.0f, 1.0f);

    const bool bypass = processor.isBypassed();

    // BYPASS glow halo (the pill itself is a component, painted above this).
    if (bypass)
    {
        auto bb = bypassButton.getBounds().toFloat();
        for (int i = 5; i >= 1; --i)
        {
            g.setColour (bypassRed.withAlpha (0.05f));
            g.fillRoundedRectangle (bb.expanded ((float) i * 3.0f), 10.0f);
        }
    }

    // NUVERB serif wordmark, centred in the header, gold waveform lines
    // either side — the approved header treatment.
    g.setColour (bypass ? greyMid : goldLight);
    g.setFont (juce::Font (juce::Font::getDefaultSerifFontName(), 33.0f, juce::Font::plain));
    g.drawText ("N U V E R B", 240, 10, 460, 36, juce::Justification::centred);
    g.setColour (bypass ? greyMid : gold);
    g.setFont (juce::Font (11.0f));
    g.drawText ("by Nu Legacy", 240, 44, 460, 14, juce::Justification::centred);
    auto drawWave = [&] (float x0, float x1, float midY) {
        juce::Path wave;
        const int peaks = 3;
        wave.startNewSubPath (x0, midY);
        wave.lineTo (x0 + (x1 - x0) * 0.30f, midY);
        for (int i = 0; i < peaks; ++i)
        {
            float px = x0 + (x1 - x0) * (0.34f + 0.11f * (float) i);
            wave.lineTo (px, midY - 9.0f);
            wave.lineTo (px + (x1 - x0) * 0.03f, midY + 9.0f);
            wave.lineTo (px + (x1 - x0) * 0.06f, midY);
        }
        wave.lineTo (x1, midY);
        g.setColour ((bypass ? greyMid : gold).withAlpha (0.75f));
        g.strokePath (wave, juce::PathStrokeType (1.2f));
    };
    drawWave (56.0f, 226.0f, 27.0f);
    drawWave (714.0f, 800.0f, 27.0f);

    drawStageArt (g);
    drawPanelSign (g);
}

//==============================================================================
// Approved face art. The renders are full-face 1984x1280 images; the stage
// region (the 3D room picture, or the plate and its gold frame) sits at a
// fixed place in every render, so each mode's art is seated by cropping
// that region and scaling it into the stage. Room region: x 340..1612,
// y 298..944. Plate region (frame incl. caption): x 298..1672, y 282..950.
const juce::Image& NuVerbEditor::artForMode (int mode, bool bypass)
{
    if (bypass && mode == ReverbEngine::EchoRoom && echoBypassArt.isValid())
        return echoBypassArt; // the approved BYPASSED render itself

    if (bypass)
    {
        // Same treatment as the approved bypassed face for every other mode:
        // darkened + desaturated, gold glow gone (built once, then cached).
        if (! darkReady[mode])
        {
            darkArt[mode] = makeDarkVersion (faceArt[mode]);
            darkReady[mode] = true;
        }
        return darkArt[mode];
    }
    return faceArt[mode];
}

juce::Image NuVerbEditor::makeDarkVersion (const juce::Image& src)
{
    if (! src.isValid()) return src;
    auto img = src.createCopy();
    juce::Image::BitmapData data (img, juce::Image::BitmapData::readWrite);
    for (int y = 0; y < data.height; ++y)
    {
        auto* px = data.getLinePointer (y);
        for (int x = 0; x < data.width; ++x)
        {
            auto* p = px + x * data.pixelStride;
            float r = p[2], gg = p[1], b = p[0]; // BGRA in memory
            float lum = 0.299f * r + 0.587f * gg + 0.114f * b;
            float nr = (lum * 0.78f + r  * 0.22f) * 0.42f;
            float ng = (lum * 0.78f + gg * 0.22f) * 0.42f;
            float nb = (lum * 0.78f + b  * 0.22f) * 0.42f;
            p[2] = (juce::uint8) juce::jlimit (0.0f, 255.0f, nr);
            p[1] = (juce::uint8) juce::jlimit (0.0f, 255.0f, ng);
            p[0] = (juce::uint8) juce::jlimit (0.0f, 255.0f, nb);
        }
    }
    return img;
}

// ON AIR / OFF AIR sign — panel-mounted in the right selector column (gold
// frame, screws, red glow when live), never pasted over the room picture
// or the plate. Echo Room keeps its native baked-in sign, so no panel
// sign is drawn there.
void NuVerbEditor::drawPanelSign (juce::Graphics& g)
{
    const int mode = (int) *processor.modeParam;
    if (mode == ReverbEngine::EchoRoom || stageBounds.isEmpty()) return;
    const bool bypass = processor.isBypassed();

    auto rect = juce::Rectangle<float> ((float) stageBounds.getRight() + 51.0f,
                                        (float) stageBounds.getY() + 148.0f, 168.0f, 38.0f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (rect.translated (0.0f, 2.0f), 5.0f);
    g.setColour (bypass ? juce::Colour (0xff1b1b1f) : juce::Colour (0xff201114));
    g.fillRoundedRectangle (rect, 5.0f);
    if (! bypass)
    {
        g.setColour (juce::Colour (0xffff5a4e).withAlpha (0.16f));
        g.fillRoundedRectangle (rect.expanded (3.0f), 7.0f);
        g.setColour (juce::Colour (0xffff5a4e).withAlpha (0.30f));
        g.setFont (juce::Font (16.0f, juce::Font::bold));
        g.drawText ("ON AIR", rect.expanded (1.0f), juce::Justification::centred);
    }
    g.setColour (bypass ? juce::Colour (0xff55565c) : gold);
    g.drawRoundedRectangle (rect, 5.0f, 1.4f);
    g.setColour (bypass ? juce::Colour (0xff77787e) : juce::Colour (0xffff5a4e));
    g.setFont (juce::Font (15.0f, juce::Font::bold));
    g.drawText (bypass ? "OFF AIR" : "ON AIR", rect, juce::Justification::centred);
    // Mounting screws.
    g.setColour (bypass ? juce::Colour (0xff55565c) : gold);
    for (auto sx : { rect.getX() + 7.0f, rect.getRight() - 7.0f })
    {
        g.fillEllipse (sx - 2.0f, rect.getCentreY() - 2.0f, 4.0f, 4.0f);
    }
}

void NuVerbEditor::drawStageArt (juce::Graphics& g)
{
    auto stage = stageBounds.toFloat();
    const int mode = (int) *processor.modeParam;
    const int size = (int) *processor.sizeParam;
    const bool bypass = processor.isBypassed();
    const bool isPlate = (mode == ReverbEngine::PurePlate);

    // Stage bed: brushed panel tone (visible as the plate's surround).
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1d1e23), stage.getX(), stage.getY(),
                                             juce::Colour (0xff0c0d10), stage.getX(), stage.getBottom(), false));
    g.fillRoundedRectangle (stage, 8.0f);

    const auto& img = artForMode (mode, bypass);
    if (img.isValid())
    {
        juce::Path clipPath;
        clipPath.addRoundedRectangle (stage, 8.0f);
        g.saveState();
        g.reduceClipRegion (clipPath);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

        if (isPlate)
        {
            // Plate: contain-fit so the whole gold frame + caption stay in
            // view; the SIZE switch scales the plate on its panel bed.
            const juce::Rectangle<int> crop (298, 282, 1374, 668);
            const float factor = (size == 0 ? 0.74f : size == 1 ? 0.88f : 1.0f);
            float fit = juce::jmin (stage.getWidth() / (float) crop.getWidth(),
                                    stage.getHeight() / (float) crop.getHeight());
            float dw = crop.getWidth() * fit * factor;
            float dh = crop.getHeight() * fit * factor;
            auto dest = juce::Rectangle<float> (stage.getCentreX() - dw * 0.5f,
                                                stage.getCentreY() - dh * 0.5f, dw, dh);
            g.drawImage (img, juce::roundToInt (dest.getX()), juce::roundToInt (dest.getY()),
                         juce::roundToInt (dest.getWidth()), juce::roundToInt (dest.getHeight()),
                         crop.getX(), crop.getY(), crop.getWidth(), crop.getHeight());

        }
        else
        {
            // Rooms: FULL-BLEED cover fit — the art fills the stage width
            // and height (top/bottom of the room region cropped), so no
            // dark side bands show. The crop is anchored to the LEFT edge
            // of the room region (x 340) so the speaker and its SPEAKER
            // label at the left wall are never clipped; the SIZE switch
            // zooms the crop window instead of shrinking the picture.
            const float zoom = (size == 0 ? 1.0f : size == 1 ? 1.02f : 1.04f);
            const float stageAspect = stage.getWidth() / stage.getHeight();
            const bool isConcert = (mode == ReverbEngine::ConcertHall);
            float cropX = 340.0f;
            const float baseW = 1272.0f;
            float cropW = baseW / zoom;
            float cropH = cropW / stageAspect;
            float cropY = 298.0f;
            if (isConcert)
            {
                // Concert Hall fills the frame FULL-BLEED from the room's
                // true left edge (x 340 — its SPEAKER label was redrawn
                // fully inside the room by makeConcertHallArt, so no dark
                // side panel is needed in the crop). The room region is
                // 1272x646 (aspect 1.97) vs the stage's ~2.01, so instead
                // of widening into the side panels it trims a few pixels
                // of ceiling/floor: the window is centred low enough that
                // neither the CONCERT HALL title (top y 334) nor the
                // DISTANCE caption (bottom y 928) is clipped.
                if (cropH > 646.0f)
                {
                    cropH = 646.0f;
                    cropW = cropH * stageAspect;
                }
                else
                {
                    cropY = 298.0f + (646.0f - cropH) * 0.55f;
                }
            }
            // Keep the FULL height of the room region (y 298..944) so no
            // baked text is clipped at top or bottom: if the aspect crop
            // would cut height, widen the window instead, spilling a few
            // pixels into the render's dark side panels at the edges.
            else if (cropH < 646.0f)
            {
                float w2 = 646.0f * stageAspect;
                cropX -= (w2 - cropW) * 0.5f;
                cropW = w2;
                cropH = 646.0f;
            }
            else if (cropH > 646.0f)
            {
                cropH = 646.0f;
                cropW = cropH * stageAspect;
            }
            g.drawImage (img, juce::roundToInt (stage.getX()), juce::roundToInt (stage.getY()),
                         juce::roundToInt (stage.getWidth()), juce::roundToInt (stage.getHeight()),
                         juce::roundToInt (cropX), juce::roundToInt (cropY),
                         juce::roundToInt (cropW), juce::roundToInt (cropH));

            // Live distance readout chip (rooms only), as on the approved faces.
            auto chip = juce::Rectangle<float> (stage.getRight() - 78.0f, stage.getY() + 8.0f, 68.0f, 20.0f);
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.fillRoundedRectangle (chip, 5.0f);
            g.setColour (bypass ? juce::Colour (0xff77787e) : gold);
            g.drawRoundedRectangle (chip, 5.0f, 1.0f);
            g.setFont (juce::Font (12.5f, juce::Font::bold));
            g.drawText (juce::String (*processor.distanceParam, 0) + " FT", chip, juce::Justification::centred);
        }
        g.restoreState();
    }

    // Gold stage framing (double rule, brighter when live).
    g.setColour (bypass ? panelEdge : gold.withAlpha (0.85f));
    g.drawRoundedRectangle (stage, 8.0f, 1.6f);
    g.setColour (bypass ? panelEdge.withAlpha (0.6f) : gold.withAlpha (0.35f));
    g.drawRoundedRectangle (stage.expanded (3.0f), 10.0f, 1.0f);
}
