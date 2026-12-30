#pragma once
#include <cmath>
#include <vector>

namespace mdsp
{
struct Pitch { bool valid = false; float hz = 0; int midi = 0; float cents = 0; };

/** Monophonic pitch detector (YIN with multi-period refinement). Runs on the UI thread. */
class Tuner
{
public:
    static int windowFor (double fs) { return (int) (fs * 0.17); }

    Pitch detect (const float* in, int n, double fs)
    {
        // Average down to roughly 12 kHz: plenty for the fundamentals and four times less work per axis.
        const int dec = std::max (1, (int) (fs / 12000.0));
        const double rate = fs / dec;
        const int m = n / dec;
        x.resize ((size_t) m);
        double energy = 0;
        for (int i = 0; i < m; ++i)
        {
            float s = 0;
            for (int k = 0; k < dec; ++k) s += in[i * dec + k];
            x[(size_t) i] = s / (float) dec;
            energy += x[(size_t) i] * x[(size_t) i];
        }
        Pitch p;
        if (std::sqrt (energy / std::max (1, m)) < 0.0008) return p; // about -62 dBFS

        const int maxLag = std::min (m / 2, (int) (rate / 26.0)), minLag = std::max (4, (int) (rate / 1300.0)), len = m - maxLag - 1;
        d.assign ((size_t) maxLag + 1, 1.0);
        raw.assign ((size_t) maxLag + 1, 0.0);
        double running = 0;
        for (int lag = 1; lag <= maxLag; ++lag)
        {
            double s = 0;
            for (int i = 0; i < len; ++i) { const double e = x[(size_t) i] - x[(size_t) (i + lag)]; s += e * e; }
            raw[(size_t) lag] = s;
            running += s;
            d[(size_t) lag] = running > 0 ? s * lag / running : 1;
        }
        int best = 0;
        for (int lag = minLag; lag < maxLag; ++lag)
            if (d[(size_t) lag] < 0.15)
            {
                while (lag + 1 < maxLag && d[(size_t) lag + 1] < d[(size_t) lag]) ++lag;
                best = lag;
                break;
            }
        if (best == 0) return p;

        double period = refine (best, maxLag);
        // Measuring over several periods divides the interpolation error.
        for (int k = 2; period * k < maxLag - 3; ++k)
        {
            int c = (int) std::lround (period * k);
            for (int j = 0; j < 3; ++j)
            {
                if (raw[(size_t) c - 1] < raw[(size_t) c]) --c;
                else if (raw[(size_t) c + 1] < raw[(size_t) c]) ++c;
            }
            const double next = refine (c, maxLag) / k;
            if (std::fabs (next / period - 1) > 0.02) break;
            period = next;
        }
        p.valid = true;
        p.hz = (float) (rate / period);
        const double note = 69 + 12 * std::log2 (p.hz / 440.0);
        p.midi = (int) std::lround (note);
        p.cents = (float) (100 * (note - p.midi));
        return p;
    }

private:
    double refine (int lag, int maxLag) const
    {
        if (lag < 2 || lag >= maxLag) return lag;
        const double a = raw[(size_t) lag - 1], b = raw[(size_t) lag], c = raw[(size_t) lag + 1], den = a - 2 * b + c;
        return den > 0 ? lag + 0.5 * (a - c) / den : lag;
    }
    std::vector<float> x;
    std::vector<double> d, raw;
};
} // namespace mdsp
