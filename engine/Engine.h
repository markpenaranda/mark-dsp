#pragma once
#include "Amp.h"
#include "Cab.h"
#include "Effects.h"
#include "Params.h"
#include "Pedals.h"
#include <atomic>

namespace mdsp
{
constexpr int kTick = 32; // samples between control updates

/** One complete signal chain: pedals, amp, cabinet, EQ, delay, reverb. */
class Rig
{
public:
    explicit Rig (int rigId);
    void prepare (double fs);
    void reset();
    void snapTo (const RigValues& values);
    void setTarget (const RigValues& values) { target = values; }
    /** Mono in, stereo out, at most kTick samples. gate is the per-sample gate gain. */
    void process (const float* in, const float* gate, float* l, float* r, int n);
    CabConvolver cab;
    int latency() const { return over.latency(); }
    float wahTravel() const { return wah.travel(); }

private:
    void update (bool all);
    bool on (int p) const { return now[(size_t) p] > 1.0e-4f; }

    const int id;
    double fs = 48000;
    RigValues now {}, target {};
    std::array<bool, kNumRigParams> moved {};
    float glide = 0.1f, duck = 1;
    int model = 0, space = 0;
    std::array<bool, 10> asleep {};

    Wah wah;
    Compressor comp;
    TouchFilter filter;
    Boost boost;
    Overdrive drive;
    Distortion dist;
    Amp amp;
    Oversampler over;
    Tremolo trem;
    Chorus chorus;
    std::array<std::array<Biquad, 9>, 2> eq;
    Echo echo;
    Reverb reverb;
};

/** The whole processor: input, gate, the selected rig, doubler and output. */
class Engine
{
public:
    Engine();
    void prepare (double fs);
    void reset();
    double sampleRate() const { return fs; }

    // Set from the audio thread before process().
    void setRig (int rig, const RigValues& v)  { rigs[(size_t) rig].setTarget (v); }
    void setGlobals (const GlobalValues& v)    { globals = v; }
    void snap (const std::array<RigValues, kNumRigs>& r, const GlobalValues& g);

    void process (const float* in, float* l, float* r, int n);

    void publishIr (int rig, std::unique_ptr<IrSet> ir) { rigs[(size_t) rig].cab.publish (std::move (ir)); }
    int latency() const { return rigs[0].latency(); }

    // Meters: peak since last read.
    float takeInputPeak()  { return inPeak.exchange (0); }
    float takeOutputPeak() { return outPeak.exchange (0); }
    float wahTravel() const { return wahState.load(); } // 0 heel to 1 toe
    bool gateOpen() const  { return gateState.load() > 0.5f; }

    /** Copies the most recent input samples for the tuner. A torn read only costs one tuner frame. */
    void copyRecentInput (float* dest, int n) const;

private:
    double fs = 48000;
    std::array<Rig, kNumRigs> rigs;
    GlobalValues globals {};
    int active = 0;
    float duck = 1, duckStep = 0.01f, inGain = 1, outGain = 1, doubler = 0, smooth = 0.001f;
    Gate gate;
    Doubler dbl;
    OnePole dcIn;
    std::atomic<float> inPeak { 0 }, outPeak { 0 }, gateState { 0 }, wahState { 0 };
    std::vector<std::atomic<float>> recent;
    std::atomic<unsigned> recentPos { 0 };
};
} // namespace mdsp
