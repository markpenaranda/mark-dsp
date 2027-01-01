#include "VisualView.h"
#include "Gear.h"

using namespace juce;
using namespace mdsp;
using gear::Page;

namespace
{
template <size_t N> StringArray names (const std::array<const char*, N>& a) { StringArray s; for (auto* n : a) s.add (n); return s; }

void spread (Rectangle<int> r, const std::vector<Control*>& items)
{
    const int w = r.getWidth() / jmax (1, (int) items.size());
    for (auto* c : items) c->setBounds (r.removeFromLeft (w));
}

/** Keeps detailed artwork as a bitmap at screen resolution, redrawn only when its key or scale changes. */
class Artwork
{
public:
    template <typename Fn> void draw (Graphics& g, Rectangle<int> area, int newKey, Fn&& paint)
    {
        const float s = jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const int w = roundToInt ((float) area.getWidth() * s), h = roundToInt ((float) area.getHeight() * s);
        if (newKey != key || image.getWidth() != w || image.getHeight() != h)
        {
            key = newKey;
            image = Image (Image::ARGB, jmax (1, w), jmax (1, h), true);
            Graphics ig (image);
            ig.addTransform (AffineTransform::scale (s));
            paint (ig);
        }
        g.drawImage (image, area.toFloat());
    }
private:
    Image image;
    int key = -1;
};

/** Transparent click area over a drawn footswitch. */
class Stomp final : public Button
{
public:
    Stomp (RangedAudioParameter& p, const String& name) : Button (name)
    {
        setClickingTogglesState (true);
        setMouseCursor (MouseCursor::PointingHandCursor);
        setTooltip ("Turn " + name + " on or off");
        link = std::make_unique<ButtonParameterAttachment> (p, *this);
    }
    void paintButton (Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (2);
        if (down || over) { g.setColour ((down ? Colours::black : Colours::white).withAlpha (down ? 0.22f : 0.10f)); g.fillRoundedRectangle (r, 14); }
        if (hasKeyboardFocus (false)) { g.setColour (Colours::white); g.drawRoundedRectangle (r, 14, 2); }
    }
private:
    std::unique_ptr<ButtonParameterAttachment> link;
};

/** Base for each page: owns its controls. */
class Sheet : public Component
{
public:
    Sheet (Processor& p, int r) : proc (p), rig (r) {}
    virtual void tick() {}
protected:
    template <typename T, typename... Args> T* make (Args&&... args)
    {
        auto c = std::make_unique<T> (std::forward<Args> (args)...);
        auto* raw = c.get();
        addAndMakeVisible (raw);
        owned.push_back (std::move (c));
        return raw;
    }
    RangedAudioParameter& param (int p) const { return proc.rigParameter (rig, p); }
    float value (int p) const                 { return proc.readRig (rig)[(size_t) p]; }
    const Theme& theme() const                { return themeFor (rig); }
    Control* knob (int p, Colour ink, const char* label = nullptr)
    {
        auto* c = make<Control> (param (p), label != nullptr ? label : rigParam (p).label);
        c->makeHardware (ink);
        return c;
    }
    Processor& proc;
    const int rig;
private:
    std::vector<std::unique_ptr<Component>> owned;
};

//==============================================================================
class Pedal final : public Sheet
{
public:
    static constexpr int marginX = 30, marginY = 30;

