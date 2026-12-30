#include "Presets.h"

using namespace mdsp;
using Change = std::pair<int, float>;

static Preset make (const char* name, int rig, std::initializer_list<Change> changes)
{
    Preset p { name, rig, rigDefaults (rig), {}, {} };
    for (auto& [param, value] : changes) p.values[(size_t) param] = value;
    return p;
}

const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> list {
        make ("Porch Light", Ember, {}),
        make ("Glass Morning", Ember, { { AmpModel, 0 }, { AmpLevel, 2.5f }, { AmpGain, 4 }, { AmpMid, 4 }, { AmpTreble, 6 }, { CompOn, 1 }, { CompSustain, 3.5f }, { ReverbType, 1 }, { ReverbDecay, 2.4f }, { ReverbMix, 24 } }),
        make ("Slow Burn Lead", Ember, { { AmpModel, 1 }, { AmpGain, 5.5f }, { AmpMid, 6.5f }, { DriveOn, 1 }, { DriveGain, 4 }, { DriveTone, 5.5f }, { DelayOn, 1 }, { DelayTime, 410 }, { DelayFeedback, 28 }, { DelayMix, 18 }, { ReverbMix, 20 } }),
        make ("Rubber Pocket", Ember, { { AmpModel, 0 }, { AmpGain, 4.5f }, { FilterOn, 1 }, { FilterSense, 6 }, { FilterRange, 5 }, { CompOn, 1 }, { CompSustain, 4 }, { ReverbMix, 10 } }),
        make ("Lantern Sway", Ember, { { AmpModel, 1 }, { AmpGain, 3.5f }, { ModOn, 1 }, { ModRate, 4.6f }, { ModDepth, 5 }, { ReverbType, 2 }, { ReverbDecay, 3.2f }, { ReverbMix, 28 } }),
        make ("Talking Kettle", Ember, { { AmpModel, 1 }, { AmpGain, 4.5f }, { WahOn, 1 }, { WahAuto, 1 }, { WahPosition, 1 }, { WahSense, 6 }, { ReverbMix, 12 } }),
        make ("Struck Match", Ember, { { AmpModel, 2 }, { AmpGain, 6 }, { AmpTreble, 5.5f }, { BoostOn, 1 }, { BoostLevel, 5 }, { ReverbMix, 12 } }),

        make ("Load Bearing", Girder, {}),
        make ("Cold Rolled", Girder, { { AmpModel, 1 }, { AmpGain, 6 }, { AmpMid, 6 }, { DriveGain, 0.5f }, { BoostOn, 1 }, { BoostLevel, 2 }, { BoostShape, 7 } }),
        make ("Drop Hammer", Girder, { { AmpGain, 5.5f }, { AmpBass, 6 }, { AmpMid, 4 }, { AmpDepth, 6 }, { BoostOn, 1 }, { BoostLevel, 0 }, { BoostShape, 6.5f }, { Eq3, -2.5f }, { Eq6, 2 }, { MicBLevel, -3 } }),
        make ("High Steel Solo", Girder, { { AmpGain, 6.5f }, { AmpMid, 6.5f }, { AmpPresence, 5.5f }, { DelayOn, 1 }, { DelayTime, 430 }, { DelayFeedback, 34 }, { DelayMix, 24 }, { ReverbOn, 1 }, { ReverbType, 2 }, { ReverbMix, 20 } }),
        make ("Clear Span", Girder, { { AmpModel, 0 }, { AmpGain, 4.5f }, { AmpLevel, 8 }, { DriveOn, 0 }, { CompOn, 1 }, { CompSustain, 5 }, { ModOn, 1 }, { ModDepth, 4 }, { DelayOn, 1 }, { DelayTime, 480 }, { DelayPingPong, 1 }, { ReverbOn, 1 }, { ReverbType, 2 }, { ReverbDecay, 3.5f }, { ReverbMix, 26 } }),
        make ("Rust Bucket", Girder, { { AmpModel, 1 }, { AmpGain, 4 }, { DriveOn, 0 }, { DistOn, 1 }, { DistGain, 6 }, { DistTone, 4.5f }, { AmpTreble, 4.5f } }),

        make ("Dockside", Fathom, {}),
        make ("Quick Fingers", Fathom, { { AmpModel, 0 }, { AmpGain, 4.5f }, { AmpMid, 6 }, { AmpTreble, 5.5f }, { CompSustain, 5 }, { CompAttack, 18 }, { MicBLevel, -4 }, { EqOn, 1 }, { Eq5, 2 }, { Eq3, -1.5f } }),
        make ("Pocket Quack", Fathom, { { AmpModel, 0 }, { FilterOn, 1 }, { FilterSense, 6 }, { FilterRange, 5.5f }, { FilterReso, 5 }, { CompSustain, 4 } }),
        make ("Warm Bilge", Fathom, { { AmpModel, 1 }, { AmpGain, 4.5f }, { AmpTreble, 3.5f }, { CabModel, 1 }, { MicBLevel, -14 } }),
        make ("Undertow", Fathom, { { AmpModel, 2 }, { AmpGain, 5.5f }, { DriveOn, 1 }, { DriveGain, 4 }, { CompSustain, 4 } }),
        make ("Night Ferry", Fathom, { { AmpModel, 1 }, { ModOn, 1 }, { ModDepth, 4 }, { ReverbOn, 1 }, { ReverbType, 1 }, { ReverbMix, 14 } }),
    };
    return list;
}

