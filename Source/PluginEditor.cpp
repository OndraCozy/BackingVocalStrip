#include "PluginEditor.h"
#include "Presets.h"

using namespace juce;

namespace voxui
{
//==============================================================================
LnF::LnF()
{
    setColour (ComboBox::backgroundColourId, Colours::track);
    setColour (ComboBox::outlineColourId, Colour (0xff3a404c));
    setColour (ComboBox::textColourId, Colours::text);
    setColour (ComboBox::arrowColourId, Colours::dim);
    setColour (PopupMenu::backgroundColourId, Colour (0xff1f232b));
    setColour (PopupMenu::textColourId, Colours::text);
    setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff3fd0c9).withAlpha (0.35f));
    setColour (TextButton::buttonColourId, Colours::track);
    setColour (TextButton::textColourOffId, Colours::text);
    setColour (Label::textColourId, Colours::text);
    setColour (Slider::textBoxTextColourId, Colours::text);
    setColour (Slider::textBoxOutlineColourId, Colours::bg.withAlpha (0.0f));
    setColour (Slider::textBoxBackgroundColourId, Colours::bg.withAlpha (0.55f));
    setColour (Slider::textBoxHighlightColourId, Colour (0xff3fd0c9).withAlpha (0.4f));
    setColour (TextEditor::textColourId, Colours::text);
    setColour (TextEditor::backgroundColourId, Colours::bg);
}

void LnF::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                            float startA, float endA, Slider& s)
{
    const float r  = (float) jmin (w, h) * 0.5f - 4.0f;
    const float cx = (float) x + (float) w * 0.5f;
    const float cy = (float) y + (float) h * 0.5f;
    const float ang = startA + pos * (endA - startA);
    const auto accent = s.findColour (Slider::rotarySliderFillColourId);
    const bool enabled = s.isEnabled();

    Path track;
    track.addCentredArc (cx, cy, r, r, 0.0f, startA, endA, true);
    g.setColour (Colours::track);
    g.strokePath (track, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));

    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const float from = bipolar ? (startA + endA) * 0.5f : startA;
    Path val;
    val.addCentredArc (cx, cy, r, r, 0.0f, jmin (from, ang), jmax (from, ang), true);
    g.setColour (enabled ? accent : accent.withSaturation (0.0f));
    g.strokePath (val, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));

    const float kr = r - 7.0f;
    g.setGradientFill (ColourGradient (Colour (0xff3b404b), cx, cy - kr, Colour (0xff1a1d23), cx, cy + kr, false));
    g.fillEllipse (cx - kr, cy - kr, kr * 2.0f, kr * 2.0f);
    g.setColour (Colour (0xff4a505c));
    g.drawEllipse (cx - kr, cy - kr, kr * 2.0f, kr * 2.0f, 1.0f);

    Path ptr;
    ptr.addRoundedRectangle (-1.5f, -kr + 3.0f, 3.0f, kr * 0.5f, 1.5f);
    g.setColour (Colours::text);
    g.fillPath (ptr, AffineTransform::rotation (ang).translated (cx, cy));
}

void LnF::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    const bool on = b.getToggleState();
    const auto accent = b.findColour (ToggleButton::tickColourId);

    if (b.getButtonText().isEmpty())   // power LED
    {
        const float d = jmin (r.getWidth(), r.getHeight()) - 4.0f;
        auto c = r.withSizeKeepingCentre (d, d);
        g.setColour (Colours::track);
        g.fillEllipse (c);
        g.setColour (on ? accent : Colours::dim.withAlpha (0.5f));
        g.fillEllipse (c.reduced (d * 0.28f));
        if (on)
        {
            g.setColour (accent.withAlpha (0.25f));
            g.drawEllipse (c.expanded (1.5f), 2.0f);
        }
        return;
    }

    g.setColour (on ? accent.withAlpha (0.85f) : Colours::track.brighter (highlighted ? 0.12f : 0.0f));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (on ? Colours::bg : Colours::dim);
    g.setFont (Font (FontOptions (11.0f, Font::bold)));
    g.drawText (b.getButtonText(), r, Justification::centred);
}

Label* LnF::createSliderTextBox (Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (Font (FontOptions (11.0f)));
    l->setColour (Label::outlineColourId, Colours::bg.withAlpha (0.0f));
    l->setColour (Label::backgroundColourId, Colours::bg.withAlpha (0.55f));
    l->setColour (Label::outlineWhenEditingColourId, Colour (0xff3fd0c9));
    return l;
}