    Pedal (Processor& p, int r, String title, String what, int onParam_, std::vector<int> params, const char* second)
        : Sheet (p, r), name (std::move (title)), role (std::move (what)), onParam (onParam_), finish (gear::pedalFinish (r, onParam_)),
          link (param (onParam_), [this] (float v) { on = v > 0.5f; repaint(); })
    {
        for (size_t i = 0; i < params.size(); ++i) knobs.push_back (knob (params[i], finish.ink, i == 1 ? second : nullptr));
        stomp = make<Stomp> (param (onParam), name);
        link.sendInitialUpdate();
    }
    void resized() override
    {
        const auto l = gear::pedalLayout (rig, body(), (int) knobs.size());
        for (size_t i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (l.knobs[i]);
        stomp->setBounds (l.footswitch);
    }
    void paint (Graphics& g) override
    {
        art.draw (g, getLocalBounds(), on ? 1 : 0, [this] (Graphics& ig) { gear::drawPedal (ig, rig, body().toFloat(), finish, name, role, on); });
    }
private:
    Rectangle<int> body() const { return getLocalBounds().reduced (marginX, marginY); }
    String name, role;
    const int onParam;
    gear::Finish finish;
    bool on = false;
    ParameterAttachment link;
    std::vector<Control*> knobs;
    Stomp* stomp = nullptr;
    Artwork art;
};

class PedalsPage final : public Sheet
{
public:
    PedalsPage (Processor& p, int r) : Sheet (p, r)
    {
        const auto& i = rigInfo (r);
        add (i.comp, "Compressor", CompOn, { CompSustain, CompAttack, CompLevel });
        if (i.hasFilter) add (i.filter, "Touch filter", FilterOn, { FilterSense, FilterRange, FilterReso });
        add (i.boost, "Boost", BoostOn, { BoostLevel, BoostShape }, i.boostShape);
        add (i.drive, "Overdrive", DriveOn, { DriveGain, DriveTone, DriveLevel });
        if (i.hasDist) add (i.dist, "Distortion", DistOn, { DistGain, DistTone, DistLevel });
    }
    void resized() override { for (size_t k = 0; k < pedals.size(); ++k) pedals[k]->setBounds (bodyAt ((int) k).expanded (Pedal::marginX, Pedal::marginY)); }
    void paint (Graphics& g) override
    {
        cables.draw (g, getLocalBounds(), 0, [this] (Graphics& ig)
        {
            const float y = (float) bodyAt (0).getY() + 268;
            for (int k = 0; k <= (int) pedals.size(); ++k)
                gear::drawCable (ig, rig, { k == 0 ? -20.0f : (float) bodyAt (k - 1).getRight() - 6, y }, { k == (int) pedals.size() ? (float) getWidth() + 20 : (float) bodyAt (k).getX() + 6, y });
        });
    }
private:
    void add (const char* name, const char* role, int on, std::vector<int> params, const char* second = nullptr) { pedals.push_back (make<Pedal> (proc, rig, name, role, on, std::move (params), second)); }
    Rectangle<int> bodyAt (int k) const
    {
        if (! Layout::compact) return { 72 + k * 290, 76, 226, 430 };
        const int step = getWidth() / jmax (1, (int) pedals.size());
        return { k * step + (step - 226) / 2, 12, 226, 430 };
    }
    std::vector<Pedal*> pedals;
    Artwork cables;
};

//==============================================================================
/** The rocker itself. Drag anywhere on it: down is toe down. */
class Rocker final : public Sheet, public SettableTooltipClient
{
public:
    Rocker (Processor& p, int r) : Sheet (p, r), link (param (WahPosition), [this] (float v) { rest = v * 0.1f; repaint(); })
    {
        setTooltip ("Drag up or down to rock the wah.");
        setMouseCursor (MouseCursor::UpDownResizeCursor);
        link.sendInitialUpdate();
    }
    void tick() override
    {
        const bool live = value (WahOn) > 0.5f, follows = live && value (WahAuto) > 0.5f;
        const float now = follows ? proc.engine.wahTravel() : rest;
        if (std::abs (now - shown) > 0.002f || live != on) { shown = now; on = live; repaint(); }
    }
    void paint (Graphics& g) override { gear::drawRocker (g, rig, getLocalBounds().toFloat(), shown, on); }
    void mouseDown (const MouseEvent&) override { start = rest; link.beginGesture(); }
    void mouseDrag (const MouseEvent& e) override { link.setValueAsPartOfGesture (10 * jlimit (0.0f, 1.0f, start + (float) e.getDistanceFromDragStartY() / 180.0f)); shown = rest; }
    void mouseUp (const MouseEvent&) override { link.endGesture(); }
private:
    ParameterAttachment link;
    float rest = 0, shown = 0, start = 0;
    bool on = false;
};

/** Little screen that draws what the settings do. */
class Scope final : public Sheet
{
public:
    enum class Kind { wah, eq, mod, delay, reverb };
    Scope (Processor& p, int r, Kind k) : Sheet (p, r), kind (k) { setInterceptsMouseClicks (false, false); }
    void tick() override
    {
        const auto now = proc.readRig (rig);
        const float t = kind == Kind::wah ? proc.engine.wahTravel() : 0;
        if (now != seen || std::abs (t - travel) > 0.004f) { seen = now; travel = t; repaint(); }
    }
    void paint (Graphics& g) override
    {
        const auto v = proc.readRig (rig);
        auto at = [&v] (int p) { return v[(size_t) p]; };
        auto r = getLocalBounds().toFloat().reduced (1);
        const Colour light = rig == Ember ? Colour (0xffffa14a) : rig == Girder ? Colour (0xfff0bd2c) : Colour (0xff59e3d4);
        const float corner = rig == Girder ? 2.0f : 9.0f;
        g.setColour (Colour (0xff0e1113)); g.fillRoundedRectangle (r, corner);
        g.setColour (Colours::black.withAlpha (0.5f)); g.drawRoundedRectangle (r, corner, 2);
        r = r.reduced (12, 10);
        const int onParams[] = { WahOn, EqOn, ModOn, DelayOn, ReverbOn };
        const Colour ink = light.withAlpha (at (onParams[(int) kind]) > 0.5f ? 1.0f : 0.35f);
        g.setColour (light.withAlpha (0.12f));
        for (int i = 1; i < 6; ++i) g.fillRect (r.getX() + r.getWidth() * (float) i / 6, r.getY(), 1.0f, r.getHeight());
        g.fillRect (r.getX(), r.getCentreY(), r.getWidth(), 1.0f);
        Path p;
        const int n = roundToInt (r.getWidth() / 2);
        auto plot = [&] (auto fn) { for (int i = 0; i <= n; ++i) { const float x = (float) i / (float) n; const Point<float> q (r.getX() + x * r.getWidth(), r.getBottom() - jlimit (0.0f, 1.0f, fn (x)) * r.getHeight()); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); } };
        g.setColour (ink);
        switch (kind)
        {
            case Kind::wah:
            {
                const float w = at (WahOn) > 0.5f ? proc.engine.wahTravel() : at (WahPosition) * 0.1f, f0 = (rig == Fathom ? 170.0f : 370.0f) * std::exp2 ((rig == Fathom ? 2.9f : 2.55f) * w), q = 1 / (0.17f + 0.10f * w);
                plot ([=] (float x) { const float f = 60 * std::pow (100.0f, x), d = q * (f / f0 - f0 / f); return 0.10f + 0.8f / std::sqrt (1 + 0.25f * d * d); });
                break;
            }
            case Kind::eq:
            {
                std::array<Biquad, 9> b;
                for (int i = 0; i < 7; ++i) b[(size_t) i].peak (96000, rigInfo (rig).eqFreqs[(size_t) i], 1.1, at (Eq1 + i));
                b[7].highPass (96000, at (EqLowCut), 0.707); b[8].lowPass (96000, at (EqHighCut), 0.707);
                plot ([&] (float x) { double db = 0; const double f = 20 * std::pow (1000.0, (double) x); for (auto& s : b) db += 20 * std::log10 (s.magnitude (96000, f) + 1e-6); return 0.5f + (float) db / 36; });
                break;
            }
            case Kind::mod:
                plot ([&] (float x) { return 0.5f + 0.045f * at (ModDepth) * std::sin (2 * MathConstants<float>::pi * x * jlimit (0.5f, 12.0f, at (ModRate) * 1.5f)); });
                break;
            case Kind::delay:
            {
                float level = 1;
                for (int i = 0; i < 40 && level > 0.02f; ++i)
                {
                    const float x = (float) i * at (DelayTime) / 3000;
                    if (x > 1) break;
                    const float h = (i == 0 ? 1.0f : level * 0.9f) * r.getHeight() * 0.48f;
                    const bool ping = at (DelayPingPong) > 0.5f, up = ! ping || i % 2 == 0 , down = ! ping || i % 2 == 1 || i == 0;
                    g.setColour (ink.withMultipliedAlpha (i == 0 ? 0.5f : 1.0f));
                    if (up) g.fillRect (r.getX() + x * r.getWidth(), r.getCentreY() - h, 4.0f, h);
                    if (down) g.fillRect (r.getX() + x * r.getWidth(), r.getCentreY(), 4.0f, h);
                    if (i > 0) level *= at (DelayFeedback) * 0.01f;
                }
                break;
            }
            case Kind::reverb:
            {
                Random rng (4);
                const float pre = at (ReverbPre) / 1000;
                for (float t = 0; t < 4; t += 0.05f)
                {
                    const float h = std::pow (10.0f, -1.5f * t / at (ReverbDecay)) * (0.72f + 0.28f * rng.nextFloat()) * r.getHeight() * 0.48f;
                    const float x = (t + pre) / 4;
                    if (x < 1) g.fillRect (r.getX() + x * r.getWidth(), r.getCentreY() - h, 2.4f, h * 2);
                }
                break;
            }
        }
        g.strokePath (p, PathStrokeType (2.4f, PathStrokeType::curved));
    }
private:
    const Kind kind;
    RigValues seen {};
    float travel = 0;
};

/** Plate with a title, an on switch and whatever a page lays out inside it. */
class Unit : public Sheet
{
public:
    static constexpr int margin = 26;
    Unit (Processor& p, int r, const String& title, int onParam) : Sheet (p, r) { lamp = make<Lamp> (param (onParam), title, true); }
    void resized() override
    {
        auto b = inside();
        lamp->setBounds (b.removeFromTop (30).withWidth (160));
        b.removeFromTop (8);
        if (layout) layout (b);
    }
    void paint (Graphics& g) override { art.draw (g, getLocalBounds(), 0, [this] (Graphics& ig) { gear::drawPlate (ig, rig, getLocalBounds().reduced (margin).toFloat()); }); }
    void tick() override { if (scope != nullptr) scope->tick(); if (also) also(); }
    Rectangle<int> inside() const { return getLocalBounds().reduced (margin).reduced (Layout::compact ? 28 : 36, Layout::compact ? 16 : 28); }
    using Sheet::knob;
    using Sheet::make;
    using Sheet::param;
    std::function<void (Rectangle<int>)> layout;
    std::function<void()> also;
    Scope* scope = nullptr;
    Lamp* lamp = nullptr;
private:
    Artwork art;
};

class WahPage final : public Sheet
{
public:
    WahPage (Processor& p, int r) : Sheet (p, r)
    {
        rocker = make<Rocker> (p, r);
        unit = make<Unit> (p, r, "Wah", WahOn);
        const auto ink = theme().ink;
        unit->scope = unit->make<Scope> (p, r, Scope::Kind::wah);
        std::vector<Control*> k { unit->knob (WahPosition, ink), unit->knob (WahSense, ink), unit->knob (WahAttack, ink), unit->knob (WahRelease, ink) };
        autoLamp = unit->make<Lamp> (param (WahAuto), "Auto: your picking moves it", true);
        unit->layout = [this, k] (Rectangle<int> b)
        {
            unit->scope->setVisible (! Layout::compact); // no room on a phone, and the rocker shows the same thing
            if (! Layout::compact) unit->scope->setBounds (b.removeFromTop (92));
            b.removeFromTop (8);
            autoLamp->setBounds (b.removeFromTop (32));
            spread (b.removeFromTop (b.getHeight() / 2), { k[0], k[1] });
            spread (b, { k[2], k[3] });
        };
        unit->also = [this, k] { const float a = value (WahAuto) > 0.5f ? 1.0f : 0.4f; for (size_t i = 1; i < 4; ++i) k[i]->setAlpha (a); };
    }
    void resized() override
    {
        if (Layout::compact)
        {
            auto r = getLocalBounds().reduced (24, 10);
            unit->setBounds (r.removeFromRight (380).expanded (Unit::margin));
            rocker->setBounds (r.withTrimmedRight (24));
            return;
        }
        rocker->setBounds (30, 70, 780, 460);
        unit->setBounds (Rectangle<int> (836, 50, 344, 470).expanded (Unit::margin));
    }
    void tick() override { rocker->tick(); unit->tick(); }
private:
    Rocker* rocker;
    Unit* unit;
    Lamp* autoLamp;
};

//==============================================================================
class AmpPage final : public Sheet
{
public:
    AmpPage (Processor& p, int r) : Sheet (p, r), link (param (AmpModel), [this] (float v) { model = roundToInt (v); repaint(); })
    {
        const auto& i = rigInfo (r);
        models = make<Picker> (param (AmpModel), names (i.amps), names (i.ampNotes));
        const Colour ink = r == Ember ? Colour (0xff2c1c10) : Colour (0xfff0ebdd);
        for (int k : { AmpGain, AmpBass, AmpMid, AmpTreble, AmpPresence, AmpDepth, AmpMaster, AmpLevel }) knobs.push_back (knob (k, ink));
        link.sendInitialUpdate();
    }
    void resized() override
    {
        if (Layout::compact) models->setBounds (getLocalBounds().removeFromTop (64).reduced (40, 7));
        else                 models->setBounds (190, 18, 860, 44);
        spread (gear::ampPanel (amp()).reduced (14, 12), knobs);
    }
    void paint (Graphics& g) override
    {
        art.draw (g, getLocalBounds(), model, [this] (Graphics& ig) { gear::drawAmp (ig, rig, model, amp().toFloat(), rigInfo (rig).amps[(size_t) model]); });
    }
private:
    Rectangle<int> amp() const { return Layout::compact ? getLocalBounds().reduced (30, 0).withTrimmedTop (70).withTrimmedBottom (18) : Rectangle<int> (110, 84, 1020, 436); }
    int model = 0;
    ParameterAttachment link;
    Picker* models;
    std::vector<Control*> knobs;
    Artwork art;
};

//==============================================================================
/** The cabinet with both microphones on it. Drag a mic across the cone, or up and down to move it in and out. */
class Speakers final : public Sheet, public SettableTooltipClient
{
public:
    Speakers (Processor& p, int r) : Sheet (p, r)
    {
        setTooltip ("Drag a microphone sideways between the centre and edge of the speaker, and up or down to move it closer or further away.");
        for (int m = 0; m < 2; ++m)
            for (int q : { MicAPos, MicADist })
                links.push_back (std::make_unique<ParameterAttachment> (param (q + m * kMicStride), [this] (float) { repaint(); }));
    }
    void tick() override { const auto now = proc.readRig (rig); if (now != seen) { seen = now; repaint(); } }
    void paint (Graphics& g) override
    {
        const auto v = proc.readRig (rig);
        const int model = choiceIndex (v[CabModel], 2);
        art.draw (g, getLocalBounds(), model, [this, model] (Graphics& ig) { gear::drawCab (ig, rig, model, cab()); });
        if (proc.irFile (rig) != File()) return;
        for (int m : { 1, 0 })
        {
            const int off = m * kMicStride;
            gear::drawMic (g, m, choiceIndex (v[(size_t) (MicAType + off)], 4), tip (m, v), v[(size_t) (MicADist + off)] * 0.1f, held == m, v[(size_t) (MicAOn + off)] > 0.5f);
        }
    }
    void mouseDown (const MouseEvent& e) override
    {
        const auto v = proc.readRig (rig);
        // Compare with the middle of each mic body, which is where people grab.
        auto grab = [&] (int m) { return e.position.getDistanceFrom (tip (m, v).translated (m == 0 ? -22.0f : 22.0f, 50)); };
        held = grab (0) <= grab (1) ? 0 : 1;
        startPos = v[(size_t) (MicAPos + held * kMicStride)]; startDist = v[(size_t) (MicADist + held * kMicStride)];
        for (int i : { 0, 1 }) links[(size_t) (held * 2 + i)]->beginGesture();
        repaint();
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (held < 0) return;
        const float dx = (float) e.getDistanceFromDragStartX() * (held == 0 ? -1.0f : 1.0f);
        links[(size_t) held * 2]->setValueAsPartOfGesture (jlimit (0.0f, 10.0f, startPos + 10 * dx / reach()));
        links[(size_t) held * 2 + 1]->setValueAsPartOfGesture (jlimit (0.0f, 10.0f, startDist + (float) e.getDistanceFromDragStartY() / 14));
    }
    void mouseUp (const MouseEvent&) override
    {
        if (held < 0) return;
        for (int i : { 0, 1 }) links[(size_t) (held * 2 + i)]->endGesture();
        held = -1;
        repaint();
    }
private:
    Rectangle<float> cab() const { return getLocalBounds().reduced (30).toFloat(); }
    float reach() const { return gear::mainSpeaker (rig, choiceIndex (value (CabModel), 2), cab()).getWidth() * 0.37f; }
    Point<float> tip (int m, const RigValues& v) const
    {
        const auto s = gear::mainSpeaker (rig, choiceIndex (v[CabModel], 2), cab());
        const float x = v[(size_t) (MicAPos + m * kMicStride)] * 0.1f * s.getWidth() * 0.37f;
        return { s.getCentreX() + (m == 0 ? -x : x), s.getCentreY() + 20 * v[(size_t) (MicADist + m * kMicStride)] * 0.1f };
    }
    std::vector<std::unique_ptr<ParameterAttachment>> links;
    RigValues seen {};
    int held = -1;
    float startPos = 0, startDist = 0;
    Artwork art;
};

class CabPage final : public Sheet
{
public:
    CabPage (Processor& p, int r, std::function<void (String)> say) : Sheet (p, r)
    {
        speakers = make<Speakers> (p, r);
        const auto ink = theme().ink;
        for (int m = 0; m < 2; ++m)
        {
            const int off = m * kMicStride;
            auto* u = mics[m] = make<Unit> (p, r, m == 0 ? "Mic A" : "Mic B", MicAOn + off);
            auto* type = u->make<Chooser> (param (MicAType + off), names (micTypes()));
            auto* phase = u->make<Lamp> (param (MicAPhase + off), "Flip phase", true);
            std::vector<Control*> k { u->knob (MicAPos + off, ink), u->knob (MicADist + off, ink), u->knob (MicALevel + off, ink), u->knob (MicAPan + off, ink) };
            u->layout = [u, type, phase, k] (Rectangle<int> b)
            {
                auto head = u->inside().removeFromTop (30);
                phase->setBounds (head.removeFromRight (112));
                type->setBounds (head.withTrimmedLeft (110).withTrimmedRight (14));
                spread (b, k);
            };
        }
        lamp = make<Lamp> (param (CabOn), "Cabinet", true);
        boxes = make<Picker> (param (CabModel), names (rigInfo (r).cabs));
        ir = make<IrPicker> (p, r, std::move (say));
        note = make<Label> (String(), "Your impulse response is in use, so the built-in cabinet and microphones are bypassed.");
        note->setFont (uiFont (Face::body, 17));
        note->setJustificationType (Justification::centred);
        note->setColour (Label::textColourId, theme().ink);
        ir->onChange = [this] { showIr(); };
        showIr();
    }
    void resized() override
    {
        if (Layout::compact)
        {
            auto r = getLocalBounds().reduced (24, 10).withTrimmedBottom (60);
            auto right = r.removeFromRight (jmin (600, r.getWidth() * 55 / 100));
            speakers->setBounds (r.withTrimmedRight (20).expanded (30));
            note->setBounds (right.withSizeKeepingCentre (right.getWidth(), 100));
            mics[0]->setBounds (right.removeFromTop (right.getHeight() / 2).withTrimmedBottom (5).expanded (Unit::margin));
            mics[1]->setBounds (right.withTrimmedTop (5).expanded (Unit::margin));
        }
        else
        {
            speakers->setBounds (Rectangle<int> (54, 24, 560, 462).expanded (30));
            for (int m = 0; m < 2; ++m) mics[m]->setBounds (Rectangle<int> (656, 24 + m * 239, 530, 223).expanded (Unit::margin));
            note->setBounds (690, 170, 460, 100);
        }
        auto b = bar().reduced (12, 7);
        lamp->setBounds (b.removeFromLeft (120));
        ir->setBounds (b.removeFromRight (236));
        boxes->setBounds (b.withTrimmedLeft (10).withWidth (440));
    }
    void paint (Graphics& g) override
    {
        const float c = rig == Girder ? 3.0f : 12.0f;
        g.setColour (theme().panel); g.fillRoundedRectangle (bar().toFloat(), c);
        g.setColour (theme().edge); g.drawRoundedRectangle (bar().toFloat(), c, 1.5f);
        if (note->isVisible()) { g.setColour (theme().panel); g.fillRoundedRectangle (note->getBounds().toFloat(), c); }
    }
    void tick() override { speakers->tick(); ir->refresh(); }
private:
    Rectangle<int> bar() const { return Layout::compact ? getLocalBounds().reduced (24, 6).removeFromBottom (52) : Rectangle<int> (54, 510, 1132, 48); }
    void showIr() { for (auto* m : mics) m->setVisible (! ir->loaded()); note->setVisible (ir->loaded()); boxes->setEnabled (! ir->loaded()); boxes->setAlpha (ir->loaded() ? 0.4f : 1.0f); speakers->repaint(); repaint(); }
    Speakers* speakers;
    Unit* mics[2] {};
    Lamp* lamp;
    Picker* boxes;
    IrPicker* ir;
    Label* note;
};

//==============================================================================
class EqPage final : public Sheet
{
public:
    EqPage (Processor& p, int r) : Sheet (p, r)
    {
        unit = make<Unit> (p, r, "Equaliser", EqOn);
        unit->scope = unit->make<Scope> (p, r, Scope::Kind::eq);
        std::vector<Control*> bands;
        for (int i = 0; i < 7; ++i)
        {
            const float f = rigInfo (r).eqFreqs[(size_t) i];
            const auto text = f >= 1000 ? String (f / 1000, f < 10000 && std::fmod (f, 1000.0f) > 0 ? 1 : 0) + "k" : String (roundToInt (f));
            bands.push_back (unit->make<Control> (param (Eq1 + i), text, Slider::LinearVertical));
        }
        std::vector<Control*> cuts { unit->knob (EqLowCut, theme().ink), unit->knob (EqHighCut, theme().ink) };
        unit->layout = [this, bands, cuts] (Rectangle<int> b)
        {
            unit->scope->setBounds (b.removeFromTop (Layout::compact ? 84 : 128));
            b.removeFromTop (Layout::compact ? 6 : 14);
            auto side = b.removeFromRight (250).withSizeKeepingCentre (250, 126);
            spread (side, cuts);
            spread (b, bands);
        };
    }
    void resized() override { unit->setBounds ((Layout::compact ? getLocalBounds().reduced (40, 10) : Rectangle<int> (110, 44, 1020, 480)).expanded (Unit::margin)); }
    void tick() override { unit->tick(); }
private:
    Unit* unit;
};

class EffectsPage final : public Sheet
{
public:
    EffectsPage (Processor& p, int r) : Sheet (p, r)
    {
        const auto ink = theme().ink;
        auto build = [&] (const char* title, int on, Scope::Kind kind, std::vector<int> params, std::function<Component* (Unit&)> selector)
        {
            auto* u = make<Unit> (p, r, title, on);
            u->scope = u->make<Scope> (p, r, kind);
            std::vector<Control*> k;
            for (int q : params) k.push_back (u->knob (q, ink));
            auto* s = selector ? selector (*u) : nullptr;
            u->layout = [u, k, s] (Rectangle<int> b)
            {
                u->scope->setBounds (b.removeFromTop (Layout::compact ? 78 : 96));
                b.removeFromTop (8);
                auto row = b.removeFromTop (32);
                if (s != nullptr) s->setBounds (row.reduced (0, 2));
                if (k.size() == 2) { spread (b.withSizeKeepingCentre (b.getWidth(), 150), k); return; }
                spread (b.removeFromTop (b.getHeight() / 2), { k[0], k[1] });
                spread (b, { k[2], k[3] });
            };
            units.push_back (u);
        };
        build (rigInfo (r).mod, ModOn, Scope::Kind::mod, { ModRate, ModDepth }, {});
        build ("Delay", DelayOn, Scope::Kind::delay, { DelayTime, DelayFeedback, DelayTone, DelayMix }, [this] (Unit& u) { return u.make<Lamp> (param (DelayPingPong), "Ping-pong", true); });
        build ("Reverb", ReverbOn, Scope::Kind::reverb, { ReverbDecay, ReverbPre, ReverbTone, ReverbMix }, [this] (Unit& u) { return u.make<Picker> (param (ReverbType), names (reverbTypes())); });
    }
    void resized() override
    {
        const int step = (getWidth() - 40) / 3;
        for (int i = 0; i < 3; ++i)
            units[(size_t) i]->setBounds ((Layout::compact ? Rectangle<int> (20 + i * step, 10, step, getHeight() - 24).reduced (8, 0) : Rectangle<int> (62 + i * 382, 44, 352, 480)).expanded (Unit::margin));
    }
    void tick() override { for (auto* u : units) u->tick(); }
private:
    std::vector<Unit*> units;
};

/** Phones only: the controls the desktop keeps in its footer. */
class LevelsPage final : public Sheet
{
public:
    LevelsPage (Processor& p, int r) : Sheet (p, r)
    {
        const auto ink = theme().ink;
        auto global = [&] (int q, const char* label) { auto* c = make<Control> (p.globalParameter (q), label); c->makeHardware (ink); return c; };
        input = global (InputGain, "Input");
        threshold = global (GateThreshold, "Opens at");
        width = global (DoublerWidth, "Width");
        output = global (OutputGain, "Output");
        gate = make<Lamp> (p.globalParameter (GateOn), "Noise gate", true);
        doubler = make<Lamp> (p.globalParameter (DoublerOn), "Doubler", true);
    }
    void resized() override
    {
        auto r = plate().reduced (40, 26);
        const int w = r.getWidth() / 4;
        for (auto [c, lamp] : { std::pair<Control*, Lamp*> { input, nullptr }, { threshold, gate }, { width, doubler }, { output, nullptr } })
        {
            auto col = r.removeFromLeft (w);
            auto head = col.removeFromTop (44);
            if (lamp != nullptr) lamp->setBounds (head.withSizeKeepingCentre (130, 44));
            c->setBounds (col.withSizeKeepingCentre (jmin (w, 180), jmin (col.getHeight(), 190)));
        }
    }
    void paint (Graphics& g) override { art.draw (g, getLocalBounds(), 0, [this] (Graphics& ig) { gear::drawPlate (ig, rig, plate().toFloat()); }); }
private:
    Rectangle<int> plate() const { return getLocalBounds().reduced (60, 40); }
    Control *input, *threshold, *width, *output;
    Lamp *gate, *doubler;
    Artwork art;
};

//==============================================================================
class View final : public RigView
{
public:
    View (Processor& p, int r, int& pageRef, std::function<void (String)> report) : proc (p), rig (r), page (pageRef), say (std::move (report))
    {
        static const char* const labels[] = { "Wah", "Pedals", "Amp", "Cabinet", "EQ", "Effects" };
        for (int i = 0; i < gear::numPages; ++i)
        {
            auto* s = stops.add (new Stop (labels[i], (Page) i));
            s->onClick = [this, i] { show (i); };
            addAndMakeVisible (s);
        }
        if (Layout::compact)
        {
            auto* s = stops.add (new Stop ("Levels", {}));
            s->plain = true;
            s->onClick = [this] { show (gear::numPages); };
            addAndMakeVisible (s);
        }
        show (jlimit (0, stops.size() - 1, page));
    }

