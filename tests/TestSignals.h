#pragma once
#include "Engine.h"
#include <random>

using namespace mdsp;

/** Plucked string (Karplus-Strong) at a pitch, picked near the bridge. */
inline void pluck (std::vector<float>& out, double fs, double startSec, double lenSec, double hz, float level, float damping = 0.996f, unsigned seed = 1)
{
    const double period = fs / hz - 0.5;
    const int n = (int) period;
    const float frac = (float) (period - n);
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> u (-1, 1);
    std::vector<float> ring ((size_t) n + 2);
    float lp = 0;
    for (auto& v : ring) { lp += 0.10f * (u (rng) - lp); v = 2.4f * lp; } // falls off like a real string into a pickup
    const int pick = std::max (1, n / 7);
    auto src = ring;
    for (int i = 0; i < (int) ring.size(); ++i) ring[(size_t) i] = src[(size_t) i] - src[(size_t) ((i + pick) % (int) ring.size())];
    size_t p = 0;
    const size_t start = (size_t) (startSec * fs), len = (size_t) (lenSec * fs);
    for (size_t i = 0; i < len && start + i < out.size(); ++i)
    {
        const size_t size = ring.size(), a = (p + size - (size_t) n) % size, b = (a + size - 1) % size, c = (b + size - 1) % size;
        const float y0 = lerp (ring[a], ring[b], frac), y1 = lerp (ring[b], ring[c], frac);
        const float y = damping * 0.5f * (y0 + y1);
        ring[p] = y;
        p = (p + 1) % size;
        const float fade = (float) std::min ({ 1.0, (double) i / (0.001 * fs), (double) (len - i) / (0.004 * fs) });
        out[start + i] += level * y * fade;
    }
}

/** Two bars of palm-muted lows, then ringing chords, then single notes. */
inline std::vector<float> riff (double fs, float level = 0.35f)
{
    std::vector<float> x ((size_t) (fs * 6));
    unsigned s = 1;
    for (int i = 0; i < 12; ++i) pluck (x, fs, i * 0.14, 0.12, i % 4 == 3 ? 98 : 82.41, level, 0.965f, s++);
    for (double f : { 82.41, 123.47, 164.81 }) pluck (x, fs, 1.8, 1.4, f, level * 0.6f, 0.997f, s++);
    for (double f : { 110.0, 164.81, 220.0, 277.18 }) pluck (x, fs, 3.2, 1.2, f, level * 0.5f, 0.997f, s++);
    int k = 0;
    for (double f : { 329.63, 392.0, 440.0, 587.33, 659.25 }) pluck (x, fs, 4.4 + 0.3 * k++, 0.4, f, level, 0.998f, s++);
    return x;
}

/** Finger-style bass: low notes, an octave line, then a slide up the neck. */
inline std::vector<float> bassLine (double fs, float level = 0.4f)
{
    std::vector<float> x ((size_t) (fs * 6));
    const double notes[] = { 41.2, 41.2, 82.41, 73.42, 41.2, 55.0, 110.0, 98.0, 41.2, 82.41, 61.74, 65.41, 30.87, 36.71, 73.42, 123.47 };
    for (int i = 0; i < 16; ++i) pluck (x, fs, i * 0.36, i % 3 == 1 ? 0.14 : 0.34, notes[i], level, 0.994f, 40 + (unsigned) i);
    return x;
}
inline std::vector<float> phrase (int rig, double fs) { return rig == Fathom ? bassLine (fs) : riff (fs); }

struct Stereo { std::vector<float> l, r; };

inline Stereo render (Engine& e, const std::vector<float>& in, int block = 128)
{
    Stereo o { std::vector<float> (in.size()), std::vector<float> (in.size()) };
    for (size_t i = 0; i < in.size(); i += (size_t) block)
        e.process (in.data() + i, o.l.data() + i, o.r.data() + i, (int) std::min ((size_t) block, in.size() - i));
    return o;
}

inline void setup (Engine& e, double fs, int rig, const RigValues& v, GlobalValues g = globalDefaults())
{
    e.prepare (fs);
    std::array<RigValues, kNumRigs> all { rigDefaults (0), rigDefaults (1), rigDefaults (2) };
    all[(size_t) rig] = v;
    g[RigSelect] = (float) rig;
    e.snap (all, g);
    for (int i = 0; i < kNumRigs; ++i) e.publishIr (i, designCab (i, all[(size_t) i], fs));
}

inline double rmsDb (const std::vector<float>& x, size_t a = 0, size_t b = 0)
{
    if (b == 0) b = x.size();
    double s = 0;
    for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i];
    return 10 * std::log10 (s / (double) (b - a) + 1e-20);
}

/** Amplitude of one frequency, Hann windowed. */
inline double tone (const std::vector<float>& x, size_t a, size_t n, double fs, double f)
{
    double re = 0, im = 0, w = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double h = 0.5 - 0.5 * std::cos (2 * kPi * (double) i / (double) n), p = 2 * kPi * f * (double) i / fs;
        re += h * x[a + i] * std::cos (p); im += h * x[a + i] * std::sin (p); w += h;
    }
    return 2 * std::sqrt (re * re + im * im) / w;
}
