#include "TestSignals.h"
#include "Tuner.h"
#include <atomic>
#include <chrono>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#if defined(__SSE__)
 #include <xmmintrin.h>
#endif

static std::atomic<bool> watching { false };
static std::atomic<int> allocations { 0 };
void* operator new (size_t n) { if (watching) ++allocations; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { if (watching && p) ++allocations; std::free (p); }
void operator delete (void* p, size_t) noexcept { if (watching && p) ++allocations; std::free (p); }

static int failures = 0;
#define CHECK(cond, ...) do { const bool ok_ = (cond); std::printf ("  %s ", ok_ ? "ok  " : "FAIL"); std::printf (__VA_ARGS__); std::printf ("\n"); if (! ok_) ++failures; } while (0)

static std::vector<float> sine (double fs, double f, double sec, double a)
{
    std::vector<float> x ((size_t) (fs * sec));
    for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (a * std::sin (2 * kPi * f * (double) i / fs));
    return x;
}

static void oversampler()
{
    std::printf ("oversampler\n");
    for (double fs : { 48000.0, 96000.0 })
    {
        Oversampler o; o.prepare (fs);
        int peak = 0; float best = 0;
        for (int i = 0; i < 200; ++i) { const float y = o.process (i == 0 ? 1.0f : 0.0f, [] (float s) { return s; }); if (y > best) { best = y; peak = i; } }
        CHECK (std::abs (peak - o.latency()) <= 1, "%.0f Hz: reported latency %d, measured %d samples", fs, o.latency(), peak);
        for (double f : { 100.0, 10000.0, 18000.0 })
        {
            o.reset();
            auto x = sine (fs, f, 0.2, 0.5);
            for (auto& s : x) s = o.process (s, [] (float v) { return v; });
            const double db = 20 * std::log10 (tone (x, 2000, 4800, fs, f) / 0.5);
            CHECK (std::fabs (db) < 0.3, "%.0f Hz: %.0f Hz passes at %+.3f dB", fs, f, db);
        }
    }
}

/** Solves the tone network directly as a circuit and compares it with the closed-form filter. */
static void toneStack()
{
    std::printf ("tone stack against a nodal circuit solution\n");
    using C = std::complex<double>;
    const ToneStackParts p { 250e3, 1e6, 25e3, 56e3, 250e-12, 20e-9, 20e-9 };
    const double fs = 768000;
    double worst = 0;
    for (double t : { 0.1, 0.5, 0.9 }) for (double m : { 0.1, 0.5, 0.9 }) for (double l : { 0.05, 0.5, 0.95 })
    {
        ToneStack ts; ts.set (fs, p, t, m, l);
        std::vector<float> h (1 << 17);
        ts.reset();
        for (size_t i = 0; i < h.size(); ++i) h[i] = ts.process (i == 0 ? 1.0f : 0.0f);
        for (double f : { 100.0, 700.0, 5000.0 })
        {
            // Nodes: 0 top of treble pot, 1 after slope resistor, 2 treble/bass junction, 3 bass/mid junction, 4 mid wiper, 5 output.
            const C s (0, 2 * kPi * f);
            C A[6][7] = {};
            auto link = [&A] (int a, int b, C y) { A[a][a] += y; if (b >= 0) { A[b][b] += y; A[a][b] -= y; A[b][a] -= y; } };
            auto source = [&A] (int a, C y) { A[a][a] += y; A[a][6] += y; };
            source (0, s * p.c1); source (1, 1 / p.r4);
            link (0, 5, 1 / ((1 - t) * p.r1)); link (5, 2, 1 / (t * p.r1));
            link (1, 2, s * p.c2); link (2, 3, 1 / (l * p.r2));
            link (3, 4, 1 / ((1 - m) * p.r3)); link (4, -1, 1 / (m * p.r3)); link (1, 4, s * p.c3);
            for (int i = 0; i < 6; ++i) for (int j = 0; j < 6; ++j) if (j != i) { const C k = A[j][i] / A[i][i]; for (int c = i; c < 7; ++c) A[j][c] -= k * A[i][c]; }
            const double expected = std::abs (A[5][6] / A[5][5]);
            C acc = 0;
            for (size_t i = 0; i < h.size(); ++i) acc += (double) h[i] * std::polar (1.0, -2 * kPi * f * (double) i / fs);
            worst = std::max (worst, std::fabs (20 * std::log10 (std::abs (acc) / expected)));
        }
    }
    CHECK (worst < 0.2, "largest difference over 81 settings %.3f dB", worst);
}

static void tuner()
{
    std::printf ("tuner\n");
    Tuner t;
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        double worst = 0; bool valid = true;
        for (double f : { 30.87, 41.2, 55.0, 73.42, 82.41, 110.0, 146.83, 196.0, 246.94, 329.63, 659.26, 1046.5 })
            for (double cents : { -30.0, 0.0, 17.0 })
            {
                const double hz = f * std::pow (2.0, cents / 1200);
                std::vector<float> x ((size_t) Tuner::windowFor (fs));
                for (size_t i = 0; i < x.size(); ++i)
                    for (int h = 1; h <= 6; ++h) x[i] += (float) (0.05 * (h == 1 ? 0.6 : 1.0 / h) * std::sin (2 * kPi * hz * h * (double) i / fs + h));
                const auto p = t.detect (x.data(), (int) x.size(), fs);
                valid = valid && p.valid;
                worst = std::max (worst, std::fabs (1200 * std::log2 (p.hz / hz)));
            }
        CHECK (valid && worst < 1.0, "%.0f Hz: low B to high C, worst error %.2f cents", fs, worst);
    }
    std::vector<float> quiet (8160, 0.0f);
    CHECK (! t.detect (quiet.data(), 8160, 48000).valid, "silence reads as no note");
}