    void resized() override
    {
        if (Layout::compact)
        {
            // Each page is laid out a little larger than the screen and scaled to fit.
            constexpr float scales[] = { 0.74f, 0.66f, 0.70f, 0.70f, 0.74f, 0.68f, 0.80f };
            const float k = scales[(size_t) jlimit (0, 6, page)];
            if (sheet)
            {
                sheet->setTransform (AffineTransform::scale (k));
                sheet->setBounds (0, 0, roundToInt ((float) stage().getWidth() / k), roundToInt ((float) stage().getHeight() / k));
            }
            auto r = getLocalBounds().withTop (stage().getBottom()).reduced (8, 0);
            for (int i = 0; i < stops.size(); ++i) stops[i]->setBounds (r.removeFromLeft (r.getWidth() / (stops.size() - i)));
            return;
        }
        if (sheet) sheet->setBounds (stage());
        const int w = 146, x = (getWidth() - w * stops.size()) / 2;
        for (int i = 0; i < stops.size(); ++i) stops[i]->setBounds (x + i * w, stage().getBottom() + 8, w, 76);
    }

    void paint (Graphics& g) override
    {
        const auto& t = themeFor (rig);
        backdrop.draw (g, stage(), 0, [this] (Graphics& ig) { gear::drawStage (ig, rig, stage().toFloat()); });
        const auto rail = getLocalBounds().withTop (stage().getBottom());
        g.setColour (t.ground); g.fillRect (rail);
        g.setColour (t.edge); g.fillRect (rail.withHeight (2));
        if (Layout::compact) return;
        // The signal path runs behind the stops, from the instrument to the output.
        const float y = (float) rail.getY() + 32;
        g.setColour (t.edge); g.fillRect (110.0f, y - 1.5f, (float) getWidth() - 220, 3.0f);
        g.setColour (t.faint); g.setFont (uiFont (Face::narrow, 16));
        g.drawText (rig == Fathom ? "Bass" : "Guitar", Rectangle<float> (30, y - 12, 72, 24), Justification::centredRight, false);
        g.drawText ("Output", Rectangle<float> ((float) getWidth() - 102, y - 12, 80, 24), Justification::centredLeft, false);
    }

