#include "PluginEditor.h"
#include "BinaryData.h"

namespace ovni
{
using juce::Colour; using juce::Graphics; using juce::Rectangle;

static juce::Font F (float h, bool bold = true) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }

juce::Font titleFont (float height)
{
    static juce::Typeface::Ptr tf = juce::Typeface::createSystemTypefaceFor (OvniVoxData::BlackOpsOneRegular_ttf, (size_t) OvniVoxData::BlackOpsOneRegular_ttfSize);
    if (tf == nullptr) return F (height);
    return juce::Font (juce::FontOptions (tf).withHeight (height));
}

static void glowText (Graphics& g, const juce::String& t, Rectangle<float> r, float size, juce::Justification j, Colour c, float glow = 1.f)
{
    g.setFont (F (size));
    for (int i = 3; i >= 1; --i) { g.setColour (c.withAlpha (0.06f * glow * (4 - i))); for (float dx = -i; dx <= i; dx += i) for (float dy = -i; dy <= i; dy += i) g.drawText (t, r.translated (dx, dy), j, false); }
    g.setColour (c); g.drawText (t, r, j, false);
}

//==============================================================================
OvniLookAndFeel::OvniLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, Col::panel2); setColour (juce::ComboBox::textColourId, Col::plut);
    setColour (juce::ComboBox::outlineColourId, Col::edge); setColour (juce::ComboBox::arrowColourId, Col::plut);
    setColour (juce::PopupMenu::backgroundColourId, Col::panel); setColour (juce::PopupMenu::textColourId, Col::light);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Col::plutDim); setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
    setColour (juce::TextEditor::backgroundColourId, Col::bg); setColour (juce::TextEditor::textColourId, Col::plut);
    setColour (juce::TextEditor::outlineColourId, Col::edge); setColour (juce::TextEditor::focusedOutlineColourId, Col::plut);
    setColour (juce::TextEditor::highlightColourId, Col::plutDim); setColour (juce::TextEditor::highlightedTextColourId, juce::Colours::black);
    setColour (juce::CaretComponent::caretColourId, Col::plut);
    setColour (juce::Label::textColourId, Col::gray);
    setColour (juce::Slider::textBoxTextColourId, Col::light); setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
}

juce::Label* OvniLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (F (11.f)); l->setColour (juce::Label::textColourId, Col::light); l->setJustificationType (juce::Justification::centred);
    return l;
}

void OvniLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const float d = (float) std::min (w, h) - 6.f; const float cx = x + w * 0.5f, cy = y + h * 0.5f, r = d * 0.5f;
    const float ang = a0 + pos * (a1 - a0);
    const bool on = s.isEnabled();
    // disque
    g.setGradientFill (juce::ColourGradient (Colour (0xff2a302a), cx, cy - r, Colour (0xff0e110e), cx, cy + r, false));
    g.fillEllipse (cx - r * 0.78f, cy - r * 0.78f, r * 1.56f, r * 1.56f);
    g.setColour (Col::edge); g.drawEllipse (cx - r * 0.78f, cy - r * 0.78f, r * 1.56f, r * 1.56f, 1.2f);
    // piste
    juce::Path track; track.addCentredArc (cx, cy, r - 1.5f, r - 1.5f, 0, a0, a1, true);
    g.setColour (Colour (0xff262c26)); g.strokePath (track, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // arc valeur + lueur
    const float zero = s.getMinimum() < 0 && s.getMaximum() > 0 ? (float) s.valueToProportionOfLength (0.0) : 0.f;
    const float aZero = a0 + zero * (a1 - a0);
    juce::Path val; val.addCentredArc (cx, cy, r - 1.5f, r - 1.5f, 0, std::min (aZero, ang), std::max (aZero, ang), true);
    if (on)
    {
        g.setColour (Col::plut.withAlpha (0.16f)); g.strokePath (val, juce::PathStrokeType (8.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (Col::plut.withAlpha (0.30f)); g.strokePath (val, juce::PathStrokeType (5.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (Col::plut); g.strokePath (val, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    // aiguille
    juce::Path p; p.addRoundedRectangle (-1.4f, -r * 0.74f, 2.8f, r * 0.42f, 1.2f);
    g.setColour (Col::light); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
}

void OvniLookAndFeel::drawButtonBackground (Graphics& g, juce::Button& b, const Colour&, bool hover, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    g.setColour (on ? Col::plut.withAlpha (0.16f) : (hover ? Col::panel2.brighter (0.1f) : Col::panel2));
    g.fillRoundedRectangle (r, 4.f);
    if (on) { g.setColour (Col::plut.withAlpha (0.14f)); g.drawRoundedRectangle (r.expanded (1.5f), 5.f, 3.f); }
    g.setColour (on ? Col::plut : (down ? Col::gray : Col::edge)); g.drawRoundedRectangle (r, 4.f, on ? 1.4f : 1.f);
}

void OvniLookAndFeel::drawButtonText (Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool big = b.getProperties().contains ("ovniBig");
    g.setFont (big ? titleFont (17.f) : F (b.getWidth() < 78 && b.getButtonText().length() > 6 ? 10.5f : 12.f)); g.setColour (b.getToggleState() ? Col::plut : Col::gray);
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, true);
}

void OvniLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (Col::panel2); g.fillRoundedRectangle (r, 4.f);
    g.setColour (box.hasKeyboardFocus (true) ? Col::plut : Col::edge); g.drawRoundedRectangle (r, 4.f, 1.f);
    juce::Path p; const float ax = w - 14.f, ay = h * 0.5f;
    p.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (Col::plut); g.fillPath (p);
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& apvts, const char* id, const juce::String& name)
{
    label.setText (name, juce::dontSendNotification); label.setJustificationType (juce::Justification::centred);
    label.setFont (F (10.f)); label.setColour (juce::Label::textColourId, Col::gray); label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label); addAndMakeVisible (s);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 14);
    s.setMouseDragSensitivity (180);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, id, s);
}
void Knob::resized() { label.setBounds (0, 0, getWidth(), 12); s.setBounds (0, 12, getWidth(), getHeight() - 12); }

ChoiceButtons::ChoiceButtons (juce::AudioProcessorValueTreeState& apvts, const char* id, juce::StringArray names, int off) : offset (off)
{
    param = apvts.getParameter (id);
    for (int i = 0; i < names.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (names[i]));
        b->setClickingTogglesState (false);
        b->onClick = [this, i] { if (att) att->setValueAsCompleteGesture ((float) (i + offset)); };
        addAndMakeVisible (b);
    }
    att = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v) { for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState (i + offset == (int) std::lround (v), juce::dontSendNotification); });
    att->sendInitialUpdate();
}
void ChoiceButtons::setNames (const juce::StringArray& names)
{
    for (int i = 0; i < buttons.size() && i < names.size(); ++i) buttons[i]->setButtonText (names[i]);
}
void ChoiceButtons::resized()
{
    const int n = buttons.size(); if (n == 0) return; const int gap = big ? 6 : 4;
    for (auto* b : buttons) if (big) b->getProperties().set ("ovniBig", true);
    const int R = std::max (1, rows), perRow = (n + R - 1) / R, h = (getHeight() - gap * (R - 1)) / R;
    for (int r = 0; r < R; ++r)
    {
        const int a = r * perRow, b = std::min (n, a + perRow), k = b - a; if (k <= 0) break;
        const int w = (getWidth() - gap * (perRow - 1)) / perRow;
        for (int i = 0; i < k; ++i) buttons[a + i]->setBounds (i * (w + gap), r * (h + gap), i == perRow - 1 ? getWidth() - i * (w + gap) : w, h);
    }
}

//==============================================================================
SliceView::SliceView (OvniVoxProcessor& p) : proc (p) { startTimerHz (30); }

void SliceView::timerCallback()
{
    if (proc.getVocalRevision() != rev) { v = proc.getVocal(); rev = proc.getVocalRevision(); peaksWidth = -1; if (selected >= (v ? (int) v->slices.size() : 0)) selected = -1; repaint(); return; }
    const int pl = proc.playingSlice.load(); const float pp = proc.phrasePos.load(); const auto st = proc.getEngineStatus();
    if (pl != lastPlay || std::fabs (pp - lastPos) > 0.0005f || st != lastStatus || proc.generating.load() != lastBusy) { lastPlay = pl; lastPos = pp; lastStatus = st; lastBusy = proc.generating.load(); repaint(); }
}

void SliceView::rebuildPeaks()
{
    peaksWidth = getWidth(); peaks.assign ((size_t) std::max (1, peaksWidth), { 0.f, 0.f });
    if (! v || v->audio.empty()) return;
    const auto& a = v->audio; const double per = (double) a.size() / peaksWidth;
    for (int x = 0; x < peaksWidth; ++x)
    {
        size_t i0 = (size_t) (x * per), i1 = std::min (a.size(), (size_t) ((x + 1) * per) + 1); float mn = 0, mx = 0;
        for (size_t i = i0; i < i1; ++i) { mn = std::min (mn, a[i]); mx = std::max (mx, a[i]); }
        peaks[(size_t) x] = { mn, mx };
    }
}

