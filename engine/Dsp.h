#pragma once
// Small DSP building blocks. No framework dependency, no allocation while processing.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace mdsp
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToGain (float db)   { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g)    { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
inline float lerp (float a, float b, float t) { return a + (b - a) * t; }
inline float clamp01 (float x)     { return std::clamp (x, 0.0f, 1.0f); }

/** Rational tanh approximation: smooth, and exactly +/-1 outside +/-3. */
inline float softClip (float x)
{
    x = std::clamp (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

/** Second order section, transposed direct form II, RBJ cookbook designs. */
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }

    float process (float x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }

    void lowPass (double fs, double f, double q)  { design (fs, f, q, 0, 0); }
    void highPass (double fs, double f, double q) { design (fs, f, q, 0, 1); }
    void peak (double fs, double f, double q, double db)      { design (fs, f, q, db, 2); }
    void lowShelf (double fs, double f, double db)            { design (fs, f, 0.7071, db, 3); }
    void highShelf (double fs, double f, double db)           { design (fs, f, 0.7071, db, 4); }

    double magnitude (double fs, double f) const
    {
        const double w = 2 * kPi * f / fs, c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
        const double nr = b0 + b1 * c1 + b2 * c2, ni = b1 * s1 + b2 * s2;
        const double dr = 1 + a1 * c1 + a2 * c2, di = a1 * s1 + a2 * s2;
        return std::sqrt ((nr * nr + ni * ni) / (dr * dr + di * di));
    }

private:
    void design (double fs, double f, double q, double db, int type)
    {
        f = std::clamp (f, 5.0, fs * 0.45);
        const double w = 2 * kPi * f / fs, c = std::cos (w), s = std::sin (w), al = s / (2 * q);
        const double A = std::pow (10.0, db / 40.0), k = 2 * std::sqrt (A) * al;
        double a0 = 1;
        switch (type)
        {
            case 0: b1 = 1 - c;  b0 = b2 = b1 * 0.5;  a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
            case 1: b1 = -(1 + c); b0 = b2 = -b1 * 0.5; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
            case 2: b0 = 1 + al * A; b1 = -2 * c; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * c; a2 = 1 - al / A; break;
            case 3:
                b0 = A * ((A + 1) - (A - 1) * c + k); b1 = 2 * A * ((A - 1) - (A + 1) * c); b2 = A * ((A + 1) - (A - 1) * c - k);
                a0 = (A + 1) + (A - 1) * c + k; a1 = -2 * ((A - 1) + (A + 1) * c); a2 = (A + 1) + (A - 1) * c - k; break;
            default:
                b0 = A * ((A + 1) + (A - 1) * c + k); b1 = -2 * A * ((A - 1) + (A + 1) * c); b2 = A * ((A + 1) + (A - 1) * c - k);
                a0 = (A + 1) - (A - 1) * c + k; a1 = 2 * ((A - 1) - (A + 1) * c); a2 = (A + 1) - (A - 1) * c - k; break;
        }
        b0 /= a0; b1 /= a0; b2 /= a0; a1 /= a0; a2 /= a0;
    }
};

/** One pole low pass, with the matching high pass available from the same state. */
struct OnePole
{
    double a = 1, z = 0;
    void set (double fs, double f) { a = 1.0 - std::exp (-2.0 * kPi * std::min (f, fs * 0.49) / fs); }
    void reset()                   { z = 0; }
    float low (float x)            { z += a * (x - z); return (float) z; }
    float high (float x)           { return x - low (x); }
};

/** Attack/release envelope follower on the absolute value. */
struct Envelope
{
    float up = 1, down = 1, value = 0;
    void set (double fs, double attackMs, double releaseMs)
    {
        up   = (float) (1.0 - std::exp (-1000.0 / (fs * attackMs)));
        down = (float) (1.0 - std::exp (-1000.0 / (fs * releaseMs)));
    }
    void reset() { value = 0; }
    float process (float x)
    {
        x = std::fabs (x);
        value += (x > value ? up : down) * (x - value);
        return value;
    }
};

/** Power-of-two ring buffer with interpolated reads. */
class DelayLine
{
public:
    void prepare (int maxSamples)
    {
        size_t n = 16;
        while ((int) n < maxSamples + 8) n <<= 1;
        buf.assign (n, 0.0f);
        mask = n - 1;
        pos = 0;
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); }
    void push (float x) { pos = (pos + 1) & mask; buf[pos] = x; }

    /** delay 0 is the sample most recently pushed. */
    float read (int d) const { return buf[(pos - (size_t) d) & mask]; }

    /** Cubic Hermite interpolation; delay must be at least 1. */
    float readFrac (float d) const
    {
        const int i = (int) d;
        const float f = d - (float) i;
        const float ym = read (i - 1), y0 = read (i), y1 = read (i + 1), y2 = read (i + 2);
        const float c1 = 0.5f * (y1 - ym), c2 = ym - 2.5f * y0 + 2.0f * y1 - 0.5f * y2, c3 = 0.5f * (y2 - ym) + 1.5f * (y0 - y1);
        return ((c3 * f + c2) * f + c1) * f + y0;
    }

private:
    std::vector<float> buf;
    size_t mask = 0, pos = 0;
};