Font LnF::getComboBoxFont (ComboBox&) { return Font (FontOptions (12.0f)); }
Font LnF::getPopupMenuFont()          { return Font (FontOptions (13.0f)); }

//==============================================================================
KnobCell::KnobCell (APVTS& s, const String& id, const String& n, Colour accent, bool bipolar) : name (n)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::TextBoxBelow, false, 66, 16);
    slider.setColour (Slider::rotarySliderFillColourId, accent);
    slider.setColour (Slider::textBoxOutlineColourId, Colours::bg.withAlpha (0.0f));
    slider.setColour (Slider::textBoxBackgroundColourId, Colours::bg.withAlpha (0.55f));
    slider.setColour (Slider::textBoxTextColourId, Colours::text);
    slider.getProperties().set ("bipolar", bipolar);
    slider.setPopupDisplayEnabled (false, false, nullptr);
    addAndMakeVisible (slider);
    att = std::make_unique<APVTS::SliderAttachment> (s, id, slider);
    if (auto* prm = s.getParameter (id))
        slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    slider.setTooltip (n);
}

void KnobCell::paint (Graphics& g)
{
    g.setColour (Colours::dim);
    g.setFont (Font (FontOptions (11.0f, Font::bold)));
    g.drawText (name.toUpperCase(), getLocalBounds().removeFromTop (16), Justification::centred);
}

void KnobCell::resized() { slider.setBounds (getLocalBounds().withTrimmedTop (16).withTrimmedBottom (6).reduced (2, 0)); }

//==============================================================================
ComboCell::ComboCell (APVTS& s, const String& id, const String& n) : name (n)
{
    if (auto* c = dynamic_cast<AudioParameterChoice*> (s.getParameter (id)))
        box.addItemList (c->choices, 1);
    addAndMakeVisible (box);
    att = std::make_unique<APVTS::ComboBoxAttachment> (s, id, box);
}

void ComboCell::paint (Graphics& g)
{
    g.setColour (Colours::dim);
    g.setFont (Font (FontOptions (11.0f, Font::bold)));
    g.drawText (name.toUpperCase(), getLocalBounds().removeFromTop (16), Justification::centred);
}

void ComboCell::resized()
{
    auto r = getLocalBounds().withTrimmedTop (16);
    box.setBounds (r.withSizeKeepingCentre (getWidth() - 6, 24).withY (r.getY() + 26));
}

//==============================================================================
ToggleCell::ToggleCell (APVTS& s, const String& id, const String& n)
{
    button.setButtonText (n);
    button.setColour (ToggleButton::tickColourId, Colour (0xff3fd0c9));
    addAndMakeVisible (button);
    att = std::make_unique<APVTS::ButtonAttachment> (s, id, button);
}

void ToggleCell::resized()
{
    auto r = getLocalBounds().withTrimmedTop (16);
    button.setBounds (r.withSizeKeepingCentre (getWidth() - 6, 26).withY (r.getY() + 25));
}

//==============================================================================
Panel::Panel (APVTS& s, const String& t, const String& powerId, Colour a, int c, int rw)
    : state (s), title (t), accent (a), cols (c), rows (rw)
{
    if (powerId.isNotEmpty())
    {
        power.setColour (ToggleButton::tickColourId, accent);
        power.setTooltip ("Enable " + title);
        addAndMakeVisible (power);
        powerAtt = std::make_unique<APVTS::ButtonAttachment> (s, powerId, power);
        powerParam = s.getRawParameterValue (powerId);
    }
}

void Panel::addKnob (const String& id, const String& name, bool bipolar)
{
    cells.push_back (std::make_unique<KnobCell> (state, id, name, accent, bipolar));
    addAndMakeVisible (*cells.back());
}

void Panel::addCombo (const String& id, const String& name)
{
    cells.push_back (std::make_unique<ComboCell> (state, id, name));
    addAndMakeVisible (*cells.back());
}

void Panel::addToggle (const String& id, const String& name)
{
    auto t = std::make_unique<ToggleCell> (state, id, name);
    cells.push_back (std::move (t));
    addAndMakeVisible (*cells.back());
}

void Panel::addSpacer() { cells.push_back (std::make_unique<Component>()); }

void Panel::refresh()
{
    const bool on = powerParam == nullptr || powerParam->load() > 0.5f;
    if (on != lastOn)
    {
        lastOn = on;
        for (auto& c : cells) c->setAlpha (on ? 1.0f : 0.38f);
        repaint();
    }
}