void SliceView::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (Colour (0xff080a08)); g.fillRoundedRectangle (b, 5.f);
    if (peaksWidth != getWidth()) rebuildPeaks();
    const auto status = proc.getEngineStatus();
    const bool busy = proc.generating.load();
    if (! v || v->audio.empty())
    {
        juce::String msg = busy ? status : (v && ! v->error.empty() ? juce::String::fromUTF8 (v->error.c_str()) : juce::String ("ECRIS UN TEXTE"));
        glowText (g, msg, b.reduced (10, 0), msg.length() > 50 ? 12.f : 15.f, juce::Justification::centred, Col::plut, 0.7f);
        return;
    }

    const float W = b.getWidth(), H = b.getHeight(); const double N = (double) v->audio.size();
    const float top = 16.f, bot = H - 20.f, mid = (top + bot) * 0.5f, amp = (bot - top) * 0.5f;
    const double stepPx = v->stepSamples / N * W;
    for (int s = 0; s <= v->totalSteps; ++s)
    {
        float x = (float) (s * stepPx); const bool bar = s % 16 == 0, beat = s % 4 == 0;
        g.setColour (Colour (bar ? 0x40ffffff : beat ? 0x1effffff : 0x0cffffff)); g.drawVerticalLine ((int) x, top, bot);
    }
    for (size_t i = 0; i < v->slices.size(); ++i)
    {
        const auto& sl = v->slices[i];
        const float x0 = (float) (sl.start / N * W), x1 = (float) (sl.end / N * W);
        const bool playing = (int) i == proc.playingSlice.load(), sel = (int) i == selected;
        if (i % 2 == 0) { g.setColour (Colour (0x0cffffff)); g.fillRect (x0, top, x1 - x0, bot - top); }
        if (playing) { g.setColour (Col::plut.withAlpha (0.20f)); g.fillRect (x0, top, x1 - x0, bot - top); }
        if (sel) { g.setColour (Col::plut.withAlpha (0.10f)); g.fillRect (x0, top, x1 - x0, bot - top); g.setColour (Col::plut); g.drawRect (x0, top, x1 - x0, bot - top, 1.2f); }
        g.setColour (Col::plut.withAlpha (0.55f)); g.drawVerticalLine ((int) x0, top, bot);
        g.setColour (sel || playing ? Col::plut : Col::gray); g.setFont (F (9.5f));
        if (x1 - x0 > 14) { g.drawText (juce::String ((int) i + 1), (int) x0 + 2, 1, (int) (x1 - x0) - 2, 13, juce::Justification::left, false);
                            g.drawText (juce::String::fromUTF8 (sl.label.c_str()), (int) x0 + 1, (int) bot + 3, (int) (x1 - x0) - 1, 14, juce::Justification::left, true); }
    }
    juce::Path wf; const int pw = std::min ((int) W, (int) peaks.size());
    for (int x = 0; x < pw; ++x) wf.addRectangle ((float) x, mid - peaks[(size_t) x].second * amp, 1.f, std::max (1.f, (peaks[(size_t) x].second - peaks[(size_t) x].first) * amp));
    g.setColour (Col::plut.withAlpha (0.85f)); g.fillPath (wf);
    if (v->dropStep >= 0)
    {
        const float x = (float) (v->dropStep * stepPx);
        g.setColour (Col::drop.withAlpha (0.10f)); g.fillRect (x, top, W - x, bot - top);
        g.setColour (Col::drop); g.fillRect (x - 1.f, top, 2.f, bot - top);
        g.setFont (F (10.f)); g.drawText ("DROP", (int) x + 4, (int) top + 1, 50, 12, juce::Justification::left, false);
    }
    const float pp = proc.phrasePos.load();
    if (pp >= 0.f) { g.setColour (juce::Colours::white); g.fillRect (pp * W - 0.5f, top, 1.5f, bot - top); }
    if (busy || v->preview) { g.setColour (Col::plut); g.setFont (F (10.f)); g.drawText (v->preview ? juce::String ("APERCU RAPIDE - FINITION STUDIO EN COURS") : status, b.reduced (8, 2), juce::Justification::topRight, false); }
}

void SliceView::mouseDown (const juce::MouseEvent& e)
{
    if (! v || v->audio.empty()) return; const double N = (double) v->audio.size(); const double smp = e.position.x / (double) getWidth() * N;
    for (size_t i = 0; i < v->slices.size(); ++i)
        if (smp >= v->slices[i].start && smp < v->slices[i].end) { selected = (int) i; proc.auditionRequest = (int) i; if (onSelect) onSelect ((int) i); repaint(); return; }
}

//==============================================================================
StepSequencer::StepSequencer (OvniVoxProcessor& p, SliceView& v) : proc (p), view (v) { startTimerHz (30); }

