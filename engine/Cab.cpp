#include "Cab.h"
#include <complex>
#include <cstdint>

namespace mdsp
{
namespace
{
using Cx = std::complex<double>;

void fft (std::vector<Cx>& x, bool inverse)
{
    const size_t n = x.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (x[i], x[j]);
    }
    std::vector<Cx> tw (n / 2);
    for (size_t k = 0; k < n / 2; ++k) tw[k] = std::polar (1.0, (inverse ? 2 : -2) * kPi * (double) k / (double) n);
    for (size_t len = 2; len <= n; len <<= 1)
        for (size_t i = 0; i < n; i += len)
            for (size_t k = 0; k < len / 2; ++k)
            {
                const Cx a = x[i + k], b = x[i + k + len / 2] * tw[k * (n / len)];
                x[i + k] = a + b;
                x[i + k + len / 2] = a - b;
            }
    if (inverse) for (auto& c : x) c /= (double) n;
}

/** Minimum phase impulse response for a magnitude given on n/2+1 bins (real cepstrum method). */
std::vector<double> minimumPhase (const std::vector<double>& mag)
{
    const size_t n = (mag.size() - 1) * 2;
    std::vector<Cx> x (n);
    for (size_t i = 0; i <= n / 2; ++i) x[i] = std::log (std::max (mag[i], 1.0e-5));
    for (size_t i = 1; i < n / 2; ++i) x[n - i] = x[i];
    fft (x, true);
    for (size_t i = 1; i < n / 2; ++i) { x[i] = 2.0 * x[i].real(); x[n - i] = 0; }
    x[0] = x[0].real(); x[n / 2] = x[n / 2].real();
    fft (x, false);
    for (auto& c : x) c = std::exp (c);
    fft (x, true);
    std::vector<double> h (n);
    for (size_t i = 0; i < n; ++i) h[i] = x[i].real();
    return h;
}

double bump (double f, double centre, double widthOct, double db)
{
    const double d = std::log2 (f / centre) / widthOct;
    return db * std::exp (-0.5 * d * d);
}
double shelfUp (double f, double corner)   { const double r = f / corner; return r * r / (1 + r * r); }
double lowPassDb (double f, double fc, double order)  { return -10 * std::log10 (1 + std::pow (f / fc, 2 * order)); }

struct Box
{
    double resonance, resonanceDb, lowOrder, top, topOrder, bodyHz, bodyDb, breakupHz, breakupDb;
    uint32_t seed;
};

const Box boxes[3][2] = {
    { { 112, 3.0, 1.5, 5200, 3.6, 420, -2.5, 2700, 4.0, 11 }, { 98, 3.5, 1.7, 4900, 3.8, 380, -3.5, 2300, 4.5, 23 } },
    { { 96, 6.5, 2.2, 4300, 4.6, 430, -3.0, 2600, 2.0, 37 }, { 112, 5.5, 2.0, 4600, 4.4, 520, -2.5, 2900, 2.0, 53 } },
    { { 68, 3.5, 1.6, 4600, 3.2, 330, -2.5, 2100, 3.0, 71 }, { 52, 5.0, 1.8, 3000, 3.0, 260, -2.0, 1500, 2.5, 97 } },
};

/** dB response of one microphone in front of one cabinet. pos: 0 centre to 1 edge. dist: 0 touching to 1 far. */
double micDb (const Box& b, int mic, double pos, double dist, double f)
{
    double db = -10 * std::log10 (1 + std::pow (b.resonance * 0.85 / f, 2 * b.lowOrder));
    db += bump (f, b.resonance, 0.35, b.resonanceDb);
    db += bump (f, b.bodyHz, 0.7, b.bodyDb);
    db += bump (f, b.breakupHz * (1 - 0.18 * pos), 0.45, b.breakupDb * (1 - 0.75 * pos));
    db += lowPassDb (f, b.top * (1.08 - 0.3 * pos), b.topOrder);
    db -= 5.0 * pos * shelfUp (f, 1600);

    // Cone modes: fixed pseudo-random ripple per cabinet, drifting as the mic moves off centre.
    uint32_t s = b.seed;
    auto next = [&s] { s = s * 1664525u + 1013904223u; return (double) (s >> 8) / (double) (1u << 24); };
    for (int i = 0; i < 22; ++i)
    {
        const double centre = 350 * std::pow (2.0, 4.6 * next()), width = 0.05 + 0.11 * next(), depth = 7.0 * (next() - 0.55), drift = 0.25 * (next() - 0.5);
        db += bump (f, centre * (1 + drift * pos), width, depth);
    }

    const double proximity = (1 - dist) * (mic == 1 ? 7.0 : mic == 2 ? 2.5 : 4.5);
    db += proximity * (1 - shelfUp (f, 210));
    switch (mic)
    {
        case 0:  db += bump (f, 5200, 0.5, 4.5) - 3.0 * (1 - shelfUp (f, 130)); break;               // dynamic: presence, lean lows
        case 1:  db += -7.0 * shelfUp (f, 4200) + bump (f, 1500, 0.9, 1.5); break;                    // ribbon: dark and thick
        case 2:  db += 4.0 * shelfUp (f, 6500) + bump (f, 9000, 0.5, 2.0); break;                     // condenser: flat with air
        default: db += bump (f, 70, 0.8, 4.0) + bump (f, 420, 0.8, -4.5) + bump (f, 3800, 0.6, 4.0); // big dynamic: lows and click
    }
    db -= 2.5 * dist * shelfUp (f, 3000);
    return db;
}

void normalise (IrSet& ir, double fs)
{
    // Equal gain for a guitar-like band: average power response from 100 Hz to 4 kHz on a log axis.
    double sum = 0;
    int count = 0;
    for (double f = 100; f < 4000; f *= 1.06, ++count)
        for (auto* h : { &ir.l, &ir.r })
        {
            const Cx step = std::polar (1.0, -2 * kPi * f / fs);
            Cx acc = 0, w = 1;
            for (float t : *h) { acc += (double) t * w; w *= step; }
            sum += std::norm (acc);
        }
    const double power = sum / (2.0 * count);
    if (! (power > 1.0e-12)) return;
    const float g = (float) (1.0 / std::sqrt (power));
    for (auto* h : { &ir.l, &ir.r }) for (auto& t : *h) t *= g;
}

void fadeTail (std::vector<float>& h)
{
    const size_t start = h.size() * 3 / 4, len = h.size() - start;
    for (size_t i = 0; i < len; ++i) h[start + i] *= (float) (0.5 + 0.5 * std::cos (kPi * (double) (i + 1) / (double) len));
}

size_t maxTaps (double fs) { return (size_t) std::lround (2048 * fs / 48000.0); }
} // namespace

