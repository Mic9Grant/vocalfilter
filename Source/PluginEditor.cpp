// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — editor (UI) implementation
#include "PluginEditor.h"
#include "BinaryData.h"

using namespace vf;

const juce::Colour VfLook::cyan (0xff1fe6f5);
const juce::Colour VfLook::pink (0xffff3d8e);
const juce::Colour VfLook::track (0xff16252e);
const juce::Colour VfLook::panel (0xe0141c22);

static juce::String U8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }
static const char* kNotes[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
static constexpr int kW = 1000, kH = 640;

// ================================================================ look and feel
VfLook::VfLook()
{
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xf0101820));
    setColour (juce::PopupMenu::textColourId, juce::Colours::white);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, pink.withAlpha (0.85f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::PopupMenu::headerTextColourId, cyan);
    setColour (juce::ComboBox::backgroundColourId, panel);
    setColour (juce::ComboBox::textColourId, juce::Colours::white);
    setColour (juce::ComboBox::outlineColourId, cyan.withAlpha (0.45f));
    setColour (juce::ComboBox::arrowColourId, cyan);
    setColour (juce::Label::textColourId, juce::Colours::white);
    setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::rotarySliderFillColourId, cyan);
    setColour (juce::Slider::rotarySliderOutlineColourId, track);
    setColour (juce::Slider::trackColourId, pink);
    setColour (juce::Slider::backgroundColourId, track);
    setColour (juce::ToggleButton::textColourId, juce::Colours::white);
    setColour (juce::ToggleButton::tickColourId, cyan);
}
static juce::Font boldFont (float size) { return juce::Font (juce::FontOptions (size, juce::Font::bold)); }
juce::Font VfLook::getLabelFont (juce::Label& l) { return boldFont (l.getFont().getHeight() > 1 ? l.getFont().getHeight() : 15.0f); }
juce::Font VfLook::getComboBoxFont (juce::ComboBox&) { return boldFont (15.0f); }
juce::Font VfLook::getTextButtonFont (juce::TextButton&, int) { return boldFont (15.0f); }
juce::Font VfLook::getPopupMenuFont() { return boldFont (15.0f); }

void VfLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
    const float ang = a0 + pos * (a1 - a0), thick = juce::jmax (4.0f, r * 0.16f);
    juce::Path bgArc; bgArc.addCentredArc (cx, cy, r - thick * 0.5f, r - thick * 0.5f, 0, a0, a1, true);
    g.setColour (track); g.strokePath (bgArc, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path val; val.addCentredArc (cx, cy, r - thick * 0.5f, r - thick * 0.5f, 0, a0, ang, true);
    const auto col = s.findColour (juce::Slider::rotarySliderFillColourId);
    g.setColour (col); g.strokePath (val, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colour (0xcc0b1116)); g.fillEllipse (cx - r * 0.62f, cy - r * 0.62f, r * 1.24f, r * 1.24f);
    juce::Path tick; tick.addRoundedRectangle (-2.0f, -r * 0.62f, 4.0f, r * 0.38f, 2.0f);
    g.setColour (juce::Colours::white); g.fillPath (tick, juce::AffineTransform::rotation (ang).translated (cx, cy));
}

void VfLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    juce::Colour fill = on ? pink.withAlpha (0.88f) : juce::Colour (0x7a0e151b);
    if (over) fill = fill.brighter (0.15f);
    if (down) fill = fill.darker (0.2f);
    g.setColour (fill); g.fillRoundedRectangle (r, 6.0f);
    g.setColour ((on ? juce::Colours::white : cyan).withAlpha (on ? 0.5f : 0.35f)); g.drawRoundedRectangle (r, 6.0f, 1.2f);
}

void VfLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    const auto r = b.getLocalBounds().toFloat();
    const float d = juce::jmin (r.getHeight() - 6.0f, 20.0f);
    const juce::Rectangle<float> led (r.getX() + 3.0f, r.getCentreY() - d * 0.5f, d, d);
    const bool on = b.getToggleState();
    if (on) { g.setColour (cyan.withAlpha (0.35f)); g.fillEllipse (led.expanded (3.0f)); }
    g.setColour (on ? cyan : track.brighter (over ? 0.4f : 0.2f)); g.fillEllipse (led);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.9f : 0.4f)); g.drawEllipse (led, 1.4f);
    // power glyph
    juce::Path p; const float cx = led.getCentreX(), cy = led.getCentreY(), rr = d * 0.26f;
    p.addCentredArc (cx, cy, rr, rr, 0, 0.7f, juce::MathConstants<float>::twoPi - 0.7f, true);
    g.setColour (on ? juce::Colour (0xff0b1116) : juce::Colours::white.withAlpha (0.7f));
    g.strokePath (p, juce::PathStrokeType (1.6f)); g.drawLine (cx, cy - rr - 1.0f, cx, cy, 1.6f);
    if (b.getButtonText().isNotEmpty())
    {
        g.setFont (boldFont (15.0f));
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (d + 10.0f).translated (1, 2), juce::Justification::centredLeft);
        g.setColour (juce::Colours::white);
        g.drawText (b.getButtonText(), r.withTrimmedLeft (d + 10.0f), juce::Justification::centredLeft);
    }
}

void VfLook::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& c)
{
    const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (c.findColour (juce::ComboBox::backgroundColourId)); g.fillRoundedRectangle (r, 6.0f);
    g.setColour (c.findColour (juce::ComboBox::outlineColourId)); g.drawRoundedRectangle (r, 6.0f, 1.2f);
    juce::Path arrow; const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 5.0f, ay - 3.0f, ax + 5.0f, ay - 3.0f, ax, ay + 4.0f);
    g.setColour (cyan); g.fillPath (arrow);
}

// ================================================================ editor
void VocalFilterEditor::setupLabel (juce::Label& l, const juce::String& text, float size, juce::Justification j)
{
    l.setText (text, juce::dontSendNotification);
    l.setFont (boldFont (size));
    l.setJustificationType (j);
    l.setColour (juce::Label::textColourId, juce::Colours::white);
    l.setComponentEffect (&shadow);
    l.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (l);
}

void VocalFilterEditor::setupKnob (juce::Slider& s, juce::Label& l, const juce::String& name)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 100, 20);
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    s.setComponentEffect (&shadow);
    addAndMakeVisible (s);
    setupLabel (l, name, 15.0f);
}