void StepSequencer::paint (Graphics& g)
{
    const int W = getWidth(), H = getHeight(); const float cw = (float) W / kSteps;
    const int patLen = std::array<int, 5> { 4, 6, 8, 12, 16 }[(size_t) juce::jlimit (0, 4, (int) std::lround (proc.apvts.getRawParameterValue (ID::patLen)->load()))];
    const int ps = proc.playingStep.load(); const int ns = sliceCount();
    auto v = proc.getVocal();
    for (int i = 0; i < kSteps; ++i)
    {
        const bool active = i < patLen; const float x = i * cw;
        auto cell = Rectangle<float> (x + 2, 2, cw - 4, (float) H - 4);
        const int sl = proc.stepSlice[(size_t) i].load();
        const float a = active ? 1.f : 0.3f;
        g.setColour ((i % 4 == 0 ? Colour (0xff1f261f) : Col::panel2).withAlpha (a)); g.fillRoundedRectangle (cell, 4.f);
        if (sl > 0) { g.setColour (Col::plut.withAlpha (0.16f * a)); g.fillRoundedRectangle (cell, 4.f); }
        if (i == ps) { g.setColour (juce::Colours::white.withAlpha (0.9f)); g.drawRoundedRectangle (cell.expanded (1), 4.f, 1.6f); }
        g.setColour ((sl > 0 ? Col::plut : Col::edge).withAlpha (a)); g.drawRoundedRectangle (cell, 4.f, sl > 0 ? 1.3f : 1.f);
        g.setFont (F (sl > 0 ? 17.f : 12.f)); g.setColour ((sl > 0 ? Col::plut : Col::gray).withAlpha (a));
        g.drawText (sl > 0 ? juce::String (sl) : juce::String (i + 1), cell.withTrimmedBottom (10), juce::Justification::centred, false);
        if (sl > 0 && ns > 0 && v && ! v->slices.empty()) { g.setFont (F (9.f)); g.setColour (Col::gray.withAlpha (a));
            g.drawText (juce::String::fromUTF8 (v->slices[(size_t) ((sl - 1) % v->slices.size())].label.c_str()), cell.withTrimmedTop (cell.getHeight() - 16).reduced (2, 0), juce::Justification::centred, true); }
    }
}

void StepSequencer::mouseDown (const juce::MouseEvent& e)
{
    const int i = juce::jlimit (0, kSteps - 1, (int) (e.position.x / ((float) getWidth() / kSteps)));
    if (e.mods.isRightButtonDown() || e.mods.isAltDown()) { proc.stepSlice[(size_t) i] = 0; repaint(); return; }
    const int sel = view.selected;
    if (sel >= 0) { const int val = sel + 1; proc.stepSlice[(size_t) i] = (proc.stepSlice[(size_t) i].load() == val) ? 0 : val; }
    else proc.stepSlice[(size_t) i] = proc.stepSlice[(size_t) i].load() > 0 ? 0 : 1;
    if (proc.stepSlice[(size_t) i].load() > 0) proc.auditionRequest = proc.stepSlice[(size_t) i].load() - 1;
    repaint();
}

void StepSequencer::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int i = juce::jlimit (0, kSteps - 1, (int) (e.position.x / ((float) getWidth() / kSteps))); const int ns = sliceCount(); if (ns == 0) return;
    int v = proc.stepSlice[(size_t) i].load() + (w.deltaY > 0 ? 1 : -1); v = (v % (ns + 1) + (ns + 1)) % (ns + 1);
    proc.stepSlice[(size_t) i] = v; if (v > 0) proc.auditionRequest = v - 1; repaint();
}

//==============================================================================
static juce::StringArray voiceNames (int lang, int gender)
{
    juce::StringArray a; for (int i = 0; i < kVoicesPerGender; ++i) { const auto& d = voiceDef (lang, gender, i); a.add (juce::String (d.name)); }
    return a;
}

void DragWavButton::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    dragging = true;
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("OVNI VOX").getChildFile (proc.suggestedFileName());
    if (proc.exportWav (f))
    {
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
        if (onMessage) onMessage ("WAV GLISSE : " + f.getFileName());
    }
    else if (onMessage) onMessage ("RIEN A GLISSER : ECRIS UN TEXTE");
}

