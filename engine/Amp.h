#pragma once
// Tube-style amplifier: cascaded gain stages, a passive tone stack and a sagging power stage.
#include "Dsp.h"

namespace mdsp
{
/** Component values for a treble/bass/mid passive network. */
struct ToneStackParts { double r1, r2, r3, r4, c1, c2, c3; };

/** Third order digital version of the classic passive tone network
    (transfer function after Yeh & Smith, "Discretization of the '59 Fender Bassman tone stack", 2006). */
class ToneStack
{
public:
    void reset() { z1 = z2 = z3 = 0; }

    void set (double fs, const ToneStackParts& p, double t, double m, double l)
    {
        const double R1 = p.r1, R2 = p.r2, R3 = p.r3, R4 = p.r4, C1 = p.c1, C2 = p.c2, C3 = p.c3;
        const double c123 = C1 * C2 * C3;
        const double b1 = t * C1 * R1 + m * C3 * R3 + l * (C1 * R2 + C2 * R2) + (C1 * R3 + C2 * R3);
        const double b2 = t * (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4) - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                        + m * (C1 * C3 * R1 * R3 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                        + l * (C1 * C2 * R1 * R2 + C1 * C2 * R2 * R4 + C1 * C3 * R2 * R4)
                        + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3)
                        + (C1 * C2 * R1 * R3 + C1 * C2 * R3 * R4 + C1 * C3 * R3 * R4);
        const double b3 = l * m * c123 * (R1 * R2 * R3 + R2 * R3 * R4) - m * m * c123 * (R1 * R3 * R3 + R3 * R3 * R4)
                        + m * c123 * (R1 * R3 * R3 + R3 * R3 * R4) + t * c123 * R1 * R3 * R4 - t * m * c123 * R1 * R3 * R4
                        + t * l * c123 * R1 * R2 * R4;
        const double a1 = (C1 * R1 + C1 * R3 + C2 * R3 + C2 * R4 + C3 * R4) + m * C3 * R3 + l * (C1 * R2 + C2 * R2);
        const double a2 = m * (C1 * C3 * R1 * R3 - C2 * C3 * R3 * R4 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                        + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3) - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                        + l * (C1 * C2 * R2 * R4 + C1 * C2 * R1 * R2 + C1 * C3 * R2 * R4 + C2 * C3 * R2 * R4)
                        + (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4 + C1 * C2 * R3 * R4 + C1 * C2 * R1 * R3 + C1 * C3 * R3 * R4 + C2 * C3 * R3 * R4);
        const double a3 = l * m * c123 * (R1 * R2 * R3 + R2 * R3 * R4) - m * m * c123 * (R1 * R3 * R3 + R3 * R3 * R4)
                        + m * c123 * (R3 * R3 * R4 + R1 * R3 * R3 - R1 * R3 * R4) + l * c123 * R1 * R2 * R4 + c123 * R1 * R3 * R4;

        const double c = 2 * fs, c2 = c * c, c3 = c2 * c;
        const double A0 = 1 + a1 * c + a2 * c2 + a3 * c3;
        B0 = (b1 * c + b2 * c2 + b3 * c3) / A0;
        B1 = (b1 * c - b2 * c2 - 3 * b3 * c3) / A0;
        B2 = (-b1 * c - b2 * c2 + 3 * b3 * c3) / A0;
        B3 = (-b1 * c + b2 * c2 - b3 * c3) / A0;
        A1 = (3 + a1 * c - a2 * c2 - 3 * a3 * c3) / A0;
        A2 = (3 - a1 * c - a2 * c2 + 3 * a3 * c3) / A0;
        A3 = (1 - a1 * c + a2 * c2 - a3 * c3) / A0;
    }

