#pragma once
#include "Processor.h"

/** Colours for one rig. Ember is painted enamel, Girder is site steel, Fathom is a boat at dusk. */
struct Theme
{
    juce::Colour ground, panel, edge, ink, faint, accent, knob, pointer, well;
    int knobSides; // 0 draws a round knob
    int rig;
};
const Theme& themeFor (int rig);

/** How the interface adapts to the device. Set before an editor is created; the desktop app leaves both off. */
struct Layout
{
    static inline bool touch = false;   // finger-sized menus, values shown above the finger
    static inline bool compact = false; // phone: one page at a time, bigger controls
};

enum class Face { body, bodyBold, narrow, narrowBold };
juce::Font uiFont (Face, float height);

class Look final : public juce::LookAndFeel_V4
{
public:
    Look();
    void setTheme (const Theme&);
    const Theme& theme() const { return *current; }
    static const Theme& of (const juce::Component& c);

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    juce::Font getPopupMenuFont() override                                { return uiFont (Face::body, 16); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override        { return uiFont (Face::narrowBold, 15); }
    void getIdealPopupMenuItemSize (const juce::String&, bool separator, int standardHeight, int& w, int& h) override;
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
private:
    const Theme* current;
};

/** Knob or fader with its label. The label shows the value while you touch it. */
class Control final : public juce::Component
{
public:
    Control (juce::RangedAudioParameter&, const juce::String& label, juce::Slider::SliderStyle = juce::Slider::RotaryHorizontalVerticalDrag);
    void resized() override;
    void paint (juce::Graphics&) override;
    void parentHierarchyChanged() override;
    /** Switches to the realistic knob of the visual interface, with labels in this colour. */
    void makeHardware (juce::Colour ink);
private:
    struct Pot final : juce::Slider
    {
        std::function<void()> touched;
        void mouseEnter (const juce::MouseEvent& e) override { Slider::mouseEnter (e); touched(); }
        void mouseExit (const juce::MouseEvent& e) override  { Slider::mouseExit (e); touched(); }
        void mouseUp (const juce::MouseEvent& e) override    { Slider::mouseUp (e); touched(); }
    };
    juce::String label;
    std::optional<juce::Colour> ink;
    Pot pot;
    std::unique_ptr<juce::SliderParameterAttachment> link;
};

/** On/off lamp bound to a parameter. */
class Lamp final : public juce::Button
{
public:
    Lamp (juce::RangedAudioParameter&, const juce::String& name, bool showText);
    void paintButton (juce::Graphics&, bool, bool) override;
private:
    bool text;
    std::unique_ptr<juce::ButtonParameterAttachment> link;
};

/** Row or column of mutually exclusive options. */
class Picker final : public juce::Component
{
public:
    Picker (juce::RangedAudioParameter&, juce::StringArray names, juce::StringArray notes = {}, bool vertical = false);
    void resized() override;
private:
    struct Option final : juce::Button
    {
        Option (const juce::String& n, const juce::String& note_) : Button (n), note (note_) {}
        void paintButton (juce::Graphics&, bool, bool) override;
        juce::String note;
    };
    juce::OwnedArray<Option> options;
    bool vertical;
    juce::ParameterAttachment link;
};

/** The two microphones in front of the speaker: across is centre to edge, up is distance. */
class MicPad final : public juce::Component, public juce::SettableTooltipClient
{
public:
    MicPad (Processor&, int rig);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    juce::Rectangle<float> field() const;
    juce::Point<float> spot (int mic) const;
    float value[4] {};
    std::vector<std::unique_ptr<juce::ParameterAttachment>> links;
    int held = -1;
};

/** Button that shows a choice and opens a menu to change it. */
class Chooser final : public juce::TextButton
{
public:
    Chooser (juce::RangedAudioParameter&, juce::StringArray names);
private:
    juce::StringArray names;
    int current = 0;
    juce::ParameterAttachment link;
};

/** Menu options for this app: menus stay inside the window on touch screens. */
juce::PopupMenu::Options menuFor (juce::Component& target);

/** Loads or removes the user's own cabinet impulse response. */
class IrPicker final : public juce::Component
{
public:
    IrPicker (Processor&, int rig, std::function<void (juce::String)> report);
    void refresh();
    bool loaded() const { return shown != juce::File(); }
    void resized() override;
    std::function<void()> onChange;
private:
    Processor& proc;
    const int rig;
    std::function<void (juce::String)> say;
    juce::TextButton load { "Load IR..." }, clear { "Remove" };
    juce::File shown;
    std::unique_ptr<juce::FileChooser> chooser;
};

/** One of the two interchangeable interfaces for a rig. */
struct RigView : juce::Component
{
    virtual void tick() = 0; // 30 times a second
};

/** Horizontal level bar in dBFS. */
class Meter final : public juce::Component
{
public:
    void push (float peak);
    void paint (juce::Graphics&) override;
private:
    float level = -60, hold = -60;
    int age = 0;
};
