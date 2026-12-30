#pragma once
#include "PluginProcessor.h"

struct Neon : juce::LookAndFeel_V4
{
    Neon();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
};

using SliderLink = juce::AudioProcessorValueTreeState::SliderAttachment;
using ButtonLink = juce::AudioProcessorValueTreeState::ButtonAttachment;

struct Canvas : juce::Component, private juce::Timer
{
    explicit Canvas (Processor&);
    ~Canvas() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void timerCallback() override;
    juce::Point<float> node (int) const;
    int nodeAt (juce::Point<float>) const;
    void choose (int);
    void showEffects (bool);
    void presets();
    void file (bool save);

    Processor& proc;
    Neon neon;
    juce::Image background;
    juce::OwnedArray<juce::Slider> knobs;
    juce::OwnedArray<juce::TextButton> buttons;
    juce::OwnedArray<SliderLink> knobLinks;
    juce::OwnedArray<ButtonLink> buttonLinks;
    juce::ComboBox artistBox, typeBox[numBands], slopeBox[numBands], msBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeLink[numBands], slopeLink[numBands], msLink;
    juce::TextButton bandOn[numBands];
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ValueTree other;
    juce::dsp::FFT fft { 11 };
    float spectrum[4096] {}, shown[256] {};
    int selected = 0, scopeChoice = 1;
    bool effects = false;
    juce::Slider* effectKnob[13] {};
    juce::TextButton* effectToggle[6] {};
};

class Editor : public juce::AudioProcessorEditor
{
public:
    explicit Editor (Processor&);
    void resized() override;
private:
    Canvas canvas;
};
