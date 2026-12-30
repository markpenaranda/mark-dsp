#pragma once
#include "Processor.h"

struct Preset
{
    juce::String name;
    int rig = 0;
    mdsp::RigValues values {};
    juce::File ir, file; // file is only set for the user's own presets
};

const std::vector<Preset>& factoryPresets();
juce::File presetFolder();
std::vector<Preset> userPresets();
/** Returns an error message, empty when saved. Never replaces a file unless overwrite is set. */
juce::String savePreset (const Preset&, bool overwrite);
juce::File fileForPreset (const juce::String& name);
/** Returns a message if something could not be restored, such as a missing impulse response. */
juce::String applyPreset (Processor&, const Preset&);