VocalFilterEditor::VocalFilterEditor (VocalFilterProcessor& p) : juce::AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    shadow.setShadowProperties (juce::DropShadow (juce::Colours::black, 6, { 1, 2 }));
    bg = juce::ImageCache::getFromMemory (BinaryData::background_jpg, BinaryData::background_jpgSize);
    auto& st = proc.apvts;

    // header
    addAndMakeVisible (presetBtn); presetBtn.onClick = [this] { showPresetMenu(); };
    presetBtn.setTooltip ("Pick a full effect chain (Genre, Sci-Fi, Live, Routing, Broadcast)");
    for (auto* b : { &prevBtn, &nextBtn, &initBtn }) addAndMakeVisible (*b);
    prevBtn.onClick = [this] { int i = proc.currentPresetIndex(); proc.applyPreset (i <= 0 ? cat::kNumPresets - 1 : i - 1); selectModule (selected); };
    nextBtn.onClick = [this] { int i = proc.currentPresetIndex(); proc.applyPreset (i >= cat::kNumPresets - 1 ? 0 : i + 1); selectModule (selected); };
    initBtn.onClick = [this] { proc.applyPreset (-1); selectModule (selected); };

    for (int i = 0; i < 12; ++i) keyBox.addItem (kNotes[i], i + 1);
    for (int i = 0; i < Scales::kNum; ++i) scaleBox.addItem (Scales::name (i), i + 1);
    orderBox.addItem ("Standard", 1); orderBox.addItem ("Space First", 2);
    for (auto* c : { &keyBox, &scaleBox, &orderBox }) addAndMakeVisible (*c);
    keyAtt = std::make_unique<CA> (st, "key", keyBox);
    scaleAtt = std::make_unique<CA> (st, "scale", scaleBox);
    orderAtt = std::make_unique<CA> (st, "order", orderBox);
    orderBox.setTooltip ("Space First moves Delay + Reverb before Dynamics/Saturation (reverb-into-distortion etc.)");
    setupLabel (keyLbl, "KEY", 15.0f, juce::Justification::centredRight);
    setupLabel (scaleLbl, "SCALE", 15.0f, juce::Justification::centredRight);
    setupLabel (orderLbl, "ORDER", 15.0f, juce::Justification::centredRight);
    setupLabel (seedLbl, "SEED", 15.0f, juce::Justification::centredRight);
    addAndMakeVisible (limiterBtn); limAtt = std::make_unique<BA> (st, "limiter", limiterBtn);
    limiterBtn.setTooltip ("Safety limiter on the output (-1 dB ceiling)");
    seedSlider.setSliderStyle (juce::Slider::LinearBar);
    seedSlider.setColour (juce::Slider::trackColourId, VfLook::pink.withAlpha (0.6f));
    addAndMakeVisible (seedSlider); seedAtt = std::make_unique<SA> (st, "seed", seedSlider);
    seedSlider.setTooltip ("Random seed: the same seed always plays back the same glitches and voice drift");

    setupKnob (inKnob, inLbl, "INPUT"); setupKnob (outKnob, outLbl, "OUTPUT"); setupKnob (mixKnob, mixLbl, "MIX");
    for (auto* k : { &inKnob, &outKnob, &mixKnob }) k->setColour (juce::Slider::rotarySliderFillColourId, VfLook::pink);
    inAtt = std::make_unique<SA> (st, "input", inKnob);
    outAtt = std::make_unique<SA> (st, "output", outKnob);
    mixAtt = std::make_unique<SA> (st, "mix", mixKnob);

    // module list
    for (int m = 0; m < 15; ++m)
    {
        addAndMakeVisible (power[m]);
        powerAtt[m] = std::make_unique<BA> (st, VocalFilterProcessor::pid (m, "on"), power[m]);
        power[m].setTooltip ("Turn this module on/off");
        modBtn[m].setButtonText (juce::String (m + 1) + "  " + U8 (cat::kModules[m].code));
        modBtn[m].onClick = [this, m] { selectModule (m); };
        addAndMakeVisible (modBtn[m]);
    }

    // module panel
    setupLabel (modTitle, "", 21.0f, juce::Justification::centredLeft);
    modTitle.setColour (juce::Label::textColourId, VfLook::cyan);
    setupLabel (typeLbl, "EFFECT", 15.0f, juce::Justification::centredLeft);
    setupLabel (modCount, "", 13.0f, juce::Justification::centredLeft);
    modCount.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.75f));
    setupLabel (descLbl, "", 15.0f, juce::Justification::topLeft);
    setupLabel (infoLbl, "", 14.0f, juce::Justification::topLeft);
    infoLbl.setColour (juce::Label::textColourId, VfLook::cyan);
    addAndMakeVisible (typeBox);
    typeBox.onChange = [this]
    {
        const int t = typeBox.getSelectedItemIndex();
        if (t >= 0 && t != proc.moduleType (selected))
        {
            proc.resetModuleToDefaults (selected, t);
            if (auto* on = proc.apvts.getParameter (VocalFilterProcessor::pid (selected, "on"))) on->setValueNotifyingHost (1.0f);
        }
    };
    for (auto* b : { &prevType, &nextType }) addAndMakeVisible (*b);
    prevType.onClick = [this] { const int n = typeBox.getNumItems(); typeBox.setSelectedItemIndex ((typeBox.getSelectedItemIndex() + n - 1) % n, juce::sendNotificationSync); };
    nextType.onClick = [this] { const int n = typeBox.getNumItems(); typeBox.setSelectedItemIndex ((typeBox.getSelectedItemIndex() + 1) % n, juce::sendNotificationSync); };
    addAndMakeVisible (modOn);
    for (int k = 0; k < 4; ++k) setupKnob (knob[k], knobLbl[k], "");
    knob[3].setColour (juce::Slider::rotarySliderFillColourId, VfLook::pink);
    addAndMakeVisible (loadIrBtn);
    loadIrBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Load an impulse response (WAV/AIFF)", juce::File(), "*.wav;*.aif;*.aiff;*.flac");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) proc.loadImpulseResponse (fc.getResult()); });
    };
    setupLabel (irLbl, "", 14.0f, juce::Justification::centredLeft);
    setupLabel (pitchLbl, "", 16.0f, juce::Justification::centredLeft);
    setupLabel (bpmLbl, "", 15.0f, juce::Justification::centredLeft);

    setSize (kW, kH);
    selectModule (0);
    timerCallback();   // fill preset name, meters and readouts straight away
    startTimerHz (30);
}

