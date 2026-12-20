#pragma once
#include "JuceIncludes.h"
#include "PluginProcessor.h"

namespace ovni
{
namespace Col
{
    static const juce::Colour bg        (0xff0a0c0a);
    static const juce::Colour panel     (0xff141814);
    static const juce::Colour panel2    (0xff1b201b);
    static const juce::Colour edge      (0xff2c352c);
    static const juce::Colour gray      (0xff8a948a);
    static const juce::Colour light     (0xffd2dbd2);
    static const juce::Colour plut      (0xff39ff14);   // vert plutonium
    static const juce::Colour plutDim   (0xff1f8a0e);
    static const juce::Colour drop      (0xffff3b3b);   // repere du drop
}

static constexpr int kBaseW = 1000, kBaseH = 768;   // taille de reference de l'interface

// Police du titre (Black Ops One, SIL OFL 1.1, integree au plugin)
juce::Font titleFont (float height);

class OvniLookAndFeel : public juce::LookAndFeel_V4
{
public:
    OvniLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool hover, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool hover, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (juce::FontOptions (12.5f, juce::Font::bold)); }
    juce::Font getPopupMenuFont() override { return juce::Font (juce::FontOptions (13.0f, juce::Font::bold)); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (juce::FontOptions (11.5f, juce::Font::bold)); }
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

struct Knob : public juce::Component
{
    Knob (juce::AudioProcessorValueTreeState&, const char* id, const juce::String& name);
    void resized() override;
    juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

// Rangee de boutons exclusifs liee a un parametre (choix ou entier ; offset = valeur du 1er bouton)
struct ChoiceButtons : public juce::Component
{
    ChoiceButtons (juce::AudioProcessorValueTreeState&, const char* id, juce::StringArray names, int offset = 0);
    void resized() override;
    void setNames (const juce::StringArray& names);
    juce::OwnedArray<juce::TextButton> buttons;
    std::unique_ptr<juce::ParameterAttachment> att;
    juce::RangedAudioParameter* param = nullptr;
    int offset = 0, rows = 1;
    bool big = false;   // police du titre (choix du mode)
};

// Bouton a glisser directement dans la piste du DAW (le WAV est ecrit au moment du glisser)
struct DragWavButton : public juce::TextButton
{
    explicit DragWavButton (OvniVoxProcessor& p) : juce::TextButton ("GLISSER >"), proc (p) {}
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent& e) override { dragging = false; juce::TextButton::mouseUp (e); }
    std::function<void (const juce::String&)> onMessage;
private:
    OvniVoxProcessor& proc; bool dragging = false;
    void mouseDown (const juce::MouseEvent& e) override { dragging = false; juce::TextButton::mouseDown (e); }
};

class SliceView : public juce::Component, private juce::Timer
{
public:
    SliceView (OvniVoxProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void resized() override { peaksWidth = -1; }
    int selected = -1;
    std::function<void (int)> onSelect;
private:
    void timerCallback() override;
    void rebuildPeaks();
    OvniVoxProcessor& proc;
    std::shared_ptr<const Rendered> v;
    int rev = -1, peaksWidth = -1, lastPlay = -2; float lastPos = -2; juce::String lastStatus; bool lastBusy = false;
    std::vector<std::pair<float, float>> peaks;
};

class StepSequencer : public juce::Component, private juce::Timer
{
public:
    StepSequencer (OvniVoxProcessor&, SliceView&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    void timerCallback() override { repaint(); }
    int sliceCount() const { auto v = proc.getVocal(); return v ? (int) v->slices.size() : 0; }
    OvniVoxProcessor& proc; SliceView& view;
};

// Contenu de l'interface, dessine a la taille de reference puis mis a l'echelle
class OvniVoxUI : public juce::Component, private juce::Timer
{
public:
    explicit OvniVoxUI (OvniVoxProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void drawPanel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title);
    void drawLogo (juce::Graphics&, juce::Rectangle<float>);
    void refreshVoiceNames();
    void refreshMode();
    void flash (const juce::String& m) { message = m; messageUntil = juce::Time::getMillisecondCounter() + 4000; repaint(); }

    OvniVoxProcessor& proc;
    juce::TextEditor text;
    ChoiceButtons langBtn, genderBtn, voiceBtn, qualityBtn, vocalModeBtn, loopBarsBtn, flowBtn, formBtn, buildBtn, gapBtn, rollWordBtn, modeBtn;
    juce::ComboBox presetBox, patLenBox, stepDivBox;
    juce::TextButton regenBtn { "REGENERER" }, randomBtn { "ALEA" }, syncBtn { "SYNC HOTE" }, punchBtn { "ENERGIE FORTE" },
                     dropHitBtn { "MOT SUR LE DROP" }, exportBtn { "EXPORTER WAV" }, playBtn { "ECOUTER" };
    DragWavButton dragBtn;
    juce::OwnedArray<Knob> knobs;
    std::map<juce::String, Knob*> kmap;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> aPatLen, aStepDiv;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> aSync, aPunch, aDropHit;
    SliceView slicer; StepSequencer seq;
    juce::Rectangle<int> rTextPanel, rVoicePanel, rModePanel, rSlicePanel, rBeatPanel, rVoiceInfo, rModeHelp;
    Knob* addKnob (const char* id, const juce::String& name);
    float glowPhase = 0.f; int lastLang = -1, lastGender = -1, lastMode = -1;
    juce::String lastStatus, message; juce::uint32 messageUntil = 0;
};

class OvniVoxEditor : public juce::AudioProcessorEditor
{
public:
    explicit OvniVoxEditor (OvniVoxProcessor&);
    ~OvniVoxEditor() override;
    void resized() override;
private:
    OvniVoxProcessor& proc;
    OvniLookAndFeel laf;
    OvniVoxUI ui;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OvniVoxEditor)
};
} // namespace ovni