/** RMS with lows discounted roughly as the ear does, so bass and guitar rigs can be compared. */
static double loudness (std::vector<float> x)
{
    Biquad hp, sh; hp.highPass (48000, 90, 0.5); sh.highShelf (48000, 1500, 4);
    for (auto& s : x) s = sh.process (hp.process (s));
    return rmsDb (x);
}

static void levels()
{
    std::printf ("matched loudness, same riff through every amp at default settings\n");
    double lo = 99, hi = -99;
    for (int rig = 0; rig < kNumRigs; ++rig)
        for (int m = 0; m < 3; ++m)
        {
            Engine e; auto v = rigDefaults (rig); v[AmpModel] = (float) m;
            setup (e, 48000, rig, v);
            const auto o = render (e, phrase (rig, 48000));
            const double db = loudness (o.l);
            float pk = 0; for (float s : o.l) pk = std::max (pk, std::fabs (s));
            std::printf ("       %-7s %-7s %6.1f dB weighted, peak %.2f\n", rigInfo (rig).name, rigInfo (rig).amps[(size_t) m], db, pk);
            lo = std::min (lo, db); hi = std::max (hi, db);
        }
    CHECK (hi - lo < 3.0 && hi < -13 && lo > -22, "spread %.1f dB, between %.1f and %.1f", hi - lo, lo, hi);
}

static double harmonicDb (int rig, int model, double amp)
{
    Engine e; auto v = rigDefaults (rig);
    v[AmpModel] = (float) model; v[CabOn] = 0; v[ReverbOn] = 0; v[DriveOn] = 0; v[EqOn] = 0;
    GlobalValues g = globalDefaults(); g[GateOn] = 0;
    setup (e, 48000, rig, v, g);
    const auto o = render (e, sine (48000, 220, 0.6, amp));
    double h = 0;
    for (int k = 2; k < 12; ++k) h += std::pow (tone (o.l, 14400, 12000, 48000, 220 * k), 2);
    return 20 * std::log10 (std::sqrt (h) / tone (o.l, 14400, 12000, 48000, 220));
}

static void character()
{
    std::printf ("character: harmonic level relative to the fundamental\n");
    const double soft = harmonicDb (Ember, 1, 0.02), hard = harmonicDb (Ember, 1, 0.4);
    CHECK (hard - soft > 10, "Cinder cleans up with a light touch: %.1f dB soft, %.1f dB hard", soft, hard);
    const double clean = harmonicDb (Ember, 0, 0.15);
    CHECK (clean < -20, "Hearth stays clean at medium level: %.1f dB", clean);

    // A saturated lead sound barely changes level when the player hits four times harder.
    auto loud = [] (int rig, int model, double amp)
    {
        Engine e; auto v = rigDefaults (rig); v[AmpModel] = (float) model; v[ReverbOn] = 0;
        setup (e, 48000, rig, v);
        const auto o = render (e, sine (48000, 220, 0.6, amp));
        return rmsDb (o.l, 14400);
    };
    const double lead = loud (Girder, 2, 0.24) - loud (Girder, 2, 0.06), open = loud (Ember, 0, 0.24) - loud (Ember, 0, 0.06);
    CHECK (lead < 3 && open > 9, "12 dB harder picking: Forge rises %.1f dB, Hearth rises %.1f dB", lead, open);
}