void Panel::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colours::panel);
    g.fillRoundedRectangle (r, 8.0f);

    auto hdr = r.removeFromTop (30.0f);
    Path hp;
    hp.addRoundedRectangle (hdr.getX(), hdr.getY(), hdr.getWidth(), hdr.getHeight(), 8.0f, 8.0f, true, true, false, false);
    g.setColour (Colours::header);
    g.fillPath (hp);
    g.setColour (lastOn ? accent : Colours::dim);
    g.fillRect (hdr.getX() + 10.0f, hdr.getBottom() - 2.0f, 26.0f, 2.0f);

    g.setColour (lastOn ? Colours::text : Colours::dim);
    g.setFont (Font (FontOptions (12.5f, Font::bold)));
    g.drawText (title, hdr.reduced (10.0f, 0.0f), Justification::centredLeft);

    g.setColour (Colour (0xff2a2f39));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 8.0f, 1.0f);
}

void Panel::resized()
{
    power.setBounds (getWidth() - 32, 3, 26, 24);
    const int total = cols * cellW;
    const int x0 = (getWidth() - total) / 2;
    for (size_t i = 0; i < cells.size(); ++i)
    {
        const int cx = (int) i % cols, cy = (int) i / cols;
        cells[i]->setBounds (x0 + cx * cellW, 36 + cy * cellH, cellW, cellH);
    }
}

//==============================================================================
MeterStrip::MeterStrip (VoxStackProcessor& p) : proc (p) {}

void MeterStrip::tick()
{
    auto& m = proc.meters;
    auto ballistic = [] (float& v, float n) { v = jmax (n, v * 0.82f); };
    ballistic (inL, m.inL.exchange (0.0f));
    ballistic (inR, m.inR.exchange (0.0f));
    ballistic (outL, m.outL.exchange (0.0f));
    ballistic (outR, m.outR.exchange (0.0f));
    holdOutL = jmax (outL, holdOutL * 0.97f);
    holdOutR = jmax (outR, holdOutR * 0.97f);

    const float n[5] = { m.grGate.exchange (0.0f), m.grDeess.exchange (0.0f), m.grLevel.exchange (0.0f),
                         m.grGlue.exchange (0.0f), m.grDuck.exchange (0.0f) };
    for (size_t i = 0; i < 5; ++i)
        gr[i] = jmax (n[i], gr[i] * 0.8f);

    corr = corr * 0.85f + m.corr.load() * 0.15f;
    scDb = m.scDb.load();
    sc = m.scConnected.load();
    repaint();
}

void MeterStrip::drawVBar (Graphics& g, Rectangle<float> r, float lin, Colour c)
{
    g.setColour (Colours::track);
    g.fillRoundedRectangle (r, 2.0f);
    const float db = Decibels::gainToDecibels (lin, -60.0f);
    const float frac = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    auto fill = r.withTop (r.getBottom() - r.getHeight() * frac);
    g.setGradientFill (ColourGradient (c, r.getX(), r.getBottom(), Colour (0xffff5a5a), r.getX(), r.getY(), false));
    g.fillRoundedRectangle (fill, 2.0f);
}