OvniVoxUI::OvniVoxUI (OvniVoxProcessor& p)
    : proc (p),
      langBtn (p.apvts, ID::lang, { "FRANCAIS", "ENGLISH" }), genderBtn (p.apvts, ID::gender, { "FEMME", "HOMME" }),
      voiceBtn (p.apvts, ID::voiceIdx, voiceNames (0, 0), 1),
      qualityBtn (p.apvts, ID::quality, { "RAPIDE", "STUDIO", "ULTRA" }),
      vocalModeBtn (p.apvts, ID::vocalMode, { "VOCAL LOOP", "VOCAL PRE-DROP" }),
      loopBarsBtn (p.apvts, ID::loopBars, { "AUTO", "1 MESURE", "2 MESURES", "4 MESURES", "8 MESURES" }),
      flowBtn (p.apvts, ID::flow, { "1 LIGNE = 1 MESURE", "NATUREL", "CHOP 1/16", "CHOP 1/8", "CHOP 1/4" }),
      formBtn (p.apvts, ID::dropForm, { "ROLL", "COUPE", "HOOK + ROLL", "FIN AU DROP" }),
      buildBtn (p.apvts, ID::buildBars, { "2 MES.", "4 MES.", "8 MES." }),
      gapBtn (p.apvts, ID::dropGap, { "AUCUN", "1/16", "1/8", "1/4", "1/2" }),
      rollWordBtn (p.apvts, ID::rollWord, { "DERNIER MOT", "PREMIER MOT" }),
      modeBtn (p.apvts, ID::mode, { "PHRASE", "GROS BEAT" }),
      dragBtn (p), slicer (p), seq (p, slicer)
{
    text.setMultiLine (true, true); text.setReturnKeyStartsNewLine (true); text.setFont (F (15.f, false)); text.setText (proc.getText(), false);
    text.setIndents (8, 6); text.onTextChange = [this] { proc.setText (text.getText()); };
    addAndMakeVisible (text);
    vocalModeBtn.big = true; vocalModeBtn.rows = 2;
    for (auto* c : { &langBtn, &genderBtn, &voiceBtn, &qualityBtn, &vocalModeBtn, &loopBarsBtn, &flowBtn, &formBtn, &buildBtn, &gapBtn, &rollWordBtn, &modeBtn }) addAndMakeVisible (c);

    auto fillBox = [] (juce::ComboBox& b, juce::StringArray a) { b.addItemList (a, 1); b.setJustificationType (juce::Justification::centred); };
    fillBox (patLenBox, { "4", "6", "8", "12", "16" }); fillBox (stepDivBox, { "1/8", "1/16", "1/32" });
    for (int i = 0; i < OvniVoxProcessor::numPresets(); ++i) presetBox.addItem (OvniVoxProcessor::presetName (i), i + 1);
    presetBox.setText ("PATTERN...", juce::dontSendNotification); presetBox.setJustificationType (juce::Justification::centred);
    presetBox.onChange = [this] { proc.applyPreset (presetBox.getSelectedId() - 1); };
    for (auto* c : { &presetBox, &patLenBox, &stepDivBox }) addAndMakeVisible (c);
    aPatLen = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, ID::patLen, patLenBox);
    aStepDiv = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, ID::stepDiv, stepDivBox);

    for (auto* b : { &syncBtn, &punchBtn, &dropHitBtn }) { b->setClickingTogglesState (true); addAndMakeVisible (b); }
    aSync = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ID::syncHost, syncBtn);
    aPunch = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ID::punch, punchBtn);
    aDropHit = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ID::dropHit, dropHitBtn);
    regenBtn.onClick = [this] { proc.requestRegenerate(); }; randomBtn.onClick = [this] { proc.randomizePattern(); };
    exportBtn.onClick = [this]
    {
        auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("OVNI VOX").getChildFile (proc.suggestedFileName());
        if (proc.exportWav (f)) { flash ("WAV ENREGISTRE : Documents/OVNI VOX/" + f.getFileName()); f.revealToUser(); }
        else flash ("RIEN A EXPORTER : ECRIS UN TEXTE");
    };
    dragBtn.onMessage = [this] (const juce::String& m) { flash (m); };
    dragBtn.onClick = [this] { flash ("MAINTIENS LE CLIC ET GLISSE CE BOUTON DANS UNE PISTE DU DAW"); };
    playBtn.onClick = [this] { proc.requestPreview(); };
    for (auto* b : { &regenBtn, &randomBtn, &exportBtn, &playBtn, (juce::TextButton*) &dragBtn }) addAndMakeVisible (b);

    addKnob (ID::bpm, "BPM"); addKnob (ID::speed, "DEBIT"); addKnob (ID::swing, "SWING");
    addKnob (ID::vocalLevel, "VOCAL"); addKnob (ID::out, "SORTIE");
    addKnob (ID::gate, "GATE"); addKnob (ID::chance, "PROBA"); addKnob (ID::reverse, "REVERSE");

    addAndMakeVisible (slicer); addAndMakeVisible (seq);
    setSize (kBaseW, kBaseH);
    refreshVoiceNames(); refreshMode();
    startTimerHz (24);
}

Knob* OvniVoxUI::addKnob (const char* id, const juce::String& name)
{
    auto* k = knobs.add (new Knob (proc.apvts, id, name)); addAndMakeVisible (k); kmap[id] = k; return k;
}

void OvniVoxUI::refreshVoiceNames()
{
    const int lang = (int) proc.apvts.getRawParameterValue (ID::lang)->load(), gender = (int) proc.apvts.getRawParameterValue (ID::gender)->load();
    if (lang != lastLang || gender != lastGender) { lastLang = lang; lastGender = gender; voiceBtn.setNames (voiceNames (lang, gender)); repaint (rTextPanel); }
}

void OvniVoxUI::refreshMode()
{
    const int m = (int) std::lround (proc.apvts.getRawParameterValue (ID::vocalMode)->load());
    if (m == lastMode) return;
    lastMode = m;
    for (auto* c : { (juce::Component*) &loopBarsBtn, (juce::Component*) &flowBtn }) c->setVisible (m == kModeLoop);
    for (auto* c : { (juce::Component*) &formBtn, (juce::Component*) &buildBtn, (juce::Component*) &gapBtn, (juce::Component*) &dropHitBtn, (juce::Component*) &rollWordBtn }) c->setVisible (m == kModePreDrop);
    repaint (rModePanel);
}

