#pragma once
// Speaker cabinet simulation. The impulse responses are synthesised from a model, not captured from hardware.
#include "Dsp.h"
#include "Params.h"
#include <atomic>
#include <memory>

namespace mdsp
{
struct IrSet { std::vector<float> l, r; };

/** Builds the stereo response for the cabinet and microphone settings. Allocates: call off the audio thread. */
std::unique_ptr<IrSet> designCab (int rig, const RigValues& v, double fs);

/** Converts a loaded impulse response to the running sample rate, trims, fades and level-matches it. */
std::unique_ptr<IrSet> conditionIr (const std::vector<float>& l, const std::vector<float>& r, double sourceRate, double fs);

/** Zero-latency direct convolution, mono in and stereo out, with click-free response changes. */
class CabConvolver
{
public:
    ~CabConvolver();
    void prepare (double fs);
    void reset();
    void publish (std::unique_ptr<IrSet> next); // any non-audio thread, one at a time
    void process (const float* in, float* l, float* r, int n);

private:
    static float dot (const float* a, const float* b, int n);
    std::unique_ptr<IrSet> current, incoming;
    std::atomic<IrSet*> pending { nullptr }, retired { nullptr };
    std::vector<float> history;
    int size = 0, pos = 0;
    float fade = 0, fadeStep = 0.001f;
};
} // namespace mdsp
