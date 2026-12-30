#pragma once
#include "Widgets.h"

/** The visual interface: one page of drawn gear per part of the signal chain.
    page is shared with the caller so it survives rig changes. */
std::unique_ptr<RigView> createVisualView (Processor&, int rig, int& page, std::function<void (juce::String)> report);