VocalFilterEditor::~VocalFilterEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VocalFilterEditor::selectModule (int m)
{
    selected = juce::jlimit (0, 14, m);
    for (int i = 0; i < 15; ++i) modBtn[i].setToggleState (i == selected, juce::dontSendNotification);
    auto& st = proc.apvts;
    modOnAtt.reset(); for (auto& a : knobAtt) a.reset();
    modOnAtt = std::make_unique<BA> (st, VocalFilterProcessor::pid (selected, "on"), modOn);
    const char* names[4] = { "a", "b", "c", "mix" };
    for (int k = 0; k < 4; ++k) knobAtt[k] = std::make_unique<SA> (st, VocalFilterProcessor::pid (selected, names[k]), knob[k]);
    typeBox.clear (juce::dontSendNotification);
    const auto& mi = cat::kModules[selected];
    for (int t = 0; t < mi.numTypes; ++t) typeBox.addItem (juce::String (t + 1) + ". " + U8 (mi.types[t].name), t + 1);
    modTitle.setText (juce::String (selected + 1) + "  " + U8 (mi.title).toUpperCase(), juce::dontSendNotification);
    shownType = -1;
    refreshModulePanel();
}

void VocalFilterEditor::refreshModulePanel()
{
    const int t = proc.moduleType (selected);
    shownType = t;
    const auto& mi = cat::kModules[selected];
    const auto& ty = mi.types[t];
    typeBox.setSelectedItemIndex (t, juce::dontSendNotification);
    modCount.setText ("Effect " + juce::String (t + 1) + " of " + juce::String (mi.numTypes) + "   |   " + U8 (mi.blurb), juce::dontSendNotification);
    descLbl.setText (U8 (ty.desc), juce::dontSendNotification);
    for (int k = 0; k < 3; ++k)
    {
        knobLbl[k].setText (U8 (ty.k[k].name).toUpperCase(), juce::dontSendNotification);
        knob[k].setVisible (ty.k[k].used); knobLbl[k].setVisible (ty.k[k].used);
        knob[k].updateText();
    }
    knobLbl[3].setText ("MIX", juce::dontSendNotification);
    knob[3].updateText();

    // hints for types that need routing
    juce::String info;
    const int m = selected;
    auto is = [&] (int mm, std::initializer_list<int> ts) { if (m != mm) return false; for (int x : ts) if (x == t) return true; return false; };
    if (is (2, { 21, 22 }) || is (9, { 19 }) || is (11, { 16 }) || is (12, { 15 }) || is (13, { 10 }) || is (9, { 0, 1 }))
        info = proc.hasSidechain() ? "Sidechain input connected." : "Uses the SIDECHAIN input: in FL, route another mixer track into this one (sidechain), then pick it in the plugin's input port.";
    if (is (0, { 3 }) || is (9, { 0, 1, 3, 4, 24 }))
        info += (info.isEmpty() ? "" : "\n") + juce::String ("Plays the MIDI notes you send to the plugin (falls back to the sung pitch / key).");
    if (is (9, { 15 }) || is (11, { 22 })) info += (info.isEmpty() ? "" : "\n") + juce::String ("Sends MIDI out: set the plugin's MIDI Output port in FL (gear icon > MIDI).");
    if (is (0, { 2, 4, 6, 14 }) || is (8, { 10, 12, 13, 14, 20 }) || is (11, { 3, 21 })) info += (info.isEmpty() ? "" : "\n") + juce::String ("Follows the KEY and SCALE at the top.");
    if (is (9, { 11, 12, 13, 14, 24 })) info += (info.isEmpty() ? "" : "\n") + juce::String ("DSP approximation (formant/pitch processing), not a neural network.");
    if (m == 10 || is (4, { 5, 6, 7, 8, 9, 11 })) info += (info.isEmpty() ? "" : "\n") + juce::String ("Locked to FL Studio's tempo.");
    infoLbl.setText (info, juce::dontSendNotification);
    const bool conv = selected == 3 && t == 8;
    loadIrBtn.setVisible (conv); irLbl.setVisible (conv);
    irLbl.setText ("IR: " + proc.impulseResponseName(), juce::dontSendNotification);
    resized();
}

