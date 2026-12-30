#include "Engine.h"

namespace mdsp
{
static Voicing voicingFor (int rig) { return rig == Girder ? Voicing::tight : rig == Fathom ? Voicing::bass : Voicing::open; }

Rig::Rig (int rigId) : id (rigId), boost (voicingFor (rigId)), drive (voicingFor (rigId))
{
    now = target = rigDefaults (id);
}

void Rig::prepare (double rate)
{
    fs = rate;
    over.prepare (fs);
    const double hi = fs * over.getFactor();
    wah.prepare (fs, id == Fathom); comp.prepare (fs); filter.prepare (fs, id == Fathom); boost.prepare (fs);
    drive.prepare (hi); dist.prepare (hi); amp.prepare (hi);
    trem.prepare (fs); chorus.prepare (fs, id == Fathom); echo.prepare (fs); reverb.prepare (fs);
    cab.prepare (fs);
    glide = (float) (1 - std::exp (-kTick / (fs * 0.012)));
    snapTo (target);
    reset();
}

void Rig::reset()
{
    wah.reset(); comp.reset(); filter.reset(); boost.reset(); drive.reset(); dist.reset(); amp.reset(); over.reset();
    chorus.reset(); cab.reset(); echo.reset(); reverb.reset();
    for (auto& ch : eq) for (auto& b : ch) b.reset();
}

void Rig::snapTo (const RigValues& v)
{
    now = target = v;
    model = (int) std::lround (v[AmpModel]);
    space = (int) std::lround (v[ReverbType]);
    duck = 1;
    update (true);
}

void Rig::update (bool all)
{
    for (size_t i = 0; i < kNumRigParams; ++i)
    {
        const float d = target[i] - now[i];
        moved[i] = all || d != 0;
        const float span = rigParam ((int) i).max - rigParam ((int) i).min;
        now[i] = std::fabs (d) < 1.0e-4f * span ? target[i] : now[i] + glide * d;
    }

    // Changing the amp or reverb type fades the chain out for a moment instead of clicking.
    const int wantModel = (int) std::lround (target[AmpModel]), wantSpace = (int) std::lround (target[ReverbType]);
    bool swapped = false;
    if (wantModel != model || wantSpace != space)
    {
        duck = std::max (0.0f, duck - (float) (kTick / (fs * 0.006)));
        if (duck <= 0)
        {
            if (wantModel != model) amp.reset();
            if (wantSpace != space) reverb.reset();
            model = wantModel; space = wantSpace;
            swapped = true;
        }
    }
    else duck = std::min (1.0f, duck + (float) (kTick / (fs * 0.006)));

    auto any = [this] (int a, int b) { for (int i = a; i <= b; ++i) if (moved[(size_t) i]) return true; return false; };
    auto v = [this] (int p) { return now[(size_t) p]; };

    if (any (WahPosition, WahRelease))    wah.set (v (WahPosition), v (WahAuto), v (WahSense), v (WahAttack), v (WahRelease));
    if (any (CompSustain, CompLevel))     comp.set (v (CompSustain), v (CompAttack), v (CompLevel));
    if (any (FilterSense, FilterReso))    filter.set (v (FilterSense), v (FilterRange), v (FilterReso));
    if (any (BoostLevel, BoostShape))     boost.set (v (BoostLevel), v (BoostShape));
    if (any (DriveGain, DriveLevel))      drive.set (v (DriveGain), v (DriveTone), v (DriveLevel));
    if (any (DistGain, DistLevel))        dist.set (v (DistGain), v (DistTone), v (DistLevel));
    if (swapped || any (AmpGain, AmpLevel))
        amp.set (ampVoice (id, model), v (AmpGain), v (AmpBass), v (AmpMid), v (AmpTreble), v (AmpPresence), v (AmpDepth), v (AmpMaster), v (AmpLevel));
    if (any (ModRate, ModDepth)) { trem.set (v (ModRate), v (ModDepth)); chorus.set (v (ModRate), v (ModDepth)); }
    if (any (Eq1, EqHighCut))
        for (auto& ch : eq)
        {
            const auto& f = rigInfo (id).eqFreqs;
            for (size_t i = 0; i < 7; ++i) ch[i].peak (fs, f[i], 1.1, v (Eq1 + (int) i));
            ch[7].highPass (fs, v (EqLowCut), 0.707);
            ch[8].lowPass (fs, v (EqHighCut), 0.707);
        }
    if (any (DelayTime, DelayPingPong))   echo.set (v (DelayTime), v (DelayFeedback), v (DelayTone), v (DelayMix), v (DelayPingPong));
    if (swapped || any (ReverbDecay, ReverbMix)) reverb.set (space, v (ReverbDecay), v (ReverbTone), v (ReverbPre), v (ReverbMix));
}

void Rig::process (const float* in, const float* gate, float* l, float* r, int n)
{
    const float duckFrom = duck;
    update (false);
    const RigInfo& info = rigInfo (id);

    // A block that is fully off costs nothing, and starts from silence when it comes back.
    auto awake = [this] (size_t slot, int param, auto& block)
    {
        const bool live = on (param);
        if (! live && ! asleep[slot]) block.reset();
        asleep[slot] = ! live;
        return live;
    };
    const float cM = now[CompOn], fM = now[FilterOn], bM = now[BoostOn], dM = now[DriveOn], tM = now[DistOn];
    const float wM = now[WahOn];
    const bool wOn = awake (7, WahOn, wah);
    const bool cOn = awake (0, CompOn, comp), fOn = info.hasFilter && awake (1, FilterOn, filter), bOn = awake (2, BoostOn, boost);
    const bool dOn = awake (3, DriveOn, drive), tOn = info.hasDist && awake (4, DistOn, dist);
    const bool mOn = on (ModOn), delayOn = awake (5, DelayOn, echo), verbOn = awake (6, ReverbOn, reverb);

    std::array<float, kTick> mono;
    for (int i = 0; i < n; ++i)
    {
        float x = in[i];
        if (wOn) x = lerp (x, wah.process (x), wM);
        if (cOn) x = lerp (x, comp.process (x), cM);
        if (fOn) x = lerp (x, filter.process (x), fM);
        if (bOn) x = lerp (x, boost.process (x), bM);
        x = over.process (x, [&] (float s)
        {
            if (dOn) s = lerp (s, drive.process (s), dM);
            if (tOn) s = lerp (s, dist.process (s), tM);
            return amp.process (s);
        });
        x *= gate[i];
        if (mOn && id == Ember) x = lerp (x, trem.process (x), now[ModOn]);
        mono[(size_t) i] = x;
    }

    const float cabM = now[CabOn];
    cab.process (mono.data(), l, r, n);
    for (int i = 0; i < n; ++i)
    {
        float a = lerp (mono[(size_t) i], l[i], cabM), b = lerp (mono[(size_t) i], r[i], cabM);
        if (on (EqOn))
        {
            float ea = a, eb = b;
            for (auto& f : eq[0]) ea = f.process (ea);
            for (auto& f : eq[1]) eb = f.process (eb);
            a = lerp (a, ea, now[EqOn]);
            b = lerp (b, eb, now[EqOn]);
        }
        if (mOn && id != Ember)
        {
            float ca = a, cb = b;
            chorus.process (ca, cb);
            a = lerp (a, ca, now[ModOn]); b = lerp (b, cb, now[ModOn]);
        }
        if (delayOn)
        {
            float da = a, db = b;
            echo.process (da, db);
            a = lerp (a, da, now[DelayOn]); b = lerp (b, db, now[DelayOn]);
        }
        if (verbOn)
        {
            float ra = a, rb = b;
            reverb.process (ra, rb);
            a = lerp (a, ra, now[ReverbOn]); b = lerp (b, rb, now[ReverbOn]);
        }
        const float k = lerp (duckFrom, duck, (float) (i + 1) / (float) n);
        l[i] = a * k;
        r[i] = b * k;
    }
}

Engine::Engine() : rigs { Rig (Ember), Rig (Girder), Rig (Fathom) }, globals (globalDefaults()), recent (16384) {}

void Engine::prepare (double rate)
{
    fs = rate;
    for (auto& r : rigs) r.prepare (fs);
    gate.prepare (fs);
    dbl.prepare (fs);
    dcIn.set (fs, 18);
    duckStep = (float) (1 / (fs * 0.008));
    smooth = (float) (1 - std::exp (-1 / (fs * 0.01)));
    active = choiceIndex (globals[RigSelect], kNumRigs);
    inGain = dbToGain (globals[InputGain]);
    outGain = dbToGain (globals[OutputGain]);
    reset();
}

void Engine::reset()
{
    for (auto& r : rigs) r.reset();
    gate.reset(); dbl.reset(); dcIn.reset();
    duck = 1;
}

void Engine::snap (const std::array<RigValues, kNumRigs>& r, const GlobalValues& g)
{
    globals = g;
    for (size_t i = 0; i < kNumRigs; ++i) rigs[i].snapTo (r[i]);
    active = choiceIndex (g[RigSelect], kNumRigs);
    inGain = dbToGain (g[InputGain]);
    outGain = dbToGain (g[OutputGain]);
    doubler = g[DoublerOn] * g[DoublerWidth] * 0.01f;
}

void Engine::copyRecentInput (float* dest, int n) const
{
    const unsigned size = (unsigned) recent.size(), end = recentPos.load (std::memory_order_acquire);
    for (int i = 0; i < n; ++i) dest[i] = recent[(end - (unsigned) n + (unsigned) i) % size].load (std::memory_order_relaxed);
}

void Engine::process (const float* in, float* outL, float* outR, int total)
{
    const float inTarget = dbToGain (globals[InputGain]), outTarget = dbToGain (globals[OutputGain]);
    const float dblTarget = globals[DoublerOn] * globals[DoublerWidth] * 0.01f;
    gate.set (globals[GateOn] > 0.5f, globals[GateThreshold]);
    const int wanted = choiceIndex (globals[RigSelect], kNumRigs);
    float peakIn = 0, peakOut = 0;

    for (int start = 0; start < total; start += kTick)
    {
        const int n = std::min (kTick, total - start);
        std::array<float, kTick> x, g;
        unsigned w = recentPos.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            float s = in[start + i];
            if (! std::isfinite (s)) s = 0;
            recent[w++ % recent.size()].store (s, std::memory_order_relaxed);
            inGain += smooth * (inTarget - inGain);
            s = std::clamp (inGain * dcIn.high (s), -8.0f, 8.0f);
            peakIn = std::max (peakIn, std::fabs (s));
            x[(size_t) i] = s;
            g[(size_t) i] = gate.process (s);
        }
        recentPos.store (w, std::memory_order_release);

        float* l = outL + start;
        float* r = outR + start;
        rigs[(size_t) active].process (x.data(), g.data(), l, r, n);

        bool sane = true;
        for (int i = 0; i < n; ++i)
        {
            duck = wanted == active ? std::min (1.0f, duck + duckStep) : std::max (0.0f, duck - duckStep);
            outGain += smooth * (outTarget - outGain);
            doubler += smooth * (dblTarget - doubler);
            float a = l[i], b = r[i];
            dbl.process (a, b, doubler);
            auto limit = [] (float s) { const float m = std::fabs (s); return m <= 0.8f ? s : std::copysign (0.8f + 0.2f * softClip ((m - 0.8f) * 5.0f), s); };
            a = limit (a * outGain * duck);
            b = limit (b * outGain * duck);
            sane = sane && std::isfinite (a) && std::isfinite (b);
            peakOut = std::max ({ peakOut, std::fabs (a), std::fabs (b) });
            l[i] = a;
            r[i] = b;
        }
        if (! sane)
        {
            std::fill (l, l + n, 0.0f);
            std::fill (r, r + n, 0.0f);
            peakOut = 0;
            reset();
        }
        if (wanted != active && duck <= 0)
        {
            active = wanted;
            rigs[(size_t) active].reset();
        }
    }

    if (peakIn > inPeak.load())   inPeak.store (peakIn);
    if (peakOut > outPeak.load()) outPeak.store (peakOut);
    gateState.store (gate.currentGain());
    wahState.store (rigs[(size_t) active].wahTravel());
}
} // namespace mdsp
