#include "PluginEditor.h"

namespace
{
    const juce::Colour chassis  { 0xff0a1017 };
    const juce::Colour panel    { 0xff111b26 };
    const juce::Colour edge     { 0xff2a4459 };
    const juce::Colour cyan     { 0xff2fc8f0 };
    const juce::Colour textMain { 0xffe6eef5 };
    const juce::Colour textDim  { 0xff8298ab };

    juce::Font font (float size, bool bold = false)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }
}

MainView::Look::Look()
{
    setColour (juce::Slider::textBoxTextColourId, textMain);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TextButton::buttonColourId, panel);
    setColour (juce::TextButton::buttonOnColourId, cyan);
    setColour (juce::TextButton::textColourOffId, textMain);
    setColour (juce::TextButton::textColourOnId, chassis);
}

void MainView::Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                       float pos, float start, float end, juce::Slider&)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (5.0f);
    const float radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float angle = start + pos * (end - start);

    juce::Path track, value;
    track.addCentredArc (c.x, c.y, radius, radius, 0.0f, start, end, true);
    value.addCentredArc (c.x, c.y, radius, radius, 0.0f, start, angle, true);

    g.setColour (edge);
    g.strokePath (track, juce::PathStrokeType (3.0f));
    g.setColour (cyan);
    g.strokePath (value, juce::PathStrokeType (3.0f));

    const float body = radius - 6.0f;
    g.setGradientFill ({ juce::Colour (0xff3a434d), c.x, c.y - body,
                         juce::Colour (0xff07090c), c.x, c.y + body, false });
    g.fillEllipse (c.x - body, c.y - body, body * 2.0f, body * 2.0f);

    g.setColour (textMain);
    g.drawLine ({ c.getPointOnCircumference (body * 0.45f, angle),
                  c.getPointOnCircumference (body * 0.9f, angle) }, 2.5f);
}

MainView::MainView (VocalFilterProcessor& p)
    : processor (p),
      inputAttachment (p.apvts, ids::inputGain, input),
      outputAttachment (p.apvts, ids::outputGain, output),
      bypassAttachment (p.apvts, ids::bypass, bypass)
{
    setLookAndFeel (&look);

    for (auto* s : { &input, &output })
    {
        s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 18);
        s->setDoubleClickReturnValue (true, 0.0);
        addAndMakeVisible (*s);
    }

    bypass.setClickingTogglesState (true);
    addAndMakeVisible (bypass);
    setSize (width, height);
}

MainView::~MainView()
{
    setLookAndFeel (nullptr);
}

void MainView::resized()
{
    bypass.setBounds (856, 14, 90, 30);
    input.setBounds  (818, 374, 66, 94);
    output.setBounds (884, 374, 66, 94);
}

void MainView::drawPanel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
{
    const auto f = r.toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (f, 6.0f);
    g.setColour (edge);
    g.drawRoundedRectangle (f.reduced (0.5f), 6.0f, 1.0f);

    if (title.isNotEmpty())
    {
        g.setColour (textMain);
        g.setFont (font (17.0f, true));
        g.drawText (title, r.getX() + 14, r.getY() + 8, r.getWidth() - 28, 24,
                    juce::Justification::centredLeft);
    }
}

void MainView::drawMeter (juce::Graphics& g, juce::Rectangle<int> r, float db)
{
    g.setColour (chassis);
    g.fillRect (r);

    // Scale: 0 dB at the top, -30 dB at the bottom
    const int lit = juce::roundToInt (juce::jlimit (0.0f, 1.0f, (db + 30.0f) / 30.0f)
                                      * (float) r.getHeight());

    for (int y = 0; y < lit; y += 6)
    {
        const float level = -30.0f + 30.0f * (float) y / (float) r.getHeight();
        g.setColour (level > -3.0f ? juce::Colour (0xffff5a4d)
                   : level > -12.0f ? juce::Colour (0xffffbe2e) : juce::Colour (0xff39d353));
        g.fillRect (r.getX() + 2, r.getBottom() - y - 4, r.getWidth() - 4, 4);
    }
}