    void tick() override
    {
        sheet->tick();
        const auto v = proc.readRig (rig);
        auto on = [&v] (int p) { return v[(size_t) p] > 0.5f; };
        const auto& info = rigInfo (rig);
        const bool live[] = { on (WahOn), on (CompOn) || (info.hasFilter && on (FilterOn)) || on (BoostOn) || on (DriveOn) || (info.hasDist && on (DistOn)), true, on (CabOn), on (EqOn), on (ModOn) || on (DelayOn) || on (ReverbOn) };
        for (int i = 0; i < gear::numPages; ++i) stops[i]->setLive (live[i]);
    }

private:
    struct Stop final : Button
    {
        Stop (const String& n, Page p) : Button (n), page (p) { setTooltip ("Show " + n); }
        void setLive (bool b) { if (b != live) { live = b; repaint(); } }
        void paintButton (Graphics& g, bool over, bool) override
        {
            const auto& t = Look::of (*this);
            auto r = getLocalBounds().toFloat();
            const auto box = r.removeFromTop (48).withSizeKeepingCentre (66, 44);
            const bool here = getToggleState();
            if (Layout::compact)
            {
                r = getLocalBounds().toFloat().reduced (3, 5);
                const float corner = t.knobSides > 0 ? 3.0f : 10.0f;
                g.setColour (here ? t.ink : t.panel); g.fillRoundedRectangle (r, corner);
                g.setColour (t.edge); g.drawRoundedRectangle (r, corner, 1.2f);
                if (! plain) { g.setColour (live ? t.accent : t.edge); g.fillEllipse (Rectangle<float> (8, 8).withCentre ({ r.getX() + 14, r.getCentreY() })); }
                g.setColour (here ? t.panel : t.ink);
                g.setFont (uiFont (here ? Face::narrowBold : Face::narrow, 18));
                g.drawText (getButtonText(), plain ? r : r.withTrimmedLeft (18), Justification::centred, false);
                return;
            }
            const float c = t.knobSides > 0 ? 3.0f : 13.0f;
            g.setColour (here ? t.ink : over ? t.well.interpolatedWith (t.ink, 0.14f) : t.panel); g.fillRoundedRectangle (box, c);
            g.setColour (hasKeyboardFocus (false) ? t.accent : t.edge); g.drawRoundedRectangle (box, c, hasKeyboardFocus (false) ? 2.4f : 1.4f);
            gear::drawPageIcon (g, page, box, here ? t.panel : t.ink);
            g.setFont (uiFont (here ? Face::narrowBold : Face::narrow, 17));
            const float w = GlyphArrangement::getStringWidth (uiFont (here ? Face::narrowBold : Face::narrow, 17), getButtonText());
            const auto dot = Rectangle<float> (8, 8).withCentre ({ r.getCentreX() - w * 0.5f - 6, r.getCentreY() - 2 });
            g.setColour (live ? t.accent : t.edge); if (t.knobSides > 0) g.fillRect (dot); else g.fillEllipse (dot);
            g.setColour (t.ink); g.drawText (getButtonText(), r.translated (6, -3), Justification::centred, false);
        }
        const Page page;
        bool live = false, plain = false;
    };