void OvniVoxUI::timerCallback()
{
    glowPhase += 0.08f; repaint (0, 0, 110, 60);
    refreshVoiceNames(); refreshMode();
    const auto st = proc.getEngineStatus();
    if (st != lastStatus) { lastStatus = st; repaint (getWidth() - 340, 0, 340, 58); repaint (rVoiceInfo); }
    if (messageUntil != 0 && juce::Time::getMillisecondCounter() > messageUntil) { messageUntil = 0; message.clear(); repaint (rVoiceInfo); }
    { const juce::String pl = proc.isPreviewing() ? "STOP" : "ECOUTER"; if (playBtn.getButtonText() != pl) playBtn.setButtonText (pl); }
    static int tick = 0; if (++tick % 12 == 0) { repaint (rVoiceInfo); repaint (getWidth() - 340, 0, 340, 58); }
}

void OvniVoxUI::drawPanel (Graphics& g, Rectangle<int> r, const juce::String& title)
{
    auto f = r.toFloat();
    g.setColour (Col::panel); g.fillRoundedRectangle (f, 7.f);
    g.setColour (Col::edge); g.drawRoundedRectangle (f.reduced (0.5f), 7.f, 1.f);
    g.setColour (Col::plut); g.fillRect (f.getX() + 10, f.getY() + 8.f, 3.f, 11.f);
    g.setFont (F (11.f)); g.setColour (Col::light);
    g.drawText (title, (int) f.getX() + 18, (int) f.getY() + 5, r.getWidth() - 26, 16, juce::Justification::left, true);
}

// Tete d'alien (dessin vectoriel, repere 100 x 100)
void OvniVoxUI::drawLogo (Graphics& g, Rectangle<float> r)
{
    static const juce::Path head  = juce::Drawable::parseSVGPath ("M50 5 C76 5 92 21 92 40 C92 52 86 60 78 68 L60 88 C56 92.5 53 95 50 95 C47 95 44 92.5 40 88 L22 68 C14 60 8 52 8 40 C8 21 24 5 50 5 Z");
    static const juce::Path eyeL  = juce::Drawable::parseSVGPath ("M45 61 C40 62 30 60 23 52 C18 46 18 39 22 37 C28 35 38 41 44 49 C47 53 48 59 45 61 Z");
    static const juce::Path eyeR  = juce::Drawable::parseSVGPath ("M55 61 C60 62 70 60 77 52 C82 46 82 39 78 37 C72 35 62 41 56 49 C53 53 52 59 55 61 Z");
    const float s = std::min (r.getWidth(), r.getHeight()) / 100.f;
    const auto T = juce::AffineTransform::scale (s).translated (r.getCentreX() - 50.f * s, r.getCentreY() - 50.f * s);
    const float pulse = 0.6f + 0.4f * std::sin (glowPhase);
    // lueur
    for (int i = 3; i >= 1; --i) { g.setColour (Col::plut.withAlpha (0.07f * pulse)); g.strokePath (head, juce::PathStrokeType (2.4f + i * 3.f), T); }
    g.setGradientFill (juce::ColourGradient (Colour (0xff1f2d1f), r.getCentreX(), r.getY(), Colour (0xff0d140d), r.getCentreX(), r.getBottom(), false));
    g.fillPath (head, T);
    g.setColour (Col::plut); g.strokePath (head, juce::PathStrokeType (2.6f), T);
    for (auto* e : { &eyeL, &eyeR })
    {
        g.setColour (Col::plut.withAlpha (0.25f * pulse)); g.strokePath (*e, juce::PathStrokeType (4.f), T);
        g.setColour (juce::Colours::black); g.fillPath (*e, T);
        g.setColour (Col::plut); g.strokePath (*e, juce::PathStrokeType (1.6f), T);
    }
    // reflets dans les yeux
    g.setColour (Col::plut.withAlpha (0.55f + 0.45f * pulse));
    for (auto pt : { juce::Point<float> (29.f, 44.f), juce::Point<float> (71.f, 44.f) }) { auto q = pt.transformedBy (T); g.fillEllipse (q.x - 2.2f * s * 1.6f, q.y - 2.2f * s * 1.6f, 4.4f * s * 1.6f, 4.4f * s * 1.6f); }
    // narines + bouche
    g.setColour (Col::plut.withAlpha (0.8f));
    for (auto pt : { juce::Point<float> (47.f, 71.f), juce::Point<float> (53.f, 71.f) }) { auto q = pt.transformedBy (T); g.fillEllipse (q.x - 1.2f, q.y - 1.2f, 2.4f, 2.4f); }
    juce::Path mouth; mouth.startNewSubPath (44, 80); mouth.lineTo (56, 80);
    g.strokePath (mouth, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), T);
}

