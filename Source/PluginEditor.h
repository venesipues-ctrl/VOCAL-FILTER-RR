#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

// All controls are laid out on a fixed 960 x 720 canvas, which is scaled as a whole
class MainView : public juce::Component
{
public:
    static constexpr int width = 960, height = 720;

    explicit MainView (VocalFilterProcessor&);
    ~MainView() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void updateMeters();

private:
    struct Look : juce::LookAndFeel_V4
    {
        Look();
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float,
                               juce::Slider&) override;
    };

    void drawPanel (juce::Graphics&, juce::Rectangle<int>, const juce::String&);
    void drawMeter (juce::Graphics&, juce::Rectangle<int>, float db);

    VocalFilterProcessor& processor;
    Look look;

    juce::Slider input, output;
    juce::TextButton bypass { "BYPASS" };
    juce::AudioProcessorValueTreeState::SliderAttachment inputAttachment, outputAttachment;
    juce::AudioProcessorValueTreeState::ButtonAttachment bypassAttachment;

    float inputDb = -60.0f, outputDb = -60.0f;
};

class VocalFilterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VocalFilterEditor (VocalFilterProcessor&);
    ~VocalFilterEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    VocalFilterProcessor& processor;
    MainView view;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalFilterEditor)
};