void MeterStrip::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colours::panel);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (Colour (0xff2a2f39));
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);

    g.setColour (Colours::text);
    g.setFont (Font (FontOptions (12.5f, Font::bold)));
    g.drawText ("METERS", r.removeFromTop (30.0f).reduced (10.0f, 0.0f), Justification::centredLeft);

    // --- level bars ---
    const float top = 40.0f, bottom = (float) getHeight() - 52.0f;
    const float bw = 8.0f;
    const auto meterCol = Colour (0xff3fd0c9);
    drawVBar (g, { 12.0f, top, bw, bottom - top }, inL, meterCol);
    drawVBar (g, { 22.0f, top, bw, bottom - top }, inR, meterCol);
    drawVBar (g, { 40.0f, top, bw, bottom - top }, outL, meterCol);
    drawVBar (g, { 50.0f, top, bw, bottom - top }, outR, meterCol);

    // peak hold lines
    auto holdY = [&] (float lin) { return bottom - (bottom - top) * jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (lin, -60.0f) + 60.0f) / 60.0f); };
    g.setColour (Colours::text);
    g.fillRect (40.0f, holdY (holdOutL), bw, 1.5f);
    g.fillRect (50.0f, holdY (holdOutR), bw, 1.5f);

    g.setColour (Colours::dim);
    g.setFont (Font (FontOptions (10.0f, Font::bold)));
    g.drawText ("IN", Rectangle<float> (8.0f, bottom + 2.0f, 26.0f, 12.0f), Justification::centred);
    g.drawText ("OUT", Rectangle<float> (34.0f, bottom + 2.0f, 30.0f, 12.0f), Justification::centred);

    // out peak readout
    const float pk = jmax (holdOutL, holdOutR);
    g.setColour (pk > 0.98f ? Colour (0xffff5a5a) : Colours::text);
    g.drawText (pk < 1.0e-5f ? String ("-inf") : String (Decibels::gainToDecibels (pk), 1),
                Rectangle<float> (34.0f, bottom + 14.0f, 30.0f, 12.0f), Justification::centred);

    // --- gain reduction list ---
    static const char* names[5] = { "GATE", "DE-ESS", "LEVEL", "GLUE", "DUCK" };
    static const uint32 cols[5] = { 0xff6ee7b7, 0xfff472b6, 0xfffbbf24, 0xfff59e0b, 0xffa78bfa };
    const float gx = 76.0f, gw = (float) getWidth() - gx - 12.0f;
    for (int i = 0; i < 5; ++i)
    {
        const float y = top + (float) i * 30.0f;
        g.setColour (Colours::dim);
        g.setFont (Font (FontOptions (10.0f, Font::bold)));
        g.drawText (names[i], Rectangle<float> (gx, y, gw * 0.6f, 12.0f), Justification::centredLeft);
        g.setColour (Colours::text);
        g.drawText (gr[(size_t) i] < 0.05f ? String ("0.0") : "-" + String (gr[(size_t) i], 1), Rectangle<float> (gx, y, gw, 12.0f), Justification::centredRight);

        auto bar = Rectangle<float> (gx, y + 14.0f, gw, 6.0f);
        g.setColour (Colours::track);
        g.fillRoundedRectangle (bar, 3.0f);
        const float frac = jlimit (0.0f, 1.0f, gr[(size_t) i] / 18.0f);
        g.setColour (Colour (cols[i]));
        g.fillRoundedRectangle (bar.withWidth (gw * frac), 3.0f);
    }

    // --- correlation ---
    const float cy = (float) getHeight() - 40.0f;
    g.setColour (Colours::dim);
    g.drawText ("CORRELATION", Rectangle<float> (gx, cy - 14.0f, gw, 12.0f), Justification::centredLeft);
    auto cb = Rectangle<float> (gx, cy, gw, 6.0f);
    g.setColour (Colours::track);
    g.fillRoundedRectangle (cb, 3.0f);
    const float cxp = cb.getX() + cb.getWidth() * (jlimit (-1.0f, 1.0f, corr) * 0.5f + 0.5f);
    g.setColour (corr < 0.0f ? Colour (0xffff5a5a) : Colour (0xff6ee7b7));
    g.fillRect (Rectangle<float> (cxp - 2.0f, cy - 2.0f, 4.0f, 10.0f));
    g.setColour (Colours::dim.withAlpha (0.6f));
    g.fillRect (cb.getCentreX() - 0.5f, cy - 1.0f, 1.0f, 8.0f);

    // --- sidechain ---
    g.setFont (Font (FontOptions (10.0f, Font::bold)));
    const String scText = ! sc ? String ("SC: not connected")
                               : (scDb < -90.0f ? String ("SC: no signal") : "SC: " + String (scDb, 1) + " dB");
    g.setColour (sc && scDb > -90.0f ? Colour (0xffa78bfa) : Colours::dim);
    g.drawText (scText, Rectangle<float> (gx, cy + 10.0f, gw, 14.0f), Justification::centredLeft);
}
} // namespace voxui

//==============================================================================
void VoxStackEditor::Header::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setGradientFill (ColourGradient (Colour (0xff1a1d24), 0, 0, Colour (0xff15171c), 0, r.getBottom(), false));
    g.fillRect (r);
    g.setColour (Colour (0xff2a2f39));
    g.fillRect (r.removeFromBottom (1.0f));

    g.setColour (Colour (0xff3fd0c9));
    g.setFont (Font (FontOptions (24.0f, Font::bold)));
    g.drawText ("VOX", Rectangle<float> (16, 10, 60, 30), Justification::centredLeft);
    g.setColour (voxui::Colours::text);
    g.drawText ("STACK", Rectangle<float> (68, 10, 100, 30), Justification::centredLeft);
    g.setColour (voxui::Colours::dim);
    g.setFont (Font (FontOptions (11.0f, Font::bold)));
    g.drawText ("BACKING VOCAL PROCESSOR", Rectangle<float> (16, 36, 260, 14), Justification::centredLeft);

    g.drawText ("PRESET", Rectangle<float> (440, 18, 60, 20), Justification::centredRight);
    g.drawText ("v1.0  |  route lead vocal to sidechain for DUCK", Rectangle<float> (r.getWidth() - 400, 18, 384, 20),
                Justification::centredRight);
}