    Rectangle<int> stage() const { return getLocalBounds().withTrimmedBottom (Layout::compact ? 50 : 92); }

    void show (int i)
    {
        page = i;
        for (int k = 0; k < stops.size(); ++k) stops[k]->setToggleState (k == i, dontSendNotification);
        if (i == gear::numPages) sheet = std::make_unique<LevelsPage> (proc, rig);
        else switch ((Page) i)
        {
            case Page::wah:     sheet = std::make_unique<WahPage> (proc, rig); break;
            case Page::pedals:  sheet = std::make_unique<PedalsPage> (proc, rig); break;
            case Page::amp:     sheet = std::make_unique<AmpPage> (proc, rig); break;
            case Page::cab:     sheet = std::make_unique<CabPage> (proc, rig, say); break;
            case Page::eq:      sheet = std::make_unique<EqPage> (proc, rig); break;
            case Page::effects: sheet = std::make_unique<EffectsPage> (proc, rig); break;
        }
        addAndMakeVisible (*sheet);
        resized();
    }

    Processor& proc;
    const int rig;
    int& page;
    std::function<void (String)> say;
    OwnedArray<Stop> stops;
    std::unique_ptr<Sheet> sheet;
    Artwork backdrop;
};
} // namespace

std::unique_ptr<RigView> createVisualView (Processor& p, int rig, int& page, std::function<void (String)> report)
{
    return std::make_unique<View> (p, rig, page, std::move (report));
}