void MainView::paint (juce::Graphics& g)
{
    g.fillAll (chassis);

    g.setColour (textMain);
    g.setFont (font (30.0f, true));
    g.drawText ("VOCAL FILTER R.R.", 18, 8, 500, 42, juce::Justification::centredLeft);

    const juce::Rectangle<int> filter  (8, 64, 800, 416), meters (816, 64, 136, 416),
                               exciter (8, 488, 312, 224), denoiser (328, 488, 480, 224),
                               brand   (816, 488, 136, 224);

    drawPanel (g, filter, "VOCAL FILTER");
    drawPanel (g, meters, {});
    drawPanel (g, exciter, "HARMONIC EXCITER");
    drawPanel (g, denoiser, "DENOISER");
    drawPanel (g, brand, {});

    // Frequency grid (log scale). Curve, analyser and nodes arrive in Phase 2
    const juce::Rectangle<float> graph (56.0f, 108.0f, 730.0f, 332.0f);
    g.setFont (font (13.0f));

    for (const float hz : { 20.0f, 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f,
                            2000.0f, 5000.0f, 10000.0f, 20000.0f })
    {
        const float x = graph.getX() + graph.getWidth() * std::log10 (hz / 20.0f) / 3.0f;
        g.setColour (edge);
        g.drawVerticalLine (juce::roundToInt (x), graph.getY(), graph.getBottom());
        g.setColour (textDim);
        g.drawText (hz < 1000.0f ? juce::String ((int) hz) : juce::String ((int) hz / 1000) + "k",
                    juce::roundToInt (x) - 20, 444, 40, 18, juce::Justification::centred);
    }

    for (int db = -12; db <= 12; db += 6)
    {
        const float y = graph.getCentreY() - (float) db / 12.0f * graph.getHeight() * 0.5f;
        g.setColour (edge);
        g.drawHorizontalLine (juce::roundToInt (y), graph.getX(), graph.getRight());
        g.setColour (textDim);
        g.drawText ((db > 0 ? "+" : "") + juce::String (db) + " dB",
                    10, juce::roundToInt (y) - 9, 42, 18, juce::Justification::centredRight);
    }

    g.setColour (textDim);
    g.setFont (font (15.0f));
    g.drawText ("Filter not yet available (Phase 2)", graph.toNearestInt(),
                juce::Justification::centred);
    g.drawText ("Not yet available (Phase 3)", exciter, juce::Justification::centred);
    g.drawText ("Not yet available (Phase 4)", denoiser, juce::Justification::centred);

    g.setColour (textMain);
    g.setFont (font (14.0f, true));
    g.drawText ("Input",  818, 72, 66, 20, juce::Justification::centred);
    g.drawText ("Output", 884, 72, 66, 20, juce::Justification::centred);
    drawMeter (g, { 840, 98, 22, 264 }, inputDb);
    drawMeter (g, { 906, 98, 22, 264 }, outputDb);

    g.setFont (font (20.0f, true));
    g.drawFittedText ("VOCAL\nFILTER\nR.R.", brand.withTrimmedBottom (50),
                      juce::Justification::centred, 3);
    g.setColour (textDim);
    g.setFont (font (13.0f));
    g.drawFittedText ("Professional\nVocal Processing", brand.withTrimmedTop (160).withHeight (40),
                      juce::Justification::centred, 2);
}

void MainView::updateMeters()
{
    const float newIn  = juce::Decibels::gainToDecibels (processor.inputPeak.exchange (0.0f), -60.0f);
    const float newOut = juce::Decibels::gainToDecibels (processor.outputPeak.exchange (0.0f), -60.0f);

    // Instant rise, smooth fall
    inputDb  = juce::jmax (newIn,  inputDb  - 1.5f);
    outputDb = juce::jmax (newOut, outputDb - 1.5f);

    repaint (840, 98, 90, 264);
}

VocalFilterEditor::VocalFilterEditor (VocalFilterProcessor& p)
    : AudioProcessorEditor (p), processor (p), view (p)
{
    // Read before setting limits, because that can already trigger resized()
    const int savedWidth = processor.uiWidth.load();

    addAndMakeVisible (view);
    setResizable (true, true);
    setResizeLimits (720, 540, 1600, 1200);
    getConstrainer()->setFixedAspectRatio (4.0 / 3.0);
    setSize (savedWidth, savedWidth * 3 / 4);

    processor.uiSizeRestored = false;
    startTimerHz (30);
}

VocalFilterEditor::~VocalFilterEditor()
{
    stopTimer();
}

void VocalFilterEditor::paint (juce::Graphics& g)
{
    g.fillAll (chassis);
}

void VocalFilterEditor::resized()
{
    // Uniform scale, centred, so nothing is clipped even if the host forces another shape
    const float scale = juce::jmin ((float) getWidth()  / (float) MainView::width,
                                    (float) getHeight() / (float) MainView::height);

    view.setTransform (juce::AffineTransform::scale (scale).translated (
        ((float) getWidth()  - scale * (float) MainView::width)  * 0.5f,
        ((float) getHeight() - scale * (float) MainView::height) * 0.5f));

    processor.uiWidth = getWidth();
}

void VocalFilterEditor::timerCallback()
{
    if (processor.uiSizeRestored.exchange (false))
    {
        const int w = processor.uiWidth.load();
        setSize (w, w * 3 / 4);
    }

    view.updateMeters();
}
