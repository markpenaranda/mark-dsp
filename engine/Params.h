#pragma once
// One table describes every control. The app builds its parameters, knobs and presets from it.
#include <array>
#include <string>

namespace mdsp
{
enum Param : int
{
    WahOn, WahPosition, WahAuto, WahSense, WahAttack, WahRelease,
    CompOn, CompSustain, CompAttack, CompLevel,
    FilterOn, FilterSense, FilterRange, FilterReso,
    BoostOn, BoostLevel, BoostShape,
    DriveOn, DriveGain, DriveTone, DriveLevel,
    DistOn, DistGain, DistTone, DistLevel,
    AmpModel, AmpGain, AmpBass, AmpMid, AmpTreble, AmpPresence, AmpDepth, AmpMaster, AmpLevel,
    ModOn, ModRate, ModDepth,
    CabOn, CabModel,
    MicAOn, MicAType, MicAPos, MicADist, MicALevel, MicAPan, MicAPhase,
    MicBOn, MicBType, MicBPos, MicBDist, MicBLevel, MicBPan, MicBPhase,
    EqOn, Eq1, Eq2, Eq3, Eq4, Eq5, Eq6, Eq7, EqLowCut, EqHighCut,
    DelayOn, DelayTime, DelayFeedback, DelayTone, DelayMix, DelayPingPong,
    ReverbOn, ReverbType, ReverbDecay, ReverbTone, ReverbPre, ReverbMix,
    kNumRigParams
};

enum GlobalParam : int { RigSelect, InputGain, GateOn, GateThreshold, DoublerOn, DoublerWidth, OutputGain, kNumGlobalParams };

enum class Kind { toggle, choice, amount, decibels, millis, hertz, seconds, percent, pan };

struct ParamSpec
{
    const char* id;
    const char* label;
    Kind kind;
    float min, max, def;
    float skewCentre; // value at the middle of the knob, 0 for linear
};

constexpr int kNumRigs = 3;
enum RigId : int { Ember = 0, Girder = 1, Fathom = 2 };
constexpr int kMicStride = MicBOn - MicAOn; // add to a MicA parameter to get its MicB twin

/** Rounds and clamps a stored choice. */
inline int choiceIndex (float value, int count) { const int i = (int) (value + 0.5f); return i < 0 ? 0 : i >= count ? count - 1 : i; }

struct RigInfo
{
    const char* key;
    const char* name;
    const char* tagline;
    std::array<const char*, 3> amps;
    std::array<const char*, 3> ampNotes;
    std::array<const char*, 2> cabs;
    std::array<float, 7> eqFreqs;
    const char *comp, *filter, *boost, *boostShape, *drive, *dist, *mod;
    bool hasFilter, hasDist;
};

using RigValues = std::array<float, kNumRigParams>;
using GlobalValues = std::array<float, kNumGlobalParams>;

const ParamSpec& rigParam (int param);
const ParamSpec& globalParam (int param);
const RigInfo& rigInfo (int rig);
const std::array<const char*, 3>& reverbTypes();
const std::array<const char*, 4>& micTypes();

RigValues rigDefaults (int rig);
GlobalValues globalDefaults();
float specDefault (int rig, int param);
} // namespace mdsp
