#pragma once
#include "Dsp.h"

namespace mdsp
{
/** Gentle feed-forward compressor. Sustain lowers the threshold and adds make-up gain. */
class Compressor
{
public:
    void prepare (double rate) { fs = rate; reset(); }
    void reset() { env.reset(); }
    void set (float sustain, float attackMs, float levelDb)
    {
        env.set (fs, attackMs, 160);
        threshold = dbToGain (-14.0f - sustain * 3.0f);
        makeup = dbToGain (sustain * 1.5f + levelDb);
    }
    float process (float x)
    {
        const float over = std::max (env.process (x) / threshold, 1.0f);
        return x * makeup * std::pow (over, -0.72f);
    }
private:
    double fs = 48000;
    Envelope env;
    float threshold = 0.1f, makeup = 1;
};

/** Rocker wah: a resonant peak swept by the treadle, or by picking strength in auto mode. */
class Wah
{
public:
    void prepare (double rate, bool forBass) { fs = rate; bass = forBass; low.set (fs, 130); settle = (float) (1 - std::exp (-1 / (fs * 0.006))); reset(); }
    void reset() { env.reset(); low.reset(); s1 = s2 = 0; }
    void set (float position, float automatic, float sense, float attackMs, float releaseMs)
    {
        rest = position * 0.1f;
        follow = automatic;
        gain = dbToGain (4.0f + sense * 3.0f);
        env.set (fs, attackMs, releaseMs);
    }
    float process (float x)
    {
        const float sweep = follow * softClip (env.process (x) * gain);
        const float target = clamp01 (rest + (1 - rest) * sweep);
        where += settle * (target - where);
        const float f = (bass ? 170.0f : 370.0f) * std::exp2 ((bass ? 2.9f : 2.55f) * where);
        const float g = (float) std::tan (kPi * f / fs), damping = 0.17f + 0.10f * where; // narrower at the heel
        const float h = 1.0f / (1.0f + g * (g + damping));
        const float bp = h * (s1 + g * (x - s2)), lp = s2 + g * bp;
        s1 = 2 * bp - s1;
        s2 = 2 * lp - s2;
        const float peak = damping * bp * 2.1f + 0.10f * lp;
        return bass ? peak + 0.75f * low.low (x) : peak + 0.06f * x;
    }
    float travel() const { return where; }
private:
    double fs = 48000;
    bool bass = false;
    Envelope env;
    OnePole low;
    float rest = 0.4f, follow = 0, gain = 1, where = 0.4f, settle = 0.01f, s1 = 0, s2 = 0;
};

/** Resonant filter that opens as you dig in. */
class TouchFilter
{
public:
    void prepare (double rate, bool forBass) { fs = rate; heel = forBass ? 120.0f : 260.0f; lows = forBass ? 0.45f : 0.12f; env.set (fs, 6, 140); reset(); }
    void reset() { env.reset(); s1 = s2 = 0; }
    void set (float sense, float range, float reso)
    {
        gain = dbToGain (6.0f + sense * 2.4f);
        octaves = 1.0f + range * 0.32f;
        damping = 1.0f / (0.8f + reso * 0.55f);
    }
    float process (float x)
    {
        const float open = softClip (env.process (x) * gain);
        const float f = heel * std::exp2 (octaves * open);
        const float g = (float) std::tan (kPi * std::min ((double) f, fs * 0.4) / fs);
        const float h = 1.0f / (1.0f + g * (g + damping));
        const float bp = h * (s1 + g * (x - s2));
        const float lp = s2 + g * bp;
        s1 = 2 * bp - s1;
        s2 = 2 * lp - s2;
        return 0.75f * lp + 0.8f * bp + lows * x;
    }
private:
    double fs = 48000;
    Envelope env;
    float gain = 1, octaves = 3, damping = 0.5f, heel = 260, lows = 0.12f, s1 = 0, s2 = 0;
};

/** How the shared pedals are voiced for each rig. */
enum class Voicing { open, tight, bass };

/** Level boost. Open adds low-mid body, tight trims lows before the amp, bass adds thump. */
class Boost
{
public:
    explicit Boost (Voicing v) : voicing (v) {}
    void prepare (double rate) { fs = rate; reset(); }
    void reset() { f.reset(); }
    void set (float db, float shape)
    {
        gain = dbToGain (db);
        if (voicing == Voicing::tight)     f.highPass (fs, 30.0 * std::pow (10.0, shape * 0.1), 0.707);
        else if (voicing == Voicing::bass) f.peak (fs, 75, 0.6, (shape - 5) * 1.6);
        else       f.peak (fs, 330, 0.6, (shape - 5) * 1.6);
    }
    float process (float x) { return gain * f.process (x); }
private:
    const Voicing voicing;
    double fs = 48000;
    Biquad f;
    float gain = 1;
};

/** Overdrive: filtered signal is clipped and summed back with the clean path. */
class Overdrive
{
public:
    explicit Overdrive (Voicing v) : tight (v == Voicing::tight), bass (v == Voicing::bass) {}
    void prepare (double rate) { fs = rate; hp.set (fs, tight ? 620 : bass ? 260 : 170); lows.set (fs, 240); reset(); }
    void reset() { hp.reset(); lp.reset(); dc.reset(); lows.reset(); }
    void set (float drive, float tone, float levelDb)
    {
        gain = dbToGain (tight ? 8 + drive * 3.2f : 3 + drive * 3.0f);
        lp.set (fs, (tight ? 900.0 : 1300.0) * std::pow (2.0, tone * 0.32));
        dc.set (fs, 25);
        level = dbToGain (levelDb);
    }
    float process (float x)
    {
        const float d = gain * hp.high (x);
        // Uneven halves give the softer pedal some second harmonic.
        const float ceiling = tight ? 0.30f : 0.34f;
        const float up = tight ? ceiling : ceiling * 1.5f;
        const float c = d > 0 ? up * softClip (d / up) : ceiling * softClip (d / ceiling);
        // The bass voicing keeps everything under the crossover clean, so lows never fold up.
        const float y = lp.low (dc.high (c)) + (bass ? 1.1f * lows.low (x) + 0.2f * x : (tight ? 0.55f : 0.8f) * x);
        return level * y;
    }
private:
    const bool tight, bass;
    double fs = 48000;
    OnePole hp, lp, dc, lows;
    float gain = 1, level = 1;
};

/** Two hard-ish clipping stages with a tilt tone control and a fixed mid dip. */
class Distortion
{
public:
    void prepare (double rate)
    {
        fs = rate;
        hp1.set (fs, 140); hp2.set (fs, 90); lp1.set (fs, 7000);
        scoop.peak (fs, 650, 0.7, -5);
        reset();
    }
    void reset() { hp1.reset(); hp2.reset(); lp1.reset(); tilt.reset(); scoop.reset(); }
    void set (float g, float tone, float levelDb)
    {
        gain = dbToGain (14 + g * 3.4f);
        tilt.highShelf (fs, 1400, (tone - 6) * 3.0);
        level = dbToGain (levelDb) * 0.6f;
    }
    float process (float x)
    {
        float y = softClip (gain * hp1.high (x));
        y = softClip (4.0f * hp2.high (lp1.low (y)));
        return level * scoop.process (tilt.process (y));
    }
private:
    double fs = 48000;
    OnePole hp1, hp2, lp1;
    Biquad tilt, scoop;
    float gain = 1, level = 1;
};
} // namespace mdsp