void VocalFilterEditor::showPresetMenu()
{
    juce::PopupMenu root;
    root.addItem (1000, "Init (all modules off)");
    root.addSeparator();
    for (int c = 0; c < 5; ++c)
    {
        juce::PopupMenu sub;
        for (int p = 0; p < cat::kNumPresets; ++p)
            if (cat::kPresets[p].category == c) sub.addItem (p + 1, U8 (cat::kPresets[p].name), true, p == proc.currentPresetIndex());
        root.addSubMenu (U8 (cat::kPresetCategories[c]), sub);
    }
    root.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetBtn).withMinimumWidth (presetBtn.getWidth()),
                        [this] (int r)
                        {
                            if (r == 1000) proc.applyPreset (-1);
                            else if (r > 0) proc.applyPreset (r - 1);
                            else return;
                            // jump to the first active module of the chain
                            for (int m = 0; m < 15; ++m) if (proc.apvts.getRawParameterValue (VocalFilterProcessor::pid (m, "on"))->load() > 0.5f) { selectModule (m); return; }
                            selectModule (selected);
                        });
}

void VocalFilterEditor::timerCallback()
{
    if (proc.moduleType (selected) != shownType) refreshModulePanel();
    presetBtn.setButtonText (proc.currentPresetName());
    const float a = 0.6f;
    mIn = juce::jmax (proc.meterIn(), mIn * a); mOut = juce::jmax (proc.meterOut(), mOut * a);
    const float hz = proc.detectedPitch();
    if (hz > 0)
    {
        const float midi = hzToMidi (hz); const int n = (int) std::lround (midi); const int cents = (int) std::lround ((midi - (float) n) * 100.0f);
        pitchLbl.setText ("PITCH  " + juce::String (kNotes[(n % 12 + 12) % 12]) + juce::String (n / 12) + "  " + (cents >= 0 ? "+" : "") + juce::String (cents) + " ct", juce::dontSendNotification);
    }
    else pitchLbl.setText ("PITCH  --", juce::dontSendNotification);
    bpmLbl.setText ("TEMPO  " + juce::String (proc.lastBpm(), 1) + " BPM", juce::dontSendNotification);
    if (irLbl.isVisible()) irLbl.setText ("IR: " + proc.impulseResponseName(), juce::dontSendNotification);
    repaint (250, 470, 500, 140);
    repaint (760, 240, 230, 80);
    for (int m = 0; m < 15; ++m) modBtn[m].repaint();
}

