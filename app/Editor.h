#pragma once
#include "Presets.h"
#include "Tuner.h"
#include "Widgets.h"

/** What the standalone app adds to the editor. A plugin host leaves it null. */
struct HostPanel
{
    virtual ~HostPanel() = default;
    virtual juce::String summary() const = 0;      // e.g. "Scarlett 2i2, 48 kHz, 5.1 ms"
    virtual juce::String muteReason() const = 0;   // shown while the input is muted for safety
    virtual void openSettings() = 0;
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (Processor&);
    ~Editor() override;
    void setHostPanel (HostPanel*);
    void showPage (int page); // of the visual interface
    void resized() override;
    void paint (juce::Graphics&) override;
    static constexpr int baseWidth = 1240, baseHeight = 826;

private:
    class Canvas;
    void timerCallback() override;
    Look look;
    std::unique_ptr<Canvas> canvas;
    juce::TooltipWindow tips { this, 700 };
    juce::ComponentBoundsConstrainer limits;
};