static void aliasing()
{
    std::printf ("aliasing\n");
    Engine e; auto v = rigDefaults (Girder);
    v[CabOn] = 0; v[EqOn] = 0; v[AmpGain] = 8;
    GlobalValues g = globalDefaults(); g[GateOn] = 0;
    setup (e, 48000, Girder, v, g);
    const double f = 2489.0;
    const auto o = render (e, sine (48000, f, 0.8, 0.3));
    double worst = 0;
    const double ref = tone (o.l, 12000, 24000, 48000, f);
    for (double q = 150; q < 12000; q += 37)
    {
        const double k = std::round (q / f) * f;
        if (std::fabs (q - k) > 60) worst = std::max (worst, tone (o.l, 12000, 24000, 48000, q));
    }
    const double db = 20 * std::log10 (worst / ref);
    CHECK (db < -45, "loudest non-harmonic part of a 2.5 kHz tone at high gain: %.1f dB", db);
}

static void cabs()
{
    std::printf ("cabinet responses\n");
    for (int rig = 0; rig < kNumRigs; ++rig)
        for (int c = 0; c < 2; ++c)
        {
            auto v = rigDefaults (rig); v[CabModel] = (float) c;
            const auto ir = designCab (rig, v, 48000);
            std::vector<float> h = ir->l; h.resize (4800);
            size_t pk = 0; for (size_t i = 0; i < h.size(); ++i) if (std::fabs (h[i]) > std::fabs (h[pk])) pk = i;
            auto at = [&h] (double f) { std::complex<double> a = 0; for (size_t i = 0; i < h.size(); ++i) a += (double) h[i] * std::polar (1.0, -2 * kPi * f * (double) i / 48000); return 20 * std::log10 (std::abs (a) + 1e-9); };
            CHECK (pk < 24 && at (10000) < at (2500) - 15 && at (rig == Fathom ? 18 : 30) < at (rig == Fathom ? 70 : 120) - 6, "%s: peak at %zu samples, 30/120/2.5k/10k Hz = %.1f/%.1f/%.1f/%.1f dB",
                   rigInfo (rig).cabs[(size_t) c], pk, at (30), at (120), at (2500), at (10000));
        }
    // A loaded response keeps its tone when resampled.
    std::vector<float> src (3000);
    for (size_t i = 0; i < src.size() - 400; ++i) src[i + 400] = (float) (std::exp (-(double) i / 200) * std::sin (2 * kPi * 1000 * (double) i / 44100));
    const auto ir = conditionIr (src, src, 44100, 96000);
    double best = 0, bestF = 0;
    for (double f = 500; f < 2000; f += 5) { const double a = tone (ir->l, 0, std::min<size_t> (ir->l.size(), 2000), 96000, f); if (a > best) { best = a; bestF = f; } }
    CHECK (std::fabs (bestF - 1000) < 30, "loaded 1 kHz response peaks at %.0f Hz after 44.1 to 96 kHz conversion", bestF);
    CHECK (conditionIr ({}, {}, 44100, 48000) == nullptr && conditionIr (std::vector<float> (64), std::vector<float> (64), 44100, 48000) == nullptr, "empty and silent files are refused");
}