std::unique_ptr<IrSet> designCab (int rig, const RigValues& v, double fs)
{
    const Box& box = boxes[std::clamp (rig, 0, kNumRigs - 1)][v[CabModel] > 0.5f ? 1 : 0];
    size_t n = 8192;
    while ((double) n < fs * 0.08) n <<= 1;
    const size_t taps = (size_t) std::lround ((rig == Fathom ? 2048 : 1024) * fs / 48000.0);
    auto ir = std::make_unique<IrSet>();
    ir->l.assign (taps, 0);
    ir->r.assign (taps, 0);

    for (int m = 0; m < 2; ++m)
    {
        auto mic = [&v, m] (int p) { return v[(size_t) (p + m * kMicStride)]; };
        const double pos = mic (MicAPos) * 0.1, dist = mic (MicADist) * 0.1;
        const int type = choiceIndex (mic (MicAType), 4);
        const float levelDb = mic (MicALevel), pan = mic (MicAPan) * 0.01f, sign = mic (MicAPhase) > 0.5f ? -1.0f : 1.0f;
        if (mic (MicAOn) < 0.5f || levelDb <= -39.9f) continue;
        std::vector<double> mag (n / 2 + 1);
        for (size_t i = 0; i < mag.size(); ++i)
            mag[i] = std::pow (10.0, micDb (box, type, pos, dist, std::max (10.0, (double) i * fs / (double) n)) / 20);
        const auto direct = minimumPhase (mag);

        // Moving back lets a duller floor bounce and a second reflection in.
        const size_t d1 = (size_t) (fs * (0.0011 + 0.0018 * dist)), d2 = (size_t) (fs * (0.0031 + 0.0042 * dist));
        const double g1 = 0.38 * dist, g2 = 0.22 * dist, level = dbToGain (levelDb);
        const double a = 1 - std::exp (-2 * kPi * 2500 / fs);
        double lp = 0;
        for (size_t i = 0; i < taps; ++i)
        {
            const double bounce = (i >= d1 ? g1 * direct[i - d1] : 0) - (i >= d2 ? g2 * direct[i - d2] : 0);
            lp += a * (bounce - lp);
            const float h = (float) (level * (direct[i] + lp));
            ir->l[i] += h * sign * std::min (1.0f, 1.0f - pan);
            ir->r[i] += h * sign * std::min (1.0f, 1.0f + pan);
        }
    }
    fadeTail (ir->l);
    fadeTail (ir->r);
    normalise (*ir, fs);
    return ir;
}