VoxStackEditor::VoxStackEditor (VoxStackProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    using namespace voxui;
    setLookAndFeel (&lnf);
    auto& s = proc.apvts;

    addAndMakeVisible (content);
    content.addAndMakeVisible (header);

    // ---- presets ----
    const auto& ps = voxpresets::all();
    for (size_t i = 0; i < ps.size(); ++i)
        presetBox.addItem (ps[i].name, (int) i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    prevBtn.onClick = [this] {
        const int n = proc.getNumPrograms();
        presetBox.setSelectedId (((proc.getCurrentProgram() - 1 + n) % n) + 1);
    };
    nextBtn.onClick = [this] {
        const int n = proc.getNumPrograms();
        presetBox.setSelectedId (((proc.getCurrentProgram() + 1) % n) + 1);
    };
    content.addAndMakeVisible (presetBox);
    content.addAndMakeVisible (prevBtn);
    content.addAndMakeVisible (nextBtn);

    // ---- panels ----
    pInput = std::make_unique<Panel> (s, "INPUT / FILTER", "", Colour (0xff8fb3ff), 3, 2);
    pInput->addKnob ("in_gain", "Input", true);
    pInput->addKnob ("hpf_freq", "Low Cut");
    pInput->addKnob ("lpf_freq", "High Cut");
    pInput->addToggle ("hpf_on", "HPF");
    pInput->addCombo ("hpf_slope", "Slope");
    pInput->addToggle ("lpf_on", "LPF");

    pGate = std::make_unique<Panel> (s, "BREATH GATE", "gate_on", Colour (0xff6ee7b7), 3, 2);
    pGate->addKnob ("gate_thr", "Threshold");
    pGate->addKnob ("gate_range", "Range");
    pGate->addKnob ("gate_hold", "Hold");
    pGate->addKnob ("gate_att", "Attack");
    pGate->addKnob ("gate_rel", "Release");
    pGate->addSpacer();

    pDeess = std::make_unique<Panel> (s, "DE-ESSER", "ds_on", Colour (0xfff472b6), 3, 2);
    pDeess->addKnob ("ds_freq", "Freq");
    pDeess->addKnob ("ds_thr", "Threshold");
    pDeess->addKnob ("ds_range", "Range");
    pDeess->addCombo ("ds_mode", "Mode");
    pDeess->addToggle ("ds_listen", "LISTEN");
    pDeess->addSpacer();

    pLev = std::make_unique<Panel> (s, "LEVELER", "lev_on", Colour (0xfffbbf24), 1, 2);
    pLev->addKnob ("lev_amount", "Amount");
    pLev->addKnob ("lev_gain", "Gain");

    pGlue = std::make_unique<Panel> (s, "GLUE COMP", "glue_on", Colour (0xfff59e0b), 3, 2);
    pGlue->addKnob ("glue_thr", "Threshold");
    pGlue->addKnob ("glue_ratio", "Ratio");
    pGlue->addKnob ("glue_knee", "Knee");
    pGlue->addKnob ("glue_att", "Attack");
    pGlue->addKnob ("glue_rel", "Release");
    pGlue->addKnob ("glue_gain", "Makeup");

    pEq = std::make_unique<Panel> (s, "TONE EQ", "eq_on", Colour (0xff60a5fa), 4, 2);
    pEq->addKnob ("eq_low_freq", "Low Freq");
    pEq->addKnob ("eq_pocket_freq", "Pocket Hz");
    pEq->addKnob ("eq_pocket_q", "Pocket Q");
    pEq->addKnob ("eq_air_freq", "Air Freq");
    pEq->addKnob ("eq_low_gain", "Low", true);
    pEq->addKnob ("eq_pocket_gain", "Pocket", true);
    pEq->addSpacer();
    pEq->addKnob ("eq_air_gain", "Air", true);

    pDuck = std::make_unique<Panel> (s, "LEAD DUCK  (SC)", "duck_on", Colour (0xffa78bfa), 3, 2);
    pDuck->addKnob ("duck_thr", "Threshold");
    pDuck->addKnob ("duck_depth", "Depth");
    pDuck->addKnob ("duck_pocket", "Pocket");
    pDuck->addKnob ("duck_freq", "Pocket Hz");
    pDuck->addKnob ("duck_att", "Attack");
    pDuck->addKnob ("duck_rel", "Release");

    pSat = std::make_unique<Panel> (s, "SATURATION", "sat_on", Colour (0xfff87171), 2, 2);
    pSat->addKnob ("sat_drive", "Drive");
    pSat->addKnob ("sat_mix", "Mix");
    pSat->addCombo ("sat_mode", "Mode");
    pSat->addSpacer();

    pStack = std::make_unique<Panel> (s, "STACKER / DOUBLER", "stack_on", Colour (0xff3fd0c9), 4, 2);
    pStack->addKnob ("stack_voices", "Voices");
    pStack->addKnob ("stack_detune", "Detune");
    pStack->addKnob ("stack_delay", "Delay");
    pStack->addKnob ("stack_spread", "Spread");
    pStack->addKnob ("stack_vary", "Humanize");
    pStack->addKnob ("stack_level", "Level", true);
    pStack->addKnob ("stack_tone", "Tone");
    pStack->addToggle ("stack_center", "CENTER");

    pOut = std::make_unique<Panel> (s, "OUTPUT", "", Colour (0xffe5e7eb), 2, 2);
    pOut->addKnob ("width", "Width");
    pOut->addKnob ("mono_freq", "Mono Low");
    pOut->addKnob ("mix", "Mix");
    pOut->addKnob ("out_gain", "Output", true);

    for (auto* pn : { pInput.get(), pGate.get(), pDeess.get(), pLev.get(), pGlue.get(),
                      pEq.get(), pDuck.get(), pSat.get(), pStack.get(), pOut.get() })
        content.addAndMakeVisible (pn);

    meters = std::make_unique<MeterStrip> (proc);
    content.addAndMakeVisible (*meters);

    layoutContent();

    setResizable (true, true);
    setResizeLimits ((int) (baseW * 0.6), (int) (baseH * 0.6), (int) (baseW * 1.8), (int) (baseH * 1.8));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseW / (double) baseH);
    setSize (baseW, baseH);

    startTimerHz (30);
}