static void wahAndBass()
{
    std::printf ("wah, microphones and bass\n");
    // Where the wah peaks, heel and toe down.
    auto peak = [] (bool bass, float position)
    {
        Wah w; w.prepare (48000, bass); w.set (position, 0, 5, 20, 180);
        std::vector<float> h (24000);
        for (int i = 0; i < 9600; ++i) w.process (0);
        for (size_t i = 0; i < h.size(); ++i) h[i] = w.process (i == 0 ? 1.0f : 0.0f);
        double best = 0, at = 0;
        for (double f = 100; f < 4000; f *= 1.03) { std::complex<double> a = 0; for (size_t i = 0; i < 9600; ++i) a += (double) h[i] * std::polar (1.0, -2 * kPi * f * (double) i / 48000); if (std::abs (a) > best) { best = std::abs (a); at = f; } }
        return std::pair (at, 20 * std::log10 (best));
    };
    for (bool bass : { false, true })
    {
        const auto heel = peak (bass, 0), toe = peak (bass, 10);
        CHECK (toe.first > heel.first * 4 && std::fabs (toe.second - heel.second) < 4 && toe.second > 2 && toe.second < 12, "%s wah sweeps %.0f to %.0f Hz, peaks %+.1f and %+.1f dB", bass ? "bass" : "guitar", heel.first, toe.first, heel.second, toe.second);
    }
    auto travel = [] (float amp) { Wah w; w.prepare (48000, false); w.set (2, 1, 5, 10, 150); float m = 0; for (float s : sine (48000, 200, 0.4, amp)) { w.process (s); m = std::max (m, w.travel()); } for (int i = 0; i < 48000; ++i) w.process (0); return std::pair (m, w.travel()); };
    const auto soft = travel (0.02f), hard = travel (0.3f);
    CHECK (hard.first > 0.8f && soft.first < 0.5f && std::fabs (hard.second - 0.2f) < 0.02f, "auto-wah opens to %.2f softly played, %.2f hard, and returns to %.2f", soft.first, hard.first, hard.second);

    auto v = rigDefaults (Ember);
    v[MicAPan] = -100; v[MicBPan] = 100;
    auto ir = designCab (Ember, v, 48000);
    v[MicBOn] = 0;
    auto solo = designCab (Ember, v, 48000);
    CHECK (rmsDb (ir->r) > -80 && rmsDb (solo->r) < -150 && rmsDb (solo->l) > -80, "hard-panned mics stay on their own sides, and a mic that is off is silent");
    v = rigDefaults (Ember); v[MicBType] = v[MicAType]; v[MicBPos] = v[MicAPos]; v[MicBDist] = v[MicADist]; v[MicBLevel] = v[MicALevel]; v[MicAPan] = v[MicBPan] = 0; v[MicBPhase] = 1;
    CHECK (rmsDb (designCab (Ember, v, 48000)->l) < -120, "identical mics with one flipped cancel, as they should");

    // The bass rig must carry a low E and low B, and its grit must leave the fundamental alone.
    for (int m = 0; m < 3; ++m)
    {
        Engine e; auto b = rigDefaults (Fathom); b[AmpModel] = (float) m;
        setup (e, 48000, Fathom, b);
        auto level = [&e] (double f) { e.reset(); const auto o = render (e, sine (48000, f, 1, 0.15)); return 20 * std::log10 (tone (o.l, 24000, 19200, 48000, f)); };
        const double low = level (31), e1 = level (41.2), mid = level (110);
        CHECK (e1 > mid - 7 && low > mid - 12, "%s: low B %.1f, low E %.1f, A two octaves up %.1f dB", rigInfo (Fathom).amps[(size_t) m], low, e1, mid);
    }
}

static void gateAndSwitching()
{
    std::printf ("gate and switching\n");
    std::mt19937 rng (3); std::normal_distribution<float> nd (0, 1.0e-4f);
    std::vector<float> hiss (96000); for (auto& s : hiss) s = nd (rng);
    auto run = [&] (float on) { Engine e; GlobalValues g = globalDefaults(); g[GateOn] = on; setup (e, 48000, Girder, rigDefaults (Girder), g); const auto o = render (e, hiss); return rmsDb (o.l, 48000); };
    const double closed = run (1), openDb = run (0);
    CHECK (closed < -100 && openDb > -70, "-80 dBFS input hiss through Forge: %.0f dBFS ungated, %.0f gated", openDb, closed);

    // Biggest sample-to-sample step while changing rigs and amps must not exceed that of normal playing.
    Engine e; std::array<RigValues, kNumRigs> v { rigDefaults (0), rigDefaults (1), rigDefaults (2) };
    for (auto& r : v) { r[ReverbOn] = 0; r[AmpGain] = 3; }
    GlobalValues g = globalDefaults(); g[GateOn] = 0;
    setup (e, 48000, 0, v[0], g);
    e.snap (v, g);
    const auto x = sine (48000, 196, 4, 0.1);
    std::vector<float> l (x.size()), r (x.size());
    float steady = 0, change = 0;
    for (size_t i = 0; i + 128 <= x.size(); i += 128)
    {
        const size_t b = i / 128;
        const bool active = b % 100 < 25 && b >= 100;
        if (b >= 100 && b % 100 == 0)
        {
            const size_t k = b / 100;
            if (k % 3 == 0) g[RigSelect] = (float) (((int) g[RigSelect] + 1) % kNumRigs);
            else for (auto& q : v) { if (k % 3 == 1) q[AmpModel] = (float) (k % 2); else q[CabModel] = 1 - q[CabModel]; }
            e.setGlobals (g);
            for (int q = 0; q < kNumRigs; ++q) { e.setRig (q, v[(size_t) q]); if (k % 3 == 2) e.publishIr (q, designCab (q, v[(size_t) q], 48000)); }
        }
        e.process (x.data() + i, l.data() + i, r.data() + i, 128);
        for (size_t j = i + (i == 0); j < i + 128; ++j) { auto& m = active ? change : steady; if (b > 20) m = std::max (m, std::fabs (l[j] - l[j - 1])); }
    }
    CHECK (change < steady * 1.35f, "largest step: %.4f playing, %.4f while switching rig, amp and cabinet", steady, change);
}