/** Linear phase half-band FIR used for one 2x up or down stage. */
template <int M> // M odd: centre index, the filter has 2M+1 taps
class HalfBand
{
public:
    HalfBand()
    {
        auto bessel = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
        const double beta = 6.2;
        double sum = 0;
        for (int j = 0; j < N; ++j)
        {
            const double n = 2 * j - M, r = n / (M + 1);
            const double h = std::sin (kPi * n / 2) / (kPi * n) * bessel (beta * std::sqrt (1 - r * r)) / bessel (beta);
            taps[(size_t) j] = (float) h;
            sum += h;
        }
        for (auto& t : taps) t = (float) (t * 0.5 / sum);
    }
    void reset() { a.fill (0); b.fill (0); ia = ib = 0; }

    void up (float x, float& y0, float& y1)
    {
        push (a, ia, x);
        y0 = 2.0f * fir (a, ia);
        y1 = a[(size_t) (ia + (M - 1) / 2)];
    }
    float down (float x0, float x1)
    {
        push (a, ia, x1);
        push (b, ib, x0);
        return fir (a, ia) + 0.5f * b[(size_t) (ib + (M - 1) / 2)];
    }

private:
    static constexpr int N = M + 1;
    using Line = std::array<float, 2 * N>;
    static void push (Line& l, int& i, float x) { i = (i == 0 ? N : i) - 1; l[(size_t) i] = l[(size_t) (i + N)] = x; }
    float fir (const Line& l, int i) const
    {
        float s = 0;
        for (int j = 0; j < N; ++j) s += taps[(size_t) j] * l[(size_t) (i + j)];
        return s;
    }
    std::array<float, N> taps {};
    Line a {}, b {};
    int ia = 0, ib = 0;
};

/** Runs a per-sample nonlinear function at 4x (or 2x for high sample rates). */
class Oversampler
{
public:
    void prepare (double fs) { factor = fs < 80000.0 ? 4 : 2; reset(); }
    void reset()             { u1.reset(); d1.reset(); u2.reset(); d2.reset(); }
    int getFactor() const    { return factor; }
    int latency() const      { return factor == 4 ? 26 : 23; }

    template <typename Fn>
    float process (float x, Fn&& fn)
    {
        float a, b;
        u1.up (x, a, b);
        if (factor == 2)
        {
            a = fn (a);
            b = fn (b);
            return d1.down (a, b);
        }
        float c, d, e, f;
        u2.up (a, c, d);
        u2.up (b, e, f);
        c = fn (c); d = fn (d); e = fn (e); f = fn (f);
        a = d2.down (c, d);
        b = d2.down (e, f);
        return d1.down (a, b);
    }

private:
    HalfBand<23> u1, d1;
    HalfBand<7> u2, d2;
    int factor = 4;
};
} // namespace mdsp