    float process (float x)
    {
        const double y = B0 * x + z1;
        z1 = B1 * x - A1 * y + z2;
        z2 = B2 * x - A2 * y + z3;
        z3 = B3 * x - A3 * y;
        return (float) y;
    }

private:
    double B0 = 1, B1 = 0, B2 = 0, B3 = 0, A1 = 0, A2 = 0, A3 = 0, z1 = 0, z2 = 0, z3 = 0;
};

struct StageVoice
{
    float gainDb;    // gain into the stage
    float couplingHz;// high pass before the stage
    float millerHz;  // low pass after the stage
    float asym;      // headroom ratio of the two halves, 1 is symmetric
    float bias;      // how far hard playing shifts the operating point
};

struct AmpVoice
{
    int stages;
    std::array<StageVoice, 4> stage;
    float gainRangeDb;     // how much the Gain knob removes at zero
    float brightHz, brightDb; // bright cap: strongest at low Gain settings
    int stackAfter;        // tone stack sits after this many stages
    ToneStackParts stack;
    float stackMakeupDb;
    float powerDriveDb, sag;
    float presenceHz, depthHz;
    float makeupDb;        // levels the models against each other
    float subsonicHz = 45;
    float cleanLowHz = 0;  // lows below this skip the gain stages (bass grit), 0 is off
    float cleanLowDb = 0;
};

const AmpVoice& ampVoice (int rig, int model);

class Amp
{
public:
    void prepare (double rate)
    {
        fs = rate;
        out.set (fs, 11000);
        sagEnv.set (fs, 8, 130);
        for (auto& b : biasEnv) b.set (fs, 3, 45);
        reset();
    }
    void reset()
    {
        for (auto& f : hp) f.reset();
        for (auto& f : lp) f.reset();
        for (auto& b : biasEnv) b.reset();
        bright.reset(); low.reset(); stack.reset(); presence.reset(); depth.reset(); subsonic.reset(); out.reset(); sagEnv.reset();
    }

    void set (const AmpVoice& voice, float gainKnob, float bass, float mid, float treble, float pres, float dep, float master, float levelDb)
    {
        v = &voice;
        subsonic.highPass (fs, v->subsonicHz, 0.7);
        if (v->cleanLowHz > 0) { low.set (fs, v->cleanLowHz); lowGain = dbToGain (v->cleanLowDb); }
        const float g = gainKnob * 0.1f;
        for (int i = 0; i < v->stages; ++i)
        {
            const auto& s = v->stage[(size_t) i];
            hp[(size_t) i].set (fs, s.couplingHz);
            lp[(size_t) i].set (fs, s.millerHz);
            stageGain[(size_t) i] = dbToGain (s.gainDb);
        }
        stageGain[1] *= dbToGain (v->gainRangeDb * (std::sqrt (g) - 1.0f)); // the knob sits between the first two stages
        bright.highShelf (fs, v->brightHz, v->brightDb * (1.0f - g));
        // Audio-taper bass, and never let a control close completely.
        const double l = 0.005 + 0.995 * std::pow (bass * 0.1, 2.2);
        stack.set (fs, v->stack, 0.02 + 0.96 * treble * 0.1, 0.02 + 0.96 * mid * 0.1, l);
        stackGain = dbToGain (v->stackMakeupDb);
        presence.highShelf (fs, v->presenceHz, (pres - 5) * 1.6);
        depth.peak (fs, v->depthHz, 0.7, dep * 1.3);
        const float mdb = v->powerDriveDb + (std::sqrt (master * 0.1f) - 1.0f) * 30.0f;
        power = dbToGain (mdb);
        // Give back part of what Master takes away, so it changes feel more than volume.
        level = dbToGain (levelDb + v->makeupDb - 0.72f * (mdb - v->powerDriveDb));
    }

    float process (float x)
    {
        const float under = v->cleanLowHz > 0 ? low.low (x) : 0.0f;
        x = bright.process (x - under);
        for (int i = 0; i < v->stages; ++i)
        {
            const auto k = (size_t) i;
            const auto& s = v->stage[k];
            if (i == v->stackAfter) x = stackGain * stack.process (x);
            float d = stageGain[k] * hp[k].high (x);
            // Positive peaks charge the coupling cap: the bias drops and recovers, which is most of the "touch".
            d -= s.bias * biasEnv[k].process (std::max (d - 0.6f, 0.0f));
            const float y = d >= 0 ? softClip (d) : s.asym * softClip (d / s.asym);
            x = lp[k].low (y);
        }
        if (v->stackAfter >= v->stages) x = stackGain * stack.process (x);

        if (v->cleanLowHz > 0) x += lowGain * under;
        x = power * depth.process (presence.process (subsonic.process (x)));
        const float droop = 1.0f / (1.0f + v->sag * sagEnv.value);
        const float y = droop * softClip (x);
        sagEnv.process (std::min (std::fabs (x), 1.5f));
        return level * out.low (y);
    }

private:
    double fs = 192000;
    const AmpVoice* v = &ampVoice (0, 0);
    std::array<OnePole, 4> hp, lp;
    std::array<Envelope, 4> biasEnv;
    std::array<float, 4> stageGain {};
    Biquad bright, presence, depth, subsonic;
    OnePole out, low;
    ToneStack stack;
    Envelope sagEnv;
    float stackGain = 1, lowGain = 1, power = 1, level = 1;
};
} // namespace mdsp