void VocalFilterEditor::resized()
{
    prevBtn.setBounds (300, 16, 30, 32); presetBtn.setBounds (334, 16, 318, 32); nextBtn.setBounds (656, 16, 30, 32); initBtn.setBounds (692, 16, 62, 32);
    keyLbl.setBounds (300, 60, 40, 26); keyBox.setBounds (344, 60, 64, 26);
    scaleLbl.setBounds (410, 60, 56, 26); scaleBox.setBounds (470, 60, 150, 26);
    orderLbl.setBounds (622, 60, 60, 26); orderBox.setBounds (686, 60, 130, 26);
    limiterBtn.setBounds (790, 18, 120, 28);
    seedLbl.setBounds (816, 60, 50, 26); seedSlider.setBounds (870, 60, 110, 26);

    for (int m = 0; m < 15; ++m)
    {
        const int y = 106 + m * 33;
        power[m].setBounds (16, y + 2, 28, 28);
        modBtn[m].setBounds (48, y, 196, 30);
    }

    modTitle.setBounds (262, 102, 400, 30); modOn.setBounds (672, 102, 76, 30);
    typeLbl.setBounds (262, 138, 64, 30); prevType.setBounds (326, 138, 30, 30); typeBox.setBounds (360, 138, 352, 30); nextType.setBounds (716, 138, 30, 30);
    modCount.setBounds (262, 172, 486, 20);
    descLbl.setBounds (262, 194, 486, 44);
    int vis = 0;
    for (int k = 0; k < 4; ++k) if (knob[k].isVisible()) ++vis;
    const int kw = 118, startX = 262 + (486 - vis * kw) / 2;
    int col = 0;
    for (int k = 0; k < 4; ++k)
    {
        if (! knob[k].isVisible()) continue;
        const int x = startX + col * kw; ++col;
        knobLbl[k].setBounds (x, 244, kw, 20);
        knob[k].setBounds (x + 4, 266, kw - 8, 118);
    }
    infoLbl.setBounds (262, 390, 486, 50);
    loadIrBtn.setBounds (262, 438, 130, 28); irLbl.setBounds (400, 438, 348, 28);

    inLbl.setBounds (760, 100, 76, 20); outLbl.setBounds (834, 100, 76, 20); mixLbl.setBounds (908, 100, 76, 20);
    inKnob.setBounds (762, 120, 72, 98); outKnob.setBounds (836, 120, 72, 98); mixKnob.setBounds (910, 120, 72, 98);
    pitchLbl.setBounds (764, 318, 220, 26); bpmLbl.setBounds (764, 346, 220, 24);
}

