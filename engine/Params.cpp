#include "Params.h"

namespace mdsp
{
static const std::array<ParamSpec, kNumRigParams> rigSpecs { {
    { "wah_on", "On", Kind::toggle, 0, 1, 0, 0 },
    { "wah_position", "Position", Kind::amount, 0, 10, 4, 0 },
    { "wah_auto", "Auto", Kind::toggle, 0, 1, 0, 0 },
    { "wah_sense", "Sensitivity", Kind::amount, 0, 10, 5, 0 },
    { "wah_attack", "Attack", Kind::millis, 1, 600, 20, 40 },
    { "wah_release", "Release", Kind::millis, 20, 1500, 180, 220 },

    { "comp_on", "On", Kind::toggle, 0, 1, 0, 0 },
    { "comp_sustain", "Sustain", Kind::amount, 0, 10, 4, 0 },
    { "comp_attack", "Attack", Kind::millis, 1, 60, 12, 12 },
    { "comp_level", "Level", Kind::decibels, -12, 12, 0, 0 },

    { "filter_on", "On", Kind::toggle, 0, 1, 0, 0 },
    { "filter_sense", "Sense", Kind::amount, 0, 10, 5, 0 },
    { "filter_range", "Range", Kind::amount, 0, 10, 5, 0 },
    { "filter_reso", "Peak", Kind::amount, 0, 10, 4, 0 },

    { "boost_on", "On", Kind::toggle, 0, 1, 0, 0 },
    { "boost_level", "Level", Kind::decibels, 0, 20, 6, 0 },
    { "boost_shape", "Shape", Kind::amount, 0, 10, 5, 0 },

    { "drive_on", "On", Kind::toggle, 0, 1, 0, 0 },
    { "drive_gain", "Drive", Kind::amount, 0, 10, 3, 0 },
    { "drive_tone", "Tone", Kind::amount, 0, 10, 5, 0 },
    { "drive_level", "Level", Kind::decibels, -24, 12, 0, 0 },

    { "dist_on", "On", Kind::toggle, 0, 1, 0, 0 },
    { "dist_gain", "Gain", Kind::amount, 0, 10, 5, 0 },
    { "dist_tone", "Tone", Kind::amount, 0, 10, 5, 0 },
    { "dist_level", "Level", Kind::decibels, -24, 12, -6, 0 },

    { "amp_model", "Model", Kind::choice, 0, 2, 0, 0 },
    { "amp_gain", "Gain", Kind::amount, 0, 10, 5, 0 },
    { "amp_bass", "Bass", Kind::amount, 0, 10, 5, 0 },
    { "amp_mid", "Mid", Kind::amount, 0, 10, 5, 0 },
    { "amp_treble", "Treble", Kind::amount, 0, 10, 5, 0 },
    { "amp_presence", "Presence", Kind::amount, 0, 10, 5, 0 },
    { "amp_depth", "Depth", Kind::amount, 0, 10, 4, 0 },
    { "amp_master", "Master", Kind::amount, 0, 10, 4, 0 },
    { "amp_level", "Level", Kind::decibels, -24, 12, 0, 0 },

    { "mod_on", "On", Kind::toggle, 0, 1, 0, 0 },
    { "mod_rate", "Rate", Kind::hertz, 0.1f, 10, 4, 2 },
    { "mod_depth", "Depth", Kind::amount, 0, 10, 4, 0 },

    { "cab_on", "On", Kind::toggle, 0, 1, 1, 0 },
    { "cab_model", "Cabinet", Kind::choice, 0, 1, 0, 0 },
    { "mic_a_on", "On", Kind::toggle, 0, 1, 1, 0 },
    { "mic_a_type", "Microphone", Kind::choice, 0, 3, 0, 0 },
    { "mic_a_pos", "Position", Kind::amount, 0, 10, 3, 0 },
    { "mic_a_dist", "Distance", Kind::amount, 0, 10, 2, 0 },
    { "mic_a_level", "Level", Kind::decibels, -40, 6, 0, -9 },
    { "mic_a_pan", "Pan", Kind::pan, -100, 100, -30, 0 },
    { "mic_a_phase", "Flip phase", Kind::toggle, 0, 1, 0, 0 },
    { "mic_b_on", "On", Kind::toggle, 0, 1, 1, 0 },
    { "mic_b_type", "Microphone", Kind::choice, 0, 3, 1, 0 },
    { "mic_b_pos", "Position", Kind::amount, 0, 10, 4, 0 },
    { "mic_b_dist", "Distance", Kind::amount, 0, 10, 3, 0 },
    { "mic_b_level", "Level", Kind::decibels, -40, 6, -6, -9 },
    { "mic_b_pan", "Pan", Kind::pan, -100, 100, 30, 0 },
    { "mic_b_phase", "Flip phase", Kind::toggle, 0, 1, 0, 0 },

    { "eq_on", "On", Kind::toggle, 0, 1, 0, 0 },
    { "eq_1", "1", Kind::decibels, -12, 12, 0, 0 },
    { "eq_2", "2", Kind::decibels, -12, 12, 0, 0 },
    { "eq_3", "3", Kind::decibels, -12, 12, 0, 0 },
    { "eq_4", "4", Kind::decibels, -12, 12, 0, 0 },
    { "eq_5", "5", Kind::decibels, -12, 12, 0, 0 },
    { "eq_6", "6", Kind::decibels, -12, 12, 0, 0 },
    { "eq_7", "7", Kind::decibels, -12, 12, 0, 0 },
    { "eq_lowcut", "Low cut", Kind::hertz, 20, 400, 40, 90 },
    { "eq_highcut", "High cut", Kind::hertz, 2000, 20000, 16000, 7500 },

    { "delay_on", "On", Kind::toggle, 0, 1, 0, 0 },
    { "delay_time", "Time", Kind::millis, 40, 1200, 380, 380 },
    { "delay_feedback", "Repeats", Kind::percent, 0, 95, 30, 0 },
    { "delay_tone", "Tone", Kind::amount, 0, 10, 5, 0 },
    { "delay_mix", "Mix", Kind::percent, 0, 100, 22, 0 },
    { "delay_pingpong", "Ping-pong", Kind::toggle, 0, 1, 0, 0 },

    { "reverb_on", "On", Kind::toggle, 0, 1, 1, 0 },
    { "reverb_type", "Space", Kind::choice, 0, 2, 0, 0 },
    { "reverb_decay", "Decay", Kind::seconds, 0.3f, 10, 1.8f, 2.2f },
    { "reverb_tone", "Tone", Kind::amount, 0, 10, 5, 0 },
    { "reverb_pre", "Pre-delay", Kind::millis, 0, 150, 12, 35 },
    { "reverb_mix", "Mix", Kind::percent, 0, 100, 18, 0 },
} };

static const std::array<ParamSpec, kNumGlobalParams> globalSpecs { {
    { "rig", "Rig", Kind::choice, 0, kNumRigs - 1, 0, 0 },
    { "input_gain", "Input", Kind::decibels, -24, 24, 0, 0 },
    { "gate_on", "Gate", Kind::toggle, 0, 1, 1, 0 },
    { "gate_threshold", "Threshold", Kind::decibels, -90, -20, -66, 0 },
    { "doubler_on", "Doubler", Kind::toggle, 0, 1, 0, 0 },
    { "doubler_width", "Width", Kind::percent, 0, 100, 60, 0 },
    { "output_gain", "Output", Kind::decibels, -36, 12, 0, 0 },
} };

static const std::array<RigInfo, kNumRigs> rigs { {
    { "ember", "Ember", "Clean to breaking up, follows your hands",
      { "Hearth", "Cinder", "Flare" },
      { "Open clean", "Edge of breakup", "Chiming crunch" },
      { "1x12 open back", "2x12 open back" },
      { 90, 200, 450, 1000, 2200, 4500, 8000 },
      "Damper", "Flicker", "Bellows", "Body", "Kindling", "", "Tremolo", true, false },
    { "girder", "Girder", "Tight, dense and fast under palm mutes",
      { "Truss", "Gantry", "Forge" },
      { "Stiff clean", "Dry crunch", "Modern lead" },
      { "4x12 closed back", "2x12 closed back" },
      { 65, 130, 320, 800, 1800, 4000, 7500 },
      "Clamp", "", "Shim", "Tighten", "Rivet", "Burr", "Chorus", false, true },
    { "fathom", "Fathom", "Bass: round, quick and punchy under the fingers",
      { "Buoy", "Keel", "Riptide" },
      { "Clear and snappy", "Warm and round", "Growl on solid lows" },
      { "4x10 sealed", "1x15 ported" },
      { 40, 80, 160, 400, 900, 2200, 5000 },
      "Ballast", "Gulper", "Swell", "Thump", "Barnacle", "", "Chorus", true, false },
} };

const ParamSpec& rigParam (int p)     { return rigSpecs[(size_t) p]; }
const ParamSpec& globalParam (int p)  { return globalSpecs[(size_t) p]; }
const RigInfo& rigInfo (int rig)      { return rigs[(size_t) rig]; }

const std::array<const char*, 3>& reverbTypes()
{
    static const std::array<const char*, 3> types { "Room", "Plate", "Hall" };
    return types;
}

const std::array<const char*, 4>& micTypes()
{
    static const std::array<const char*, 4> types { "Dynamic", "Ribbon", "Condenser", "Big dynamic" };
    return types;
}

float specDefault (int rig, int p)
{
    if (rig == Ember)
        switch (p)
        {
            case AmpModel: return 1;
            default: break;
        }
    if (rig == Girder)
        switch (p)
        {
            case AmpModel:     return 2;
            case DriveOn:      return 1;
            case DriveGain:    return 1.5f;
            case DriveTone:    return 6;
            case DriveLevel:   return 5;
            case ModRate:      return 0.7f;
            case EqOn:         return 1;
            case EqLowCut:     return 70;
            case EqHighCut:    return 11000;
            case ReverbOn:     return 0;
            default: break;
        }
    if (rig == Fathom)
        switch (p)
        {
            case CompOn:       return 1;
            case CompSustain:  return 3.5f;
            case CompAttack:   return 25;
            case AmpDepth:     return 4;
            case MicAType:     return 3; // big dynamic for the bottom, condenser for the string
            case MicBType:     return 2;
            case MicAPos:      return 3.5f;
            case MicBPos:      return 2.5f;
            case MicBLevel:    return -8;
            case MicAPan:      return 0; // bass stays in the middle
            case MicBPan:      return 0;
            case ModRate:      return 0.6f;
            case EqLowCut:     return 28;
            case ReverbOn:     return 0;
            case ReverbMix:    return 10;
            default: break;
        }
    return rigParam (p).def;
}

RigValues rigDefaults (int rig)
{
    RigValues v {};
    for (int p = 0; p < kNumRigParams; ++p) v[(size_t) p] = specDefault (rig, p);
    return v;
}

GlobalValues globalDefaults()
{
    GlobalValues v {};
    for (int p = 0; p < kNumGlobalParams; ++p) v[(size_t) p] = globalParam (p).def;
    return v;
}
} // namespace mdsp