std::unique_ptr<IrSet> conditionIr (const std::vector<float>& l, const std::vector<float>& r, double sourceRate, double fs)
{
    auto ir = std::make_unique<IrSet>();
    if (l.empty() || r.size() != l.size() || sourceRate <= 0) return nullptr;

    // Drop leading silence so the response adds no delay.
    float peak = 0;
    for (size_t i = 0; i < l.size(); ++i) peak = std::max ({ peak, std::fabs (l[i]), std::fabs (r[i]) });
    if (! (peak > 0) || ! std::isfinite (peak)) return nullptr;
    size_t first = 0;
    while (first < l.size() && std::max (std::fabs (l[first]), std::fabs (r[first])) < peak * 0.01f) ++first;
    first = first > 8 ? first - 8 : 0;

    const double ratio = sourceRate / fs, cutoff = std::min (1.0, 1.0 / ratio), reach = 24 / cutoff;
    const size_t taps = std::min (maxTaps (fs), (size_t) std::ceil ((double) (l.size() - first) / ratio));
    auto convert = [&] (const std::vector<float>& src)
    {
        std::vector<float> out (std::max<size_t> (taps, 16), 0.0f);
        for (size_t i = 0; i < taps; ++i)
        {
            const double centre = (double) first + (double) i * ratio;
            double sum = 0;
            for (long k = (long) std::ceil (centre - reach); k <= (long) (centre + reach); ++k)
            {
                if (k < 0 || k >= (long) src.size()) continue;
                const double d = (double) k - centre, x = kPi * d * cutoff;
                const double sinc = std::fabs (x) < 1e-9 ? 1 : std::sin (x) / x;
                sum += src[(size_t) k] * sinc * cutoff * (0.5 + 0.5 * std::cos (kPi * d / reach));
            }
            out[i] = (float) sum;
        }
        fadeTail (out);
        return out;
    };
    ir->l = convert (l);
    ir->r = convert (r);
    normalise (*ir, fs);
    return ir;
}

CabConvolver::~CabConvolver()
{
    delete pending.load();
    delete retired.load();
}

void CabConvolver::prepare (double fs)
{
    size = (int) maxTaps (fs) + 1;
    history.assign ((size_t) size * 2, 0.0f);
    pos = 0;
    fadeStep = (float) (1.0 / (0.02 * fs));
    // Responses belong to one sample rate: start clean and wait for the next publish.
    current.reset();
    incoming.reset();
    delete pending.exchange (nullptr);
    delete retired.exchange (nullptr);
    fade = 0;
}

void CabConvolver::reset() { std::fill (history.begin(), history.end(), 0.0f); }

void CabConvolver::publish (std::unique_ptr<IrSet> next)
{
    if (next == nullptr) return;
    delete retired.exchange (nullptr);
    delete pending.exchange (next.release());
}

float CabConvolver::dot (const float* a, const float* b, int n)
{
    constexpr int W = 16; // independent sums so the compiler can vectorise without fast-math
    float s[W] = {};
    int i = 0;
    for (; i + W <= n; i += W)
        for (int k = 0; k < W; ++k) s[k] += a[i + k] * b[i + k];
    float total = 0;
    for (; i < n; ++i) total += a[i] * b[i];
    for (float x : s) total += x;
    return total;
}

void CabConvolver::process (const float* in, float* l, float* r, int n)
{
    if (incoming == nullptr && retired.load() == nullptr)
        if (auto* p = pending.exchange (nullptr))
        {
            if (current == nullptr) current.reset (p);
            else { incoming.reset (p); fade = 0; }
        }

    for (int i = 0; i < n; ++i)
    {
        pos = (pos == 0 ? size : pos) - 1;
        history[(size_t) pos] = history[(size_t) (pos + size)] = in[i];
        if (current == nullptr) { l[i] = r[i] = 0; continue; }
        const float* h = history.data() + pos;
        l[i] = dot (h, current->l.data(), (int) current->l.size());
        r[i] = dot (h, current->r.data(), (int) current->r.size());
        if (incoming != nullptr)
        {
            l[i] = lerp (l[i], dot (h, incoming->l.data(), (int) incoming->l.size()), fade);
            r[i] = lerp (r[i], dot (h, incoming->r.data(), (int) incoming->r.size()), fade);
            fade += fadeStep;
            if (fade >= 1)
            {
                retired.store (current.release());
                current = std::move (incoming);
            }
        }
    }
}
} // namespace mdsp