void OvniVoxUI::paint (Graphics& g)
{
    g.fillAll (Col::bg);
    g.setGradientFill (juce::ColourGradient (Colour (0xff131813), 0, 0, Col::bg, 0, 60, false)); g.fillRect (0, 0, getWidth(), 60);
    g.setColour (Col::plut.withAlpha (0.5f)); g.fillRect (0, 58, getWidth(), 1);
    drawLogo (g, { 18, 4, 50, 50 });
    {   // titre : police Black Ops One + lueur
        const juce::String t ("OVNI VOX"); const Rectangle<float> tr (80, 2, 360, 40);
        g.setFont (titleFont (36.f));
        for (int i = 3; i >= 1; --i) { g.setColour (Col::plut.withAlpha (0.06f * (4 - i))); for (float dx = (float) -i; dx <= i; dx += (float) i) for (float dy = (float) -i; dy <= i; dy += (float) i) g.drawText (t, tr.translated (dx, dy), juce::Justification::centredLeft, false); }
        g.setColour (Col::plut); g.drawText (t, tr, juce::Justification::centredLeft, false);
    }
    g.setFont (F (10.5f)); g.setColour (Col::gray); g.drawText ("VOCAL LOOPS  /  VOCAL PRE-DROP  /  FR - EN", 82, 40, 420, 14, juce::Justification::left, false);
    const double hb = proc.hostBpm.load();
    g.setFont (F (11.f)); g.setColour (Col::gray);
    g.drawText ("HOTE : " + (hb > 0 ? juce::String (hb, 1) + " BPM" : juce::String ("--")), getWidth() - 334, 14, 320, 14, juce::Justification::right, false);
    g.setColour (Col::plut); g.drawText (proc.getEngineStatus(), getWidth() - 334, 30, 320, 14, juce::Justification::right, true);

    drawPanel (g, rTextPanel, "TEXTE  >  VOIX   (1 ligne = 1 phrase, la derniere ligne = le hook)");
    drawPanel (g, rVoicePanel, "TEMPO  /  NIVEAUX  /  EXPORT");
    const bool drop = lastMode == kModePreDrop;
    drawPanel (g, rModePanel, drop ? "VOCAL PRE-DROP   (montee qui accelere jusqu'au drop, repere rouge dans le slicer)"
                                   : "VOCAL LOOP   (boucle calee sur les mesures, prete a tourner dans le DAW)");
    drawPanel (g, rSlicePanel, "SLICER   (clic = ecouter + choisir la tranche, puis clic sur une case du sequenceur)");
    drawPanel (g, rBeatPanel, "GROS BEAT   (clic = assigner / retirer, clic droit = vider, molette = changer de tranche)");

    {   // etiquettes des options du mode
        g.setFont (F (10.5f)); g.setColour (Col::gray);
        auto lab = [&] (const juce::String& s, juce::Component& c) { if (c.isVisible()) g.drawText (s, c.getX() - 76, c.getY(), 72, c.getHeight(), juce::Justification::right, false); };
        lab ("LONGUEUR", loopBarsBtn); lab ("PLACEMENT", flowBtn); lab ("FORME", formBtn); lab ("LONGUEUR", buildBtn); lab ("SILENCE", gapBtn);
    }

    // info voix choisie / messages
    if (message.isNotEmpty()) { g.setFont (F (10.5f)); g.setColour (Col::plut); g.drawText (message, rVoiceInfo, juce::Justification::left, true); return; }
    const int lang = (int) proc.apvts.getRawParameterValue (ID::lang)->load(), gender = (int) proc.apvts.getRawParameterValue (ID::gender)->load();
    const int vi = (int) proc.apvts.getRawParameterValue (ID::voiceIdx)->load() - 1;
    const auto& d = voiceDef (lang, gender, vi);
    static bool inst = false; static int instTick = 0;
    if (! inst && (instTick++ % 24) == 0) inst = TtsEngine::isModelInstalled();
    g.setFont (F (10.f, false)); g.setColour (inst ? Col::gray : Col::plut.withAlpha (0.8f));
    g.drawText (juce::String ("Voix ") + d.name + " (" + d.colour + ")  -  " + (inst ? juce::String ("studio 44,1 kHz, voix seche sans aucun effet") : juce::String ("telechargement auto au 1er usage (~400 Mo, 1 fois)"))
                + "   |   RAPIDE = plus vif, ULTRA = plus propre",
                rVoiceInfo, juce::Justification::left, true);
}