static void abuse()
{
    std::printf ("random settings, rates and block sizes\n");
    std::mt19937 rng (99); std::uniform_real_distribution<float> u (0, 1);
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        Engine e; setup (e, fs, 0, rigDefaults (0));
        const auto x = riff (fs, 0.9f);
        std::vector<float> l (4096), r (4096);
        bool sane = true; float pk = 0; int allocs = 0;
        size_t i = 0;
        for (int b = 0; i + 4096 < x.size() / 2; ++b)
        {
            if (b % 7 == 0)
            {
                GlobalValues g; for (int p = 0; p < kNumGlobalParams; ++p) { const auto& s = globalParam (p); g[(size_t) p] = lerp (s.min, s.max, u (rng)); if (s.kind == Kind::toggle || s.kind == Kind::choice) g[(size_t) p] = std::round (g[(size_t) p]); }
                e.setGlobals (g);
                for (int q = 0; q < kNumRigs; ++q)
                {
                    RigValues v; for (int p = 0; p < kNumRigParams; ++p) { const auto& s = rigParam (p); const float z = u (rng); v[(size_t) p] = z < 0.15f ? s.min : z > 0.85f ? s.max : lerp (s.min, s.max, z); if (s.kind == Kind::toggle || s.kind == Kind::choice) v[(size_t) p] = std::round (v[(size_t) p]); }
                    e.setRig (q, v);
                    if (b % 21 == 0) e.publishIr (q, designCab (q, v, fs));
                }
            }
            const int n = 1 + (int) (u (rng) * (b % 5 == 0 ? 4000 : 300));
            allocations = 0; watching = true;
            e.process (x.data() + i, l.data(), r.data(), n);
            watching = false; allocs += allocations;
            for (int k = 0; k < n; ++k) { sane = sane && std::isfinite (l[(size_t) k]) && std::isfinite (r[(size_t) k]); pk = std::max ({ pk, std::fabs (l[(size_t) k]), std::fabs (r[(size_t) k]) }); }
            i += (size_t) n;
        }
        CHECK (sane && pk <= 1.0f && allocs == 0, "%.0f Hz: finite, peak %.2f, %d allocations on the audio path", fs, pk, allocs);
    }
    Engine e; setup (e, 48000, 1, rigDefaults (1));
    std::vector<float> x = riff (48000); x[1000] = NAN; x[1001] = INFINITY;
    const auto o = render (e, x);
    CHECK (std::isfinite (rmsDb (o.l)) && rmsDb (o.l, 96000) > -40, "recovers from bad input samples");
}

static void speed()
{
    std::printf ("speed\n");
    for (double fs : { 48000.0, 96000.0 })
    {
        auto v = rigDefaults (Girder);
        for (int p : { WahOn, CompOn, BoostOn, DriveOn, DistOn, ModOn, EqOn, DelayOn, ReverbOn }) v[(size_t) p] = 1;
        Engine e; setup (e, fs, Girder, v);
        const auto x = riff (fs);
        const auto t0 = std::chrono::steady_clock::now();
        render (e, x, 64);
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        CHECK (s < 6 * 0.6, "%.0f Hz, everything on: %.1f%% of one core on this machine", fs, 100 * s / 6);
    }
}

int main (int argc, char** argv)
{
   #if defined(__SSE__)
    _mm_setcsr (_mm_getcsr() | 0x8040); // flush denormals, as the app does
   #endif
    struct { const char* name; void (*fn)(); } all[] = { { "oversampler", oversampler }, { "tonestack", toneStack }, { "tuner", tuner }, { "levels", levels },
        { "character", character }, { "aliasing", aliasing }, { "cabs", cabs }, { "wahbass", wahAndBass }, { "switching", gateAndSwitching }, { "abuse", abuse }, { "speed", speed } };
    for (auto& t : all) if (argc < 2 || std::strcmp (argv[1], t.name) == 0) t.fn();
    std::printf (failures ? "\n%d check(s) failed\n" : "\nAll checks passed\n", failures);
    return failures ? 1 : 0;
}
