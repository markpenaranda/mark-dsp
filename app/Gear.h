#pragma once
#include "Widgets.h"

/** Everything that looks like hardware is drawn here, in code. Ember is enamelled stoveware
    with embers glowing through cut-outs; Girder is cut plate, bolts and tread steel; Fathom is
    lacquer, teak and portholes. */
namespace gear
{
enum class Motif { louvres, flame, bellows, sticks, clamp, wedges, rivets, saw, weights, fish, wave, barnacle };

struct Finish
{
    juce::Colour paint, ink;
    Motif motif;
};

/** Where the controls sit on a pedal, relative to its body. */
struct PedalLayout
{
    std::vector<juce::Rectangle<int>> knobs;
    juce::Rectangle<int> footswitch;
};

Finish pedalFinish (int rig, int onParam);
PedalLayout pedalLayout (int rig, juce::Rectangle<int> body, int numKnobs);
void drawPedal (juce::Graphics&, int rig, juce::Rectangle<float> body, const Finish&, const juce::String& name, const juce::String& role, bool on);

void drawStage (juce::Graphics&, int rig, juce::Rectangle<float>);
void drawCable (juce::Graphics&, int rig, juce::Point<float> from, juce::Point<float> to);
void drawPlate (juce::Graphics&, int rig, juce::Rectangle<float>); // panel for rack-style units
juce::Rectangle<int> ampPanel (juce::Rectangle<int> amp);           // strip that holds the knobs
void drawAmp (juce::Graphics&, int rig, int model, juce::Rectangle<float>, const juce::String& name);
/** The speaker the microphones point at. */
juce::Rectangle<float> mainSpeaker (int rig, int model, juce::Rectangle<float> cab);
void drawCab (juce::Graphics&, int rig, int model, juce::Rectangle<float>);
void drawMic (juce::Graphics&, int which, int type, juce::Point<float> tip, float distance, bool held, bool on);
/** Rocker pedal seen from the side. travel: 0 heel down to 1 toe down. */
void drawRocker (juce::Graphics&, int rig, juce::Rectangle<float>, float travel, bool on);
void drawKnob (juce::Graphics&, int rig, juce::Point<float> centre, float radius, float angle, bool hot);

enum class Page { wah, pedals, amp, cab, eq, effects };
constexpr int numPages = 6;
void drawPageIcon (juce::Graphics&, Page, juce::Rectangle<float>, juce::Colour);
} // namespace gear
