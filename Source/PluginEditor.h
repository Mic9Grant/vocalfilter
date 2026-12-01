// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — editor (UI)
#pragma once
#include "PluginProcessor.h"

class VfLook : public juce::LookAndFeel_V4
{
public:
    VfLook();
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
    juce::Font getPopupMenuFont() override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    static const juce::Colour cyan, pink, track, panel;
};

class VocalFilterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VocalFilterEditor (VocalFilterProcessor&);
    ~VocalFilterEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void selectModule (int m);
    int selectedModule() const { return selected; }

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    void timerCallback() override;
    void showPresetMenu();
    void refreshModulePanel();
    void setupLabel (juce::Label& l, const juce::String& text, float size = 15.0f, juce::Justification j = juce::Justification::centred);
    void setupKnob (juce::Slider& s, juce::Label& l, const juce::String& name);

    VocalFilterProcessor& proc;
    VfLook look;
    juce::DropShadowEffect shadow;
    juce::Image bg;
    int selected = 0, shownType = -1;

    // header
    juce::TextButton presetBtn, prevBtn { "<" }, nextBtn { ">" }, initBtn { "INIT" };
    juce::ComboBox keyBox, scaleBox, orderBox;
    juce::Label keyLbl, scaleLbl, orderLbl, seedLbl;
    juce::ToggleButton limiterBtn { "Limiter" };
    juce::Slider seedSlider;
    std::unique_ptr<CA> keyAtt, scaleAtt, orderAtt;
    std::unique_ptr<BA> limAtt;
    std::unique_ptr<SA> seedAtt;

    // global knobs
    juce::Slider inKnob, outKnob, mixKnob;
    juce::Label inLbl, outLbl, mixLbl;
    std::unique_ptr<SA> inAtt, outAtt, mixAtt;

    // module list
    juce::ToggleButton power[15];
    juce::TextButton modBtn[15];
    std::unique_ptr<BA> powerAtt[15];

    // module panel
    juce::Label modTitle, modCount, descLbl, infoLbl, typeLbl;
    juce::ComboBox typeBox;
    juce::ToggleButton modOn { "ON" };
    std::unique_ptr<BA> modOnAtt;
    juce::Slider knob[4];
    juce::Label knobLbl[4];
    std::unique_ptr<SA> knobAtt[4];
    juce::TextButton loadIrBtn { "LOAD IR..." }, prevType { "<" }, nextType { ">" };
    std::unique_ptr<juce::FileChooser> chooser;

    // right column
    juce::Label pitchLbl, bpmLbl, irLbl;
    float mIn = 0, mOut = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalFilterEditor)
};
