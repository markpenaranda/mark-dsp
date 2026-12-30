#pragma once
#include "Dsp.h"

namespace mdsp
{
/** Input-keyed noise gate. The gain is applied after the amp, where the noise actually is. */
class Gate
{
public:
    void prepare (double rate)
    {
        fs = rate;
        env.set (fs, 0.5, 35);
        up = (float) (1 - std::exp (-1 / (fs * 0.0008)));
        down = (float) (1 - std::exp (-1 / (fs * 0.045)));
        reset();
    }
    void reset() { env.reset(); hold = 0; gain = 0; open = false; }
    void set (bool on, float thresholdDb) { enabled = on; openAt = dbToGain (thresholdDb); closeAt = openAt * 0.5f; }
    float process (float key)
    {
        const float e = env.process (key);
        if (e > openAt) { open = true; hold = (int) (fs * 0.03); }
        else if (e < closeAt && open && --hold <= 0) open = false;
        const float target = (! enabled || open) ? 1.0f : 0.0f;
        gain += (target > gain ? up : down) * (target - gain);
        return gain;
    }
    float currentGain() const { return gain; }
private:
    double fs = 48000;
    Envelope env;
    float openAt = 0, closeAt = 0, up = 1, down = 1, gain = 0;
    int hold = 0;
    bool enabled = true, open = false;
};

class Lfo
{
public:
    void set (double fs, double hz) { inc = hz / fs; }
    void advance() { phase += inc; if (phase >= 1) phase -= 1; }
    float sine (double offset = 0) const { return (float) std::sin (2 * kPi * (phase + offset)); }
private:
    double phase = 0, inc = 0;
};

class Tremolo
{
public:
    void prepare (double rate) { fs = rate; }
    void set (float hz, float depthKnob) { lfo.set (fs, hz); depth = depthKnob * 0.095f; }
    float process (float x)
    {
        lfo.advance();
        const float s = lfo.sine();
        const float shape = 0.5f + 0.5f * softClip (1.6f * s) / softClip (1.6f); // spends longer at the extremes, like a lamp and cell
        return x * (1 - depth * shape) * (1 + 0.35f * depth);
    }
private:
    double fs = 48000;
    Lfo lfo;
    float depth = 0;
};

class Chorus
{
public:
    void prepare (double rate, bool keepLows) { fs = rate; l.prepare ((int) (fs * 0.03)); r.prepare ((int) (fs * 0.03)); for (auto& f : cut) f.set (fs, keepLows ? 260 : 20); }
    void reset() { l.reset(); r.reset(); for (auto& f : cut) f.reset(); }
    void set (float hz, float depthKnob)
    {
        lfo.set (fs, hz);
        base = (float) (fs * 0.0085);
        swing = (float) (fs * 0.00045) * depthKnob / std::max (0.6f, std::sqrt (hz)); // keep the pitch wobble in check at speed
        wet = 0.25f + 0.045f * depthKnob;
    }
    void process (float& x, float& y)
    {
        lfo.advance();
        l.push (x); r.push (y);
        const float a = l.readFrac (base + swing * lfo.sine()), b = r.readFrac (base + swing * lfo.sine (0.25));
        x = 0.85f * x + wet * cut[0].high (a);
        y = 0.85f * y + wet * cut[1].high (b);
    }
private:
    double fs = 48000;
    DelayLine l, r;
    std::array<OnePole, 2> cut; // bass rigs keep their lows still
    Lfo lfo;
    float base = 400, swing = 0, wet = 0.5f;
};

class Echo
{
public:
    void prepare (double rate)
    {
        fs = rate;
        for (auto& d : line) d.prepare ((int) (fs * 1.25));
        for (auto& f : hp) f.set (fs, 110);
        glide = (float) (1 - std::exp (-1 / (fs * 0.12)));
        time = 0;
        reset();
    }
    void reset() { for (auto& d : line) d.reset(); for (auto& f : hp) f.reset(); for (auto& f : lp) f.reset(); }
    void set (float ms, float feedbackPct, float tone, float mixPct, float pingPong)
    {
        target = (float) (ms * 0.001 * fs);
        if (time <= 0) time = target;
        feedback = feedbackPct * 0.01f;
        for (auto& f : lp) f.set (fs, 900.0 * std::pow (2.0, tone * 0.38));
        const float m = mixPct * 0.01f;
        dry = std::min (1.0f, 2 * (1 - m)); wet = std::min (1.0f, 2 * m);
        cross = pingPong;
    }
    void process (float& x, float& y)
    {
        time += glide * (target - time);
        const float a = line[0].readFrac (time), b = line[1].readFrac (time);
        const float fa = softClip (feedback * hp[0].high (lp[0].low (a))), fb = softClip (feedback * hp[1].high (lp[1].low (b)));
        const float mono = 0.5f * (x + y);
        line[0].push (lerp (x, mono, cross) + lerp (fa, fb, cross));
        line[1].push (lerp (y, 0, cross) + lerp (fb, fa, cross));
        x = dry * x + wet * a;
        y = dry * y + wet * b;
    }
private:
    double fs = 48000;
    std::array<DelayLine, 2> line;
    std::array<OnePole, 2> hp, lp;
    float time = 0, target = 1, glide = 1, feedback = 0, wet = 0, dry = 1, cross = 0;
};

/** Eight-line feedback delay network behind a short diffuser. */
class Reverb
{
public:
    void prepare (double rate)
    {
        fs = rate;
        for (auto& d : line) d.prepare ((int) (fs * 0.16));
        for (auto& d : diff) d.prepare ((int) (fs * 0.02));
        pre.prepare ((int) (fs * 0.16));
        inHp.set (fs, 140);
        lfo.set (fs, 0.6);
        reset();
    }
    void reset()
    {
        for (auto& d : line) d.reset();
        for (auto& d : diff) d.reset();
        for (auto& f : damp) f.reset();
        pre.reset(); inHp.reset(); inLp.reset();
    }
    void set (int type, float decay, float tone, float preMs, float mixPct)
    {
        static constexpr float ms[8] = { 29.3f, 34.1f, 38.9f, 43.7f, 50.3f, 56.9f, 61.7f, 68.3f };
        static constexpr float dms[4] = { 4.7f, 3.6f, 12.7f, 9.3f };
        const float size = type == 0 ? 0.52f : type == 1 ? 0.85f : 1.6f;
        const float seconds = type == 0 ? decay * 0.6f : decay;
        for (size_t i = 0; i < 8; ++i)
        {
            len[i] = (float) (ms[i] * size * 0.001 * fs);
            g[i] = std::pow (10.0f, -3.0f * ms[i] * size * 0.001f / seconds);
            damp[i].set (fs, (type == 1 ? 3200.0 : 2000.0) * std::pow (2.0, (tone - 4) * 0.3));
        }
        for (size_t i = 0; i < 4; ++i) dlen[i] = (int) (dms[i] * 0.001 * fs);
        diffusion = type == 0 ? 0.6f : 0.72f;
        inLp.set (fs, 3500.0 * std::pow (2.0, (tone - 4) * 0.3));
        preLen = std::max (0, (int) (preMs * 0.001 * fs));
        const float m = mixPct * 0.01f;
        dry = std::min (1.0f, 2 * (1 - m)); wet = 1.1f * std::min (1.0f, 2 * m);
        // Longer tails hold more energy: even that out so Decay is not also a volume control.
        inGain = 0.62f / std::sqrt (1.0f + seconds);
    }
    void process (float& x, float& y)
    {
        lfo.advance();
        pre.push (inGain * inLp.low (inHp.high (0.5f * (x + y))));
        float s = pre.read (preLen);
        for (size_t i = 0; i < 4; ++i)
        {
            const float d = diff[i].read (dlen[i] - 1), in = s - diffusion * d;
            diff[i].push (in);
            s = d + diffusion * in;
        }
        std::array<float, 8> v;
        const float wob = 5.0f * lfo.sine(), wob2 = 5.0f * lfo.sine (0.25);
        for (size_t i = 0; i < 8; ++i)
        {
            const float d = i == 2 ? len[i] + wob : i == 5 ? len[i] + wob2 : len[i];
            v[i] = damp[i].low (line[i].readFrac (d));
        }
        const float a = v[0] - v[2] + v[4] - v[6] , b = v[1] - v[3] + v[5] - v[7];
        for (size_t i = 0; i < 8; ++i) v[i] *= g[i];
        for (size_t step = 1; step < 8; step <<= 1) // fast Hadamard
            for (size_t i = 0; i < 8; i += step * 2)
                for (size_t j = i; j < i + step; ++j) { const float p = v[j], q = v[j + step]; v[j] = p + q; v[j + step] = p - q; }
        for (size_t i = 0; i < 8; ++i) line[i].push (0.35355339f * v[i] + s);
        x = dry * x + wet * a;
        y = dry * y + wet * b;
    }
private:
    double fs = 48000;
    std::array<DelayLine, 8> line;
    std::array<DelayLine, 4> diff;
    DelayLine pre;
    std::array<OnePole, 8> damp;
    OnePole inHp, inLp;
    Lfo lfo;
    std::array<float, 8> len {}, g {};
    std::array<int, 4> dlen { 1, 1, 1, 1 };
    int preLen = 0;
    float diffusion = 0.7f, wet = 0, dry = 1, inGain = 1;
};

/** Delays and slightly detunes the right side to fake a second take. */
class Doubler
{
public:
    void prepare (double rate) { fs = rate; line.prepare ((int) (fs * 0.05)); lfo.set (fs, 0.23); slow.set (fs, 0.071); }
    void reset() { line.reset(); }
    void process (float& x, float& y, float amount)
    {
        lfo.advance(); slow.advance();
        line.push (y);
        const float d = (float) (fs * (0.017 + 0.0016 * lfo.sine() + 0.0011 * slow.sine()));
        y = lerp (y, line.readFrac (d), amount);
        (void) x;
    }
private:
    double fs = 48000;
    DelayLine line;
    Lfo lfo, slow;
};
} // namespace mdsp