void OvniVoxUI::resized()
{
    const int m = 14; const int W = getWidth();
    rTextPanel = { m, 68, 590, 266 }; rVoicePanel = { m + 590 + 10, 68, W - 2 * m - 590 - 10, 266 };
    rModePanel = { m, 342, W - 2 * m, 108 };
    rSlicePanel = { m, 458, W - 2 * m, 148 };
    rBeatPanel = { m, 614, W - 2 * m, 140 };

    // texte + choix voix
    auto tp = rTextPanel.reduced (10, 0).withTrimmedTop (26);
    text.setBounds (tp.removeFromTop (110));
    tp.removeFromTop (7);
    auto row = tp.removeFromTop (24);
    langBtn.setBounds (row.removeFromLeft (164)); row.removeFromLeft (8);
    genderBtn.setBounds (row.removeFromLeft (128)); row.removeFromLeft (8);
    qualityBtn.setBounds (row.removeFromLeft (168)); row.removeFromLeft (8);
    regenBtn.setBounds (row);
    tp.removeFromTop (6);
    voiceBtn.rows = 2;
    voiceBtn.setBounds (tp.removeFromTop (52));
    tp.removeFromTop (4);
    rVoiceInfo = tp.removeFromTop (16);

    // tempo / niveaux / export
    auto vp = rVoicePanel.reduced (10, 0).withTrimmedTop (26);
    const int kw = vp.getWidth() / 3; const int kh = 84;
    const char* v1[] = { ID::bpm, ID::speed, ID::swing };
    for (int i = 0; i < 3; ++i) kmap[v1[i]]->setBounds (vp.getX() + i * kw + 4, vp.getY(), kw - 8, kh);
    {
        const int y = vp.getY() + kh + 6;
        kmap[ID::vocalLevel]->setBounds (vp.getX() + 4, y, kw - 8, kh);
        kmap[ID::out]->setBounds (vp.getX() + kw + 4, y, kw - 8, kh);
        const int bx = vp.getX() + 2 * kw + 4, bw = vp.getRight() - bx - 4;
        syncBtn.setBounds (bx, y + 14, bw, 26);
        punchBtn.setBounds (bx, y + 48, bw, 26);
    }
    {
        const int y = vp.getY() + 2 * kh + 16, w3 = vp.getWidth() / 3;
        playBtn.setBounds (vp.getX() + 4, y, w3 - 8, 30);
        exportBtn.setBounds (vp.getX() + w3 + 4, y, w3 - 8, 30);
        dragBtn.setBounds (vp.getX() + 2 * w3 + 4, y, vp.getRight() - (vp.getX() + 2 * w3) - 8, 30);
    }

    // mode vocal
    {
        auto mp = rModePanel.reduced (10, 0).withTrimmedTop (27).withTrimmedBottom (9);
        vocalModeBtn.setBounds (mp.removeFromLeft (216));
        mp.removeFromLeft (8 + 76);
        auto r1 = mp.removeFromTop (30); mp.removeFromTop (12); auto r2 = mp.removeFromTop (30);
        loopBarsBtn.setBounds (r1); flowBtn.setBounds (r2);
        auto a = r1; formBtn.setBounds (a.removeFromLeft (370)); a.removeFromLeft (84); buildBtn.setBounds (a);
        auto b = r2; gapBtn.setBounds (b.removeFromLeft (300)); b.removeFromLeft (10); dropHitBtn.setBounds (b.removeFromLeft (144)); b.removeFromLeft (10); rollWordBtn.setBounds (b);
    }
    slicer.setBounds (rSlicePanel.reduced (10, 0).withTrimmedTop (24).withTrimmedBottom (8));

    // gros beat
    auto bp = rBeatPanel.reduced (10, 0).withTrimmedTop (26);
    auto hr = bp.removeFromTop (24);
    modeBtn.setBounds (hr.removeFromLeft (180)); hr.removeFromLeft (8);
    presetBox.setBounds (hr.removeFromLeft (190)); hr.removeFromLeft (6);
    randomBtn.setBounds (hr.removeFromLeft (56)); hr.removeFromLeft (8);
    patLenBox.setBounds (hr.removeFromLeft (52)); hr.removeFromLeft (6);
    stepDivBox.setBounds (hr.removeFromLeft (64));
    bp.removeFromTop (6);
    auto kn = bp.removeFromRight (210);
    const int bw = kn.getWidth() / 3;
    const char* bk[] = { ID::gate, ID::chance, ID::reverse };
    for (int i = 0; i < 3; ++i) kmap[bk[i]]->setBounds (kn.getX() + i * bw + 1, kn.getY() - 30, bw - 2, 108);
    seq.setBounds (bp.withTrimmedRight (10).withTrimmedBottom (8));
}

//==============================================================================
OvniVoxEditor::OvniVoxEditor (OvniVoxProcessor& p) : juce::AudioProcessorEditor (&p), proc (p), ui (p)
{
    setLookAndFeel (&laf);
    ui.setLookAndFeel (&laf);
    addAndMakeVisible (ui);
    setResizable (true, true);
    setResizeLimits ((int) (kBaseW * 0.7), (int) (kBaseH * 0.7), (int) (kBaseW * 1.4), (int) (kBaseH * 1.4));
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) kBaseW / (double) kBaseH);
    const float s = juce::jlimit (0.7f, 1.4f, proc.uiScale.load());
    setSize ((int) std::lround (kBaseW * s), (int) std::lround (kBaseH * s));
}

OvniVoxEditor::~OvniVoxEditor() { ui.setLookAndFeel (nullptr); setLookAndFeel (nullptr); }

void OvniVoxEditor::resized()
{
    const float s = (float) getWidth() / (float) kBaseW;
    ui.setTransform (juce::AffineTransform::scale (s));
    ui.setBounds (0, 0, kBaseW, kBaseH);
    proc.uiScale = s;
}
} // namespace ovni