VoxStackEditor::~VoxStackEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VoxStackEditor::layoutContent()
{
    content.setBounds (0, 0, baseW, baseH);
    header.setBounds (0, 0, baseW, 56);
    presetBox.setBounds (506, 15, 250, 26);
    prevBtn.setBounds (762, 15, 28, 26);
    nextBtn.setBounds (794, 15, 28, 26);

    const int margin = 12, gap = 8;
    const int rowH = voxui::Panel::heightFor (2);
    const int rightW = 210;
    const int leftW = baseW - 2 * margin - gap - rightW;
    const int y1 = 64, y2 = y1 + rowH + gap;

    auto layoutRow = [&] (std::vector<voxui::Panel*> row, int y)
    {
        int pref = 0;
        for (auto* p : row) pref += p->preferredWidth();
        const int avail = leftW - gap * (int) (row.size() - 1);
        int x = margin;
        for (size_t i = 0; i < row.size(); ++i)
        {
            int w = (int) std::round ((double) row[i]->preferredWidth() * avail / pref);
            if (i == row.size() - 1) w = margin + leftW - x;
            row[i]->setBounds (x, y, w, rowH);
            x += w + gap;
        }
    };

    layoutRow ({ pInput.get(), pGate.get(), pDeess.get(), pLev.get(), pGlue.get() }, y1);
    layoutRow ({ pEq.get(), pDuck.get(), pSat.get(), pStack.get() }, y2);

    const int rx = margin + leftW + gap;
    meters->setBounds (rx, y1, rightW, rowH);
    pOut->setBounds (rx, y2, rightW, rowH);
}

void VoxStackEditor::paint (Graphics& g) { g.fillAll (voxui::Colours::bg); }

void VoxStackEditor::resized()
{
    const float s = (float) getWidth() / (float) baseW;
    content.setTransform (AffineTransform::scale (s));
}

void VoxStackEditor::timerCallback()
{
    for (auto* pn : { pInput.get(), pGate.get(), pDeess.get(), pLev.get(), pGlue.get(),
                      pEq.get(), pDuck.get(), pSat.get(), pStack.get(), pOut.get() })
        pn->refresh();
    meters->tick();

    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
}
