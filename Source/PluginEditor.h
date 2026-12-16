#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace voxui
{
using APVTS = juce::AudioProcessorValueTreeState;

struct Colours
{
    static inline const juce::Colour bg      { 0xff121419 };
    static inline const juce::Colour panel   { 0xff1b1e25 };
    static inline const juce::Colour header  { 0xff22262f };
    static inline const juce::Colour track   { 0xff2b303a };
    static inline const juce::Colour text    { 0xffe6e8ee };
    static inline const juce::Colour dim     { 0xff8a91a0 };
};

class LnF : public juce::LookAndFeel_V4
{
public:
    LnF();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startA, float endA, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
};

//==============================================================================
class KnobCell : public juce::Component
{
public:
    KnobCell (APVTS&, const juce::String& id, const juce::String& name, juce::Colour accent, bool bipolar = false);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    juce::Slider slider;
    juce::String name;
    std::unique_ptr<APVTS::SliderAttachment> att;
};

class ComboCell : public juce::Component
{
public:
    ComboCell (APVTS&, const juce::String& id, const juce::String& name);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    juce::ComboBox box;
    juce::String name;
    std::unique_ptr<APVTS::ComboBoxAttachment> att;
};

class ToggleCell : public juce::Component
{
public:
    ToggleCell (APVTS&, const juce::String& id, const juce::String& name);
    void resized() override;
private:
    juce::ToggleButton button;
    std::unique_ptr<APVTS::ButtonAttachment> att;
};

//==============================================================================
class Panel : public juce::Component
{
public:
    Panel (APVTS&, const juce::String& title, const juce::String& powerId, juce::Colour accent, int cols, int rows);

    void addKnob (const juce::String& id, const juce::String& name, bool bipolar = false);
    void addCombo (const juce::String& id, const juce::String& name);
    void addToggle (const juce::String& id, const juce::String& name);
    void addSpacer();

    int preferredWidth() const  { return cols * cellW + 16; }
    static int heightFor (int rows) { return 34 + rows * cellH + 8; }

    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int cellW = 72, cellH = 118;

private:
    APVTS& state;
    juce::String title;
    juce::Colour accent;
    int cols, rows;
    juce::ToggleButton power;
    std::unique_ptr<APVTS::ButtonAttachment> powerAtt;
    std::atomic<float>* powerParam = nullptr;
    std::vector<std::unique_ptr<juce::Component>> cells;
    bool lastOn = true;
};

//==============================================================================
class MeterStrip : public juce::Component
{
public:
    explicit MeterStrip (VoxStackProcessor&);
    void tick();
    void paint (juce::Graphics&) override;
private:
    VoxStackProcessor& proc;
    float inL = 0, inR = 0, outL = 0, outR = 0;
    float holdOutL = 0, holdOutR = 0;
    std::array<float, 5> gr {};
    float corr = 1, scDb = -120;
    bool sc = false;

    void drawVBar (juce::Graphics&, juce::Rectangle<float>, float lin, juce::Colour);
};
} // namespace voxui

//==============================================================================
class VoxStackEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VoxStackEditor (VoxStackProcessor&);
    ~VoxStackEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseW = 1290, baseH = 640;

private:
    void timerCallback() override;
    void layoutContent();

    VoxStackProcessor& proc;
    voxui::LnF lnf;

    juce::Component content;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    std::unique_ptr<voxui::Panel> pInput, pGate, pDeess, pLev, pGlue, pEq, pDuck, pSat, pStack, pOut;
    std::unique_ptr<voxui::MeterStrip> meters;

    class Header : public juce::Component
    {
    public:
        void paint (juce::Graphics&) override;
    } header;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxStackEditor)
};