juce::File presetFolder()
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("Mark DSP").getChildFile ("Presets");
}

juce::File fileForPreset (const juce::String& name)
{
    return presetFolder().getChildFile (juce::File::createLegalFileName (name.trim()) + ".mdsp");
}

static bool readPreset (const juce::File& file, Preset& p)
{
    if (file.getSize() > 1 << 20) return false;
    const auto json = juce::JSON::parse (file);
    const auto rigKey = json["rig"].toString();
    p.rig = -1;
    for (int r = 0; r < kNumRigs; ++r) if (rigKey == rigInfo (r).key) p.rig = r;
    if (p.rig < 0) return false;
    p.name = file.getFileNameWithoutExtension();
    p.file = file;
    p.values = rigDefaults (p.rig);
    if (const auto* values = json["values"].getDynamicObject())
        for (int i = 0; i < kNumRigParams; ++i)
        {
            const auto& s = rigParam (i);
            if (! values->hasProperty (s.id)) continue;
            const float v = (float) (double) values->getProperty (s.id);
            if (std::isfinite (v)) p.values[(size_t) i] = juce::jlimit (s.min, s.max, v);
        }
    // Presets from 0.1 had one Width control where there are now two pans.
    if (const auto width = json["values"]["cab_width"]; ! width.isVoid())
    {
        const float w = juce::jlimit (0.0f, 100.0f, (float) (double) width);
        p.values[MicAPan] = -w;
        p.values[MicBPan] = w;
    }
    const auto ir = json["ir"].toString();
    if (juce::File::isAbsolutePath (ir)) p.ir = juce::File (ir);
    return true;
}

std::vector<Preset> userPresets()
{
    std::vector<Preset> list;
    auto files = presetFolder().findChildFiles (juce::File::findFiles, false, "*.mdsp");
    files.sort();
    for (auto& f : files) { Preset p; if (readPreset (f, p)) list.push_back (p); }
    return list;
}

juce::String savePreset (const Preset& p, bool overwrite)
{
    const auto file = fileForPreset (p.name);
    if (file.getFileNameWithoutExtension().isEmpty()) return "Give the preset a name first.";
    if (file.exists() && ! overwrite) return "A preset with that name already exists.";
    if (const auto r = presetFolder().createDirectory(); r.failed()) return r.getErrorMessage();

    auto* values = new juce::DynamicObject();
    for (int i = 0; i < kNumRigParams; ++i) values->setProperty (rigParam (i).id, p.values[(size_t) i]);
    auto* root = new juce::DynamicObject();
    root->setProperty ("rig", rigInfo (p.rig).key);
    root->setProperty ("values", juce::var (values));
    if (p.ir != juce::File()) root->setProperty ("ir", p.ir.getFullPathName());
    return file.replaceWithText (juce::JSON::toString (juce::var (root))) ? juce::String() : "The preset could not be written to disk.";
}

juce::String applyPreset (Processor& proc, const Preset& p)
{
    auto set = [] (juce::RangedAudioParameter& param, float value)
    {
        param.beginChangeGesture();
        param.setValueNotifyingHost (param.convertTo0to1 (value));
        param.endChangeGesture();
    };
    for (int i = 0; i < kNumRigParams; ++i) set (proc.rigParameter (p.rig, i), p.values[(size_t) i]);
    juce::String problem;
    if (p.ir == juce::File()) { if (proc.irFile (p.rig) != juce::File()) proc.clearIr (p.rig); }
    else if (proc.loadIr (p.rig, p.ir).isNotEmpty())
    {
        proc.clearIr (p.rig);
        problem = p.ir.getFileName() + " is missing, so the built-in cabinet is used.";
    }
    set (proc.globalParameter (RigSelect), (float) p.rig);
    return problem;
}