void VocalFilterEditor::paint (juce::Graphics& g)
{
    if (bg.isValid()) g.drawImage (bg, getLocalBounds().toFloat(), juce::RectanglePlacement::fillDestination);
    else g.fillAll (juce::Colour (0xff0b1116));

    auto shadowText = [&g] (const juce::String& s, juce::Rectangle<int> r, float size, juce::Colour c, juce::Justification j)
    {
        g.setFont (boldFont (size));
        g.setColour (juce::Colours::black.withAlpha (0.65f)); g.drawText (s, r.translated (1, 2), j);
        g.setColour (c); g.drawText (s, r, j);
    };
    shadowText ("VOCAL FILTER", { 20, 10, 280, 40 }, 32.0f, juce::Colours::white, juce::Justification::centredLeft);
    shadowText ("490 VOCAL FX  |  15 MODULES  |  125 CHAINS", { 22, 48, 280, 20 }, 12.5f, VfLook::cyan, juce::Justification::centredLeft);
    shadowText ("MODULES", { 16, 84, 200, 20 }, 13.0f, VfLook::cyan, juce::Justification::centredLeft);
    shadowText ("GLOBAL", { 762, 84, 200, 18 }, 13.0f, VfLook::cyan, juce::Justification::centredLeft);

    // active-type subtitles in the module list
    for (int m = 0; m < 15; ++m)
    {
        const bool on = proc.apvts.getRawParameterValue (VocalFilterProcessor::pid (m, "on"))->load() > 0.5f;
        if (! on) continue;
        auto r = modBtn[m].getBounds();
        g.setColour (VfLook::cyan); g.fillRoundedRectangle ((float) r.getRight() - 9.0f, (float) r.getCentreY() - 3.0f, 6.0f, 6.0f, 3.0f);
    }

    // meters
    auto meter = [&] (const juce::String& name, float v, int y)
    {
        const juce::Rectangle<float> r (800.0f, (float) y, 180.0f, 14.0f);
        shadowText (name, { 762, y - 3, 36, 20 }, 13.0f, juce::Colours::white, juce::Justification::centredLeft);
        g.setColour (VfLook::track); g.fillRoundedRectangle (r, 4.0f);
        const float db = gainToDb (v), x = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 63.0f);
        g.setColour (db > -1.0f ? VfLook::pink : VfLook::cyan); g.fillRoundedRectangle (r.withWidth (juce::jmax (2.0f, r.getWidth() * x)), 4.0f);
    };
    shadowText ("LEVEL", { 762, 232, 200, 18 }, 13.0f, VfLook::cyan, juce::Justification::centredLeft);
    meter ("IN", mIn, 256); meter ("OUT", mOut, 280);

    // quick help
    shadowText ("HOW TO USE", { 762, 380, 220, 18 }, 13.0f, VfLook::cyan, juce::Justification::centredLeft);
    g.setFont (boldFont (13.0f));
    const juce::String help = "1. Pick a MODULE on the left.\n2. Choose an EFFECT from its list.\n3. Light the power button.\n4. Shape it with the knobs.\n\nOr click the preset bar for a\nready-made chain. Every knob\ncan be automated in FL.";
    g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawFittedText (help, { 765, 402, 220, 150 }, juce::Justification::topLeft, 10);
    g.setColour (juce::Colours::white.withAlpha (0.92f)); g.drawFittedText (help, { 764, 400, 220, 150 }, juce::Justification::topLeft, 10);

    // signal chain
    shadowText ("SIGNAL CHAIN", { 262, 474, 300, 18 }, 13.0f, VfLook::cyan, juce::Justification::centredLeft);
    const bool spaceFirst = proc.apvts.getRawParameterValue ("order")->load() > 0.5f;
    const int* order = spaceFirst ? Engine::kSpaceOrder : Engine::kStdOrder;
    float x = 262.0f, y = 498.0f;
    g.setFont (boldFont (12.5f));
    int shown = 0;
    for (int i = 0; i < 15; ++i)
    {
        const int m = order[i];
        if (proc.apvts.getRawParameterValue (VocalFilterProcessor::pid (m, "on"))->load() < 0.5f) continue;
        const juce::String s = U8 (cat::kModules[m].types[proc.moduleType (m)].name);
        const float w = juce::jmin (480.0f, juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), s) + 18.0f);
        if (x + w > 748.0f) { x = 262.0f; y += 26.0f; }
        if (y > 580.0f) break;
        const juce::Rectangle<float> pill (x, y, w, 21.0f);
        g.setColour ((m == selected ? VfLook::pink : VfLook::cyan).withAlpha (0.22f)); g.fillRoundedRectangle (pill, 10.0f);
        g.setColour (m == selected ? VfLook::pink : VfLook::cyan); g.drawRoundedRectangle (pill, 10.0f, 1.2f);
        g.setColour (juce::Colours::white); g.drawText (s, pill, juce::Justification::centred);
        x += w + 6.0f; ++shown;
    }
    if (shown == 0) shadowText ("No modules on: the plugin passes audio through untouched.", { 262, 498, 486, 20 }, 13.0f, juce::Colours::white.withAlpha (0.8f), juce::Justification::centredLeft);

    shadowText (juce::String::fromUTF8 ("\xc2\xa9 2026 Danvion Michael Grant \xe2\x80\x94 all rights reserved"), { 0, kH - 24, kW, 20 }, 12.0f,
                juce::Colours::white.withAlpha (0.85f), juce::Justification::centred);
}
