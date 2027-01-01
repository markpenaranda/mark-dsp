#include "Editor.h"
#include "VisualView.h"

using namespace juce;
using namespace mdsp;

namespace
{
/** Painted module with a title, an optional on/off lamp and dimming while it is off. */
class Card final : public Component
{
public:
    Card (Processor& p, int rig, const String& name, const String& what, int onParam) : title (name), role (what)
    {
        if (onParam < 0) return;
        lamp = std::make_unique<Lamp> (p.rigParameter (rig, onParam), name, false);
        addAndMakeVisible (*lamp);
        link = std::make_unique<ParameterAttachment> (p.rigParameter (rig, onParam), [this] (float v) { live = v > 0.5f; dim(); });
        link->sendInitialUpdate();
    }

    template <typename T> T* add (std::unique_ptr<T> c, bool alwaysLive = false)
    {
        auto* raw = c.get();
        addAndMakeVisible (raw);
        if (! alwaysLive) dimmed.push_back (raw);
        owned.push_back (std::move (c));
        dim();
        return raw;
    }

    Rectangle<int> body() const { return getLocalBounds().reduced (12, 8).withTrimmedTop (30); }
    Rectangle<int> headRight (int w) const { return getLocalBounds().reduced (12, 8).removeFromTop (26).removeFromRight (w); }
    void resized() override { if (lamp) lamp->setBounds (8, 8, 26, 26); if (layout) layout (body()); }
    std::function<void (Rectangle<int>)> layout;

    void paint (Graphics& g) override
    {
        const auto& t = Look::of (*this);
        const auto r = getLocalBounds().toFloat().reduced (0.75f);
        const float corner = t.knobSides > 0 ? 3.0f : 12.0f;
        g.setColour (t.panel);
        g.fillRoundedRectangle (r, corner);
        g.setColour (t.edge);
        g.drawRoundedRectangle (r, corner, 1.5f);
        auto head = getLocalBounds().reduced (12, 8).removeFromTop (26);
        if (lamp) head.removeFromLeft (26);
        const auto font = uiFont (Face::narrowBold, 22);
        g.setColour (live ? t.ink : t.faint);
        g.setFont (font);
        g.drawText (title, head, Justification::centredLeft, false);
        head.removeFromLeft (roundToInt (GlyphArrangement::getStringWidth (font, title)) + 9);
        g.setColour (t.faint);
        g.setFont (uiFont (Face::narrow, 15));
        g.drawText (role, head.translated (0, 2), Justification::centredLeft, false);
    }

private:
    void dim() { for (auto* c : dimmed) c->setAlpha (live ? 1.0f : 0.42f); repaint(); }
    String title, role;
    bool live = true;
    std::unique_ptr<Lamp> lamp;
    std::unique_ptr<ParameterAttachment> link;
    std::vector<std::unique_ptr<Component>> owned;
    std::vector<Component*> dimmed;
};

void spread (Rectangle<int> r, const std::vector<Control*>& items)
{
    const int w = r.getWidth() / jmax (1, (int) items.size());
    for (auto* c : items) c->setBounds (r.removeFromLeft (w));
}

/** The technical interface: every module of one rig, all visible at once. */
class Board final : public RigView
{
public:
    Board (Processor& p, int rigId, std::function<void (String)> report) : proc (p), rig (rigId), say (std::move (report))
    {
        const auto& info = rigInfo (rig);
        wah = card ("Wah", {}, WahOn);
        auto* automatic = wah->add (std::make_unique<Lamp> (p.rigParameter (rig, WahAuto), "Auto", true));
        std::vector<Control*> w { knob (*wah, WahPosition), knob (*wah, WahSense, "Sense"), knob (*wah, WahAttack), knob (*wah, WahRelease) };
        wah->layout = [this, w, automatic] (Rectangle<int> r) { automatic->setBounds (wah->headRight (70)); spread (r.reduced (0, 4), w); };

        pedal (info.comp, "Compressor", CompOn, { CompSustain, CompAttack, CompLevel });
        if (info.hasFilter) pedal (info.filter, "Touch filter", FilterOn, { FilterSense, FilterRange, FilterReso });
        pedal (info.boost, "Boost", BoostOn, { BoostLevel, BoostShape }, info.boostShape);
        pedal (info.drive, "Overdrive", DriveOn, { DriveGain, DriveTone, DriveLevel });
        if (info.hasDist) pedal (info.dist, "Distortion", DistOn, { DistGain, DistTone, DistLevel });

        amp = card ("Amp", info.tagline, -1);
        auto* models = amp->add (std::make_unique<Picker> (p.rigParameter (rig, AmpModel), names (info.amps), names (info.ampNotes), true));
        auto* gain = knob (*amp, AmpGain);
        std::vector<Control*> tone;
        for (int k : { AmpBass, AmpMid, AmpTreble, AmpPresence, AmpDepth, AmpMaster, AmpLevel }) tone.push_back (knob (*amp, k));
        amp->layout = [=] (Rectangle<int> r)
        {
            models->setBounds (r.removeFromLeft (226));
            r.removeFromLeft (14);
            gain->setBounds (r.removeFromLeft (132));
            spread (r.withSizeKeepingCentre (r.getWidth(), 100), tone);
        };

        mod = card (info.mod, "Modulation", ModOn);
        std::vector<Control*> m { knob (*mod, ModRate), knob (*mod, ModDepth) };
        mod->layout = [m] (Rectangle<int> r) { spread (r.withSizeKeepingCentre (r.getWidth(), 100), m); };

        buildCab (info);

        eq = card ("Equaliser", {}, EqOn);
        std::vector<Control*> bands;
        for (int i = 0; i < 7; ++i)
        {
            const float f = info.eqFreqs[(size_t) i];
            const auto text = f >= 1000 ? String (f / 1000, f < 10000 && std::fmod (f, 1000.0f) > 0 ? 1 : 0) + "k" : String (roundToInt (f));
            bands.push_back (eq->add (std::make_unique<Control> (p.rigParameter (rig, Eq1 + i), text, Slider::LinearVertical)));
        }
        std::vector<Control*> cuts { knob (*eq, EqLowCut), knob (*eq, EqHighCut) };
        eq->layout = [=] (Rectangle<int> r)
        {
            auto side = r.removeFromRight (76);
            cuts[0]->setBounds (side.removeFromTop (side.getHeight() / 2).reduced (0, 4));
            cuts[1]->setBounds (side.reduced (0, 4));
            spread (r.reduced (0, 4), bands);
        };

        delay = card ("Delay", {}, DelayOn);
        auto* pong = delay->add (std::make_unique<Lamp> (p.rigParameter (rig, DelayPingPong), "Ping-pong", true));
        grid (*delay, { DelayTime, DelayFeedback, DelayTone, DelayMix }, pong, 100);

        verb = card ("Reverb", {}, ReverbOn);
        auto* space = verb->add (std::make_unique<Picker> (p.rigParameter (rig, ReverbType), names (reverbTypes())));
        grid (*verb, { ReverbDecay, ReverbPre, ReverbTone, ReverbMix }, space, 0);
    }

    void resized() override
    {
        constexpr int gap = 12;
        auto r = getLocalBounds();
        auto top = r.removeFromTop (158);
        wah->setBounds (top.removeFromLeft (276)); top.removeFromLeft (gap);
        const int w = (top.getWidth() - gap * ((int) pedals.size() - 1)) / (int) pedals.size();
        for (auto* c : pedals) { c->setBounds (top.removeFromLeft (w)); top.removeFromLeft (gap); }
        r.removeFromTop (gap);
        auto middle = r.removeFromTop (178);
        mod->setBounds (middle.removeFromRight (230));
        middle.removeFromRight (gap);
        amp->setBounds (middle);
        r.removeFromTop (gap);
        verb->setBounds (r.removeFromRight (196)); r.removeFromRight (gap);
        delay->setBounds (r.removeFromRight (196)); r.removeFromRight (gap);
        eq->setBounds (r.removeFromRight (330)); r.removeFromRight (gap);
        cab->setBounds (r);
    }

    void tick() override { ir->refresh(); }

private:
    template <size_t N> static StringArray names (const std::array<const char*, N>& a) { StringArray s; for (auto* n : a) s.add (n); return s; }

    Card* card (const String& name, const String& role, int on)
    {
        cards.push_back (std::make_unique<Card> (proc, rig, name, role, on));
        addAndMakeVisible (*cards.back());
        return cards.back().get();
    }
    Control* knob (Card& c, int param, const char* label = nullptr)
    {
        return c.add (std::make_unique<Control> (proc.rigParameter (rig, param), label ? label : rigParam (param).label));
    }
    void pedal (const char* name, const char* role, int on, std::vector<int> params, const char* second = nullptr)
    {
        auto* c = card (name, role, on);
        std::vector<Control*> k;
        for (size_t i = 0; i < params.size(); ++i) k.push_back (knob (*c, params[i], i == 1 ? second : nullptr));
        c->layout = [k] (Rectangle<int> r) { spread (r.reduced (4, 4), k); };
        pedals.push_back (c);
    }
    static void place (Component* c, Rectangle<int> r, int w) { c->setBounds (w > 0 ? r.withSizeKeepingCentre (w, r.getHeight()) : r); }
    void grid (Card& c, std::vector<int> params, Component* top, int topWidth)
    {
        std::vector<Control*> k;
        for (int p : params) k.push_back (knob (c, p));
        c.layout = [k, top, topWidth] (Rectangle<int> r)
        {
            place (top, r.removeFromTop (28).reduced (0, 2), topWidth);
            r.removeFromTop (4);
            auto a = r.removeFromTop (r.getHeight() / 2);
            spread (a, { k[0], k[1] });
            spread (r, { k[2], k[3] });
        };
    }

    void buildCab (const RigInfo& info)
    {
        cab = card ("Cabinet", {}, CabOn);
        auto* boxes = cab->add (std::make_unique<Picker> (proc.rigParameter (rig, CabModel), names (info.cabs)));
        auto* pad = cab->add (std::make_unique<MicPad> (proc, rig));
        std::vector<Component*> builtIn { boxes, pad }, strip[2];
        for (int m = 0; m < 2; ++m)
        {
            const int off = m * kMicStride;
            strip[m] = { cab->add (std::make_unique<Lamp> (proc.rigParameter (rig, MicAOn + off), m == 0 ? "A" : "B", true)),
                         cab->add (std::make_unique<Chooser> (proc.rigParameter (rig, MicAType + off), names (micTypes()))),
                         cab->add (std::make_unique<Lamp> (proc.rigParameter (rig, MicAPhase + off), "Flip", true)),
                         knob (*cab, MicALevel + off), knob (*cab, MicAPan + off) };
            builtIn.insert (builtIn.end(), strip[m].begin(), strip[m].end());
        }
        ir = cab->add (std::make_unique<IrPicker> (proc, rig, say));
        auto* note = cab->add (std::make_unique<Label> (String(), "Your impulse response replaces the built-in cabinet and microphones."));
        note->setFont (uiFont (Face::body, 16));
        note->setJustificationType (Justification::centred);
        note->setVisible (false);
        ir->onChange = [this, builtIn, note] { for (auto* c : builtIn) c->setVisible (! ir->loaded()); note->setVisible (ir->loaded()); };
        cab->layout = [=, this, a = strip[0], b = strip[1]] (Rectangle<int> r)
        {
            ir->setBounds (cab->headRight (250));
            note->setBounds (r);
            boxes->setBounds (r.removeFromTop (28).reduced (0, 1));
            r.removeFromTop (6);
            auto side = r.removeFromRight (206);
            pad->setBounds (r.withTrimmedRight (6));
            const int half = side.getHeight() / 2;
            for (auto& s : { a, b })
            {
                auto row = side.removeFromTop (half);
                auto head = row.removeFromTop (28);
                s[0]->setBounds (head.removeFromLeft (44));
                s[2]->setBounds (head.removeFromRight (58));
                s[1]->setBounds (head.reduced (0, 1));
                s[3]->setBounds (row.removeFromLeft (row.getWidth() / 2));
                s[4]->setBounds (row);
            }
        };
    }

    Processor& proc;
    const int rig;
    std::function<void (String)> say;
    std::vector<std::unique_ptr<Card>> cards;
    std::vector<Card*> pedals;
    Card *amp {}, *mod {}, *cab {}, *eq {}, *delay {}, *verb {}, *wah {};
    IrPicker* ir {};
};

/** Always-on tuner. Click it to silence the output while tuning. */
class TunerStrip final : public Button
{
public:
    explicit TunerStrip (Processor& p) : Button ("Tuner"), proc (p)
    {
        setClickingTogglesState (true);
        setTooltip ("Click to silence the output while you tune.");
        onClick = [this] { proc.tuning = getToggleState(); repaint(); };
    }
    ~TunerStrip() override { proc.tuning = false; }

    void update()
    {
        const double fs = proc.engine.sampleRate();
        buffer.resize ((size_t) jmin (Tuner::windowFor (fs), 16000));
        // Above 96 kHz the history is shorter than the ideal window, which only costs the lowest notes.
        proc.engine.copyRecentInput (buffer.data(), (int) buffer.size());
        const auto p = detector.detect (buffer.data(), (int) buffer.size(), fs);
        if (p.valid)
        {
            cents = p.midi == shown.midi && shown.valid ? cents + 0.35f * (p.cents - cents) : p.cents;
            shown = p;
            age = 0;
        }
        else if (++age > 8) shown.valid = false;
        repaint();
    }

    void paintButton (Graphics& g, bool over, bool) override
    {
        const auto& t = Look::of (*this);
        auto r = getLocalBounds().toFloat().reduced (0.75f);
        const float corner = t.knobSides > 0 ? 2.0f : 6.0f;
        const bool silent = getToggleState();
        g.setColour (silent ? t.ink : t.well);
        g.fillRoundedRectangle (r, corner);
        g.setColour (over ? t.ink : t.edge);
        g.drawRoundedRectangle (r, corner, 1.2f);
        const auto fg = silent ? t.panel : t.ink;
        r = r.reduced (10, 4);
        static const char* const notes[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        g.setColour (shown.valid ? fg : t.faint);
        g.setFont (uiFont (Face::narrowBold, 28));
        g.drawText (shown.valid ? notes[shown.midi % 12] : "--", r.removeFromLeft (40), Justification::centredLeft, false);
        auto label = r.removeFromBottom (14);
        g.setFont (uiFont (Face::narrow, 14));
        g.setColour (silent ? t.panel : t.faint);
        g.drawText (silent ? "Output silenced" : shown.valid ? (std::abs (cents) < 2 ? "In tune" : cents < 0 ? "Flat" : "Sharp") : "Tuner", label, Justification::centred, false);
        for (int i = -5; i <= 5; ++i)
        {
            const float x = r.getCentreX() + (float) i * r.getWidth() / 11;
            g.fillRect (Rectangle<float> (1.4f, i == 0 ? 16.0f : 8.0f).withCentre ({ x, r.getCentreY() }));
        }
        if (! shown.valid) return;
        const float x = r.getCentreX() + jlimit (-50.0f, 50.0f, cents) * r.getWidth() / 110;
        g.setColour (std::abs (cents) < 2 ? Colour (0xff2fa36b) : t.accent);
        g.fillRect (Rectangle<float> (5, 20).withCentre ({ x, r.getCentreY() }));
    }

private:
    Processor& proc;
    Tuner detector;
    std::vector<float> buffer;
    Pitch shown;
    float cents = 0;
    int age = 0;
};

/** Message that covers the input controls: why the input is off, or a short-lived notice. */
class Notice final : public Component
{
public:
    Notice() { addChildComponent (action); }
    void show (const String& s, bool withAction)
    {
        if (s != text) { text = s; repaint(); }
        action.setVisible (withAction);
        setVisible (s.isNotEmpty());
    }
    void resized() override { action.setBounds (getLocalBounds().removeFromRight (142).withSizeKeepingCentre (122, 30)); }
    void paint (Graphics& g) override
    {
        const auto& t = Look::of (*this);
        g.setColour (t.ink);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), t.knobSides > 0 ? 2.0f : 6.0f);
        g.setColour (t.panel);
        g.setFont (uiFont (Face::body, 17));
        g.drawFittedText (text, getLocalBounds().reduced (16, 4).withTrimmedRight (action.isVisible() ? 130 : 0), Justification::centredLeft, 2, 1.0f);
    }
    TextButton action { "Turn input on" };
private:
    String text;
};
} // namespace

//==============================================================================
class Editor::Canvas final : public Component
{
public:
    Canvas (Processor& p, Look& l) : proc (p), look (l), tuner (p),
        rigs (p.globalParameter (RigSelect), { rigInfo (Ember).name, rigInfo (Girder).name, rigInfo (Fathom).name }),
        rigMenu (p.globalParameter (RigSelect), { rigInfo (Ember).name, rigInfo (Girder).name, rigInfo (Fathom).name }),
        input (p.globalParameter (InputGain), "Input"), output (p.globalParameter (OutputGain), "Output"),
        gate (p.globalParameter (GateOn), "Gate", true), gateLevel (p.globalParameter (GateThreshold), "Opens at", Slider::LinearHorizontal),
        doubler (p.globalParameter (DoublerOn), "Doubler", true), doublerWidth (p.globalParameter (DoublerWidth), "Width", Slider::LinearHorizontal)
    {
        for (Component* c : std::initializer_list<Component*> { &tuner, &rigs, &input, &output, &gate, &gateLevel, &doubler, &doublerWidth, &inMeter, &outMeter, &prev, &next, &presetName, &save, &audio, &viewVisual, &viewTechnical })
            addAndMakeVisible (c);
        addChildComponent (rigMenu);
        if (Layout::compact)
        {
            for (Component* c : std::initializer_list<Component*> { &rigs, &input, &output, &gate, &gateLevel, &doubler, &doublerWidth, &viewVisual, &viewTechnical }) c->setVisible (false);
            rigMenu.setVisible (true);
            audio.setButtonText ("Audio");
        }
        addChildComponent (notice);
        doubler.setTooltip ("Delays the right side slightly so one guitar sounds like two takes. Best on headphones or stereo speakers.");
        prev.setTitle ("Previous preset"); next.setTitle ("Next preset"); presetName.setTitle ("Presets");
        prev.onClick = [this] { step (-1); };
        next.onClick = [this] { step (1); };
        presetName.onClick = [this] { showPresets(); };
        save.onClick = [this] { askName(); };
        audio.onClick = [this] { if (host) host->openSettings(); };
        notice.action.onClick = [this] { proc.inputMuted = false; };
        audio.setVisible (false);
        viewVisual.setTooltip ("Pedals, amps and cabinets you can grab, one page at a time.");
        viewTechnical.setTooltip ("Every control on one screen.");
        viewVisual.onClick = [this] { proc.state.state.setProperty ("view", 0, nullptr); rebuild(); };
        viewTechnical.onClick = [this] { proc.state.state.setProperty ("view", 1, nullptr); rebuild(); };
        rebuild();
        matchPreset();
    }

    void setHost (HostPanel* h) { host = h; audio.setVisible (h != nullptr); repaint(); }

    void tick()
    {
        if (proc.currentRig() != shownRig) { rebuild(); matchPreset(); }
        if (wantedView() != shownView) rebuild();
        board->tick();
        inMeter.push (proc.engine.takeInputPeak());
        outMeter.push (proc.engine.takeOutputPeak());
        if (++count % 2 == 0) tuner.update();
        if (count % 6 == 0)
        {
            const bool dirty = loaded.name.isNotEmpty() && (proc.readRig (shownRig) != loadedValues || proc.irFile (shownRig) != loaded.ir);
            const auto text = (loaded.name.isEmpty() ? String ("Presets") : loaded.name) + (dirty ? " (edited)" : "");
            if (presetName.getButtonText() != text) presetName.setButtonText (text);
        }
        const bool muted = host != nullptr && proc.inputMuted.load();
        if (noticeAge > 0) --noticeAge;
        // On a phone, "input off" sits over the idle tuner and meters, where it hides no controls. Audio settings gives the reason.
        if (Layout::compact) notice.setBounds (noticeAge > 0 ? getLocalBounds().withTrimmedTop (52).removeFromTop (44).reduced (12, 0) : tuner.getBounds().getUnion (inMeter.getBounds()).withHeight (tuner.getHeight()).withY (tuner.getY()));
        notice.show (noticeAge > 0 ? message : ! muted ? String() : Layout::compact ? String ("Input off") : host->muteReason(), muted && noticeAge == 0);
        if (count % 30 == 0) repaint (footer());
    }

    void showPage (int p) { page = p; rebuild(); }

    void say (const String& text) { message = text; noticeAge = 150; }

    void paint (Graphics& g) override
    {
        const auto& t = Look::of (*this);
        g.fillAll (t.ground);
        if (Layout::compact) return;
        g.setColour (t.ink);
        g.setFont (uiFont (Face::narrowBold, 30));
        g.drawText ("Mark DSP", 20, 12, 120, 44, Justification::centredLeft, false);

        auto f = footer();
        g.setColour (t.panel);
        g.fillRect (f);
        g.setColour (t.edge);
        g.fillRect (f.removeFromTop (2));

        if (host != nullptr)
        {
            g.setColour (t.faint);
            g.setFont (uiFont (Face::narrow, 14.5f));
            g.drawText (host->summary(), statusArea, Justification::centred, true);
        }
    }

    void resized() override
    {
        if (Layout::compact)
        {
            auto bar = getLocalBounds().removeFromTop (48).reduced (8, 4);
            const auto left = [&bar] (Component& c, int w) { c.setBounds (bar.removeFromLeft (w)); bar.removeFromLeft (5); };
            const auto right = [&bar] (Component& c, int w) { c.setBounds (bar.removeFromRight (w)); bar.removeFromRight (5); };
            left (rigMenu, 84);
            left (prev, 40);
            right (audio, 64);
            auto meters = bar.removeFromRight (74).reduced (0, 8);
            bar.removeFromRight (5);
            inMeter.setBounds (meters.removeFromTop (meters.getHeight() / 2).withTrimmedBottom (2));
            outMeter.setBounds (meters.withTrimmedTop (2));
            right (tuner, 150);
            right (save, 54);
            right (next, 40);
            presetName.setBounds (bar);
            if (board) board->setBounds (getLocalBounds().withTrimmedTop (48));
            return;
        }
        rigs.setBounds (144, 14, 246, 40);
        prev.setBounds (408, 14, 34, 40);
        presetName.setBounds (446, 14, 236, 40);
        next.setBounds (686, 14, 34, 40);
        save.setBounds (726, 14, 62, 40);
        viewVisual.setBounds (812, 14, 74, 40);
        viewTechnical.setBounds (888, 14, 86, 40);
        tuner.setBounds (996, 10, 224, 48);
        if (board) board->setBounds (shownView == 0 ? Rectangle<int> (0, 66, baseWidth, baseHeight - 66 - 76) : Rectangle<int> (20, 68, baseWidth - 40, 666));

        auto f = footer().reduced (20, 6).withTrimmedTop (2);
        auto left = f.removeFromLeft (300), right = f.removeFromRight (300);
        input.setBounds (left.removeFromLeft (72));
        inMeter.setBounds (left.withSizeKeepingCentre (left.getWidth() - 8, 14));
        output.setBounds (right.removeFromRight (72));
        outMeter.setBounds (right.withSizeKeepingCentre (right.getWidth() - 8, 14));
        f.reduce (14, 0);
        auto a = f.removeFromLeft (210), b = f.removeFromLeft (210);
        gate.setBounds (a.removeFromTop (a.getHeight() / 2)); gateLevel.setBounds (a);
        doubler.setBounds (b.removeFromTop (b.getHeight() / 2)); doublerWidth.setBounds (b);
        audio.setBounds (f.removeFromTop (30).withSizeKeepingCentre (130, 28));
        statusArea = f;
        notice.setBounds (footer().reduced (16, 3).withTrimmedTop (2).withRight (audio.getX() - 12));
    }

private:
    int wantedView() const { return ! Layout::compact && (int) proc.state.state.getProperty ("view", 0) == 1 ? 1 : 0; }
    static Rectangle<int> footer() { return { 0, baseHeight - 76, baseWidth, 76 }; }

    void rebuild()
    {
        shownRig = proc.currentRig();
        look.setTheme (themeFor (shownRig));
        shownView = wantedView();
        viewVisual.setToggleState (shownView == 0, dontSendNotification);
        viewTechnical.setToggleState (shownView == 1, dontSendNotification);
        const auto report = [this] (String s) { say (s); };
        if (shownView == 0) board = createVisualView (proc, shownRig, page, report);
        else                board = std::make_unique<Board> (proc, shownRig, report);
        addAndMakeVisible (*board);
        board->toBack();
        resized();
        sendLookAndFeelChange();
        repaint();
    }

    /** After a relaunch or a rig switch, show the preset name the settings correspond to, if any. */
    void matchPreset()
    {
        loaded = {};
        const auto now = proc.readRig (shownRig);
        auto same = [&now] (const RigValues& v)
        {
            for (int i = 0; i < kNumRigParams; ++i)
                if (std::abs (now[(size_t) i] - v[(size_t) i]) > 1.0e-3f * (rigParam (i).max - rigParam (i).min)) return false;
            return true;
        };
        for (auto& list : { factoryPresets(), userPresets() })
            for (auto& p : list)
                if (p.rig == shownRig && p.ir == proc.irFile (shownRig) && same (p.values)) { loaded = p; loadedValues = now; }
    }

    void load (const Preset& p)
    {
        const auto problem = applyPreset (proc, p);
        if (proc.currentRig() != shownRig) rebuild();
        loaded = p;
        loaded.ir = proc.irFile (p.rig);
        loadedValues = proc.readRig (p.rig);
        if (problem.isNotEmpty()) say (problem);
    }

    std::vector<Preset> presetsForRig() const
    {
        std::vector<Preset> all;
        for (auto& list : { factoryPresets(), userPresets() }) for (auto& p : list) if (p.rig == shownRig) all.push_back (p);
        return all;
    }

    void step (int by)
    {
        const auto all = presetsForRig();
        int at = by > 0 ? -1 : 0;
        for (int i = 0; i < (int) all.size(); ++i) if (all[(size_t) i].name == loaded.name && all[(size_t) i].file == loaded.file) at = i;
        load (all[(size_t) ((at + by + (int) all.size()) % (int) all.size())]);
    }

    void showPresets()
    {
        PopupMenu menu;
        auto list = std::make_shared<std::vector<Preset>>();
        auto addAll = [&] (const std::vector<Preset>& from, int rig)
        {
            for (auto& p : from)
                if (p.rig == rig) { list->push_back (p); menu.addItem ((int) list->size(), p.name, true, p.name == loaded.name && p.file == loaded.file); }
        };
        const auto mine = userPresets();
        for (int k = 0; k < kNumRigs; ++k)
        {
            const int r = (shownRig + k) % kNumRigs; // the current rig comes first
            if (Layout::compact && k > 0) break;      // a phone has room for one rig's list
            menu.addSectionHeader (rigInfo (r).name);
            addAll (factoryPresets(), r);
            addAll (mine, r);
        }
       #if ! JUCE_ANDROID
        menu.addSeparator();
        menu.addItem (9000, "Show my presets in Finder");
       #endif
        menu.showMenuAsync (menuFor (presetName).withMinimumWidth (300).withMaximumNumColumns (4), [safe = SafePointer<Canvas> (this), list] (int id)
        {
            if (safe == nullptr || id == 0) return;
            if (id == 9000) { presetFolder().createDirectory(); presetFolder().revealToUser(); return; }
            safe->load ((*list)[(size_t) id - 1]);
        });
    }

    void askName()
    {
        dialog = std::make_unique<AlertWindow> ("Save preset", "Saves the " + String (rigInfo (shownRig).name) + " settings. Input, gate, doubler and output are not included.", MessageBoxIconType::NoIcon, this);
        dialog->addTextEditor ("name", loaded.file != File() ? loaded.name : String(), "Name");
        dialog->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
        dialog->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        dialog->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<Canvas> (this)] (int result)
        {
            if (safe == nullptr) return;
            const auto name = safe->dialog->getTextEditorContents ("name").trim();
            safe->dialog->setVisible (false);
            if (result == 1) safe->store (name, false);
        }), false);
        if (Layout::touch) dialog->setTopLeftPosition (dialog->getX(), 8); // leaves room for the on-screen keyboard
        dialog->getTextEditor ("name")->grabKeyboardFocus();
    }

    void store (const String& name, bool overwrite)
    {
        Preset p { name, shownRig, proc.readRig (shownRig), proc.irFile (shownRig), {} };
        if (! overwrite && name.isNotEmpty() && fileForPreset (name).existsAsFile())
        {
            const auto options = MessageBoxOptions().withTitle ("Replace \"" + name + "\"?").withMessage ("A preset with that name already exists.")
                                     .withButton ("Replace", 1).withButton ("Cancel", 0).withAssociatedComponent (this);
            box = AlertWindow::showScopedAsync (options, [safe = SafePointer<Canvas> (this), name] (int r) { if (safe != nullptr && r == 1) safe->store (name, true); });
            return;
        }
        const auto error = savePreset (p, overwrite);
        if (error.isNotEmpty()) { say (error); return; }
        p.file = fileForPreset (name);
        p.name = p.file.getFileNameWithoutExtension();
        loaded = p;
        loadedValues = p.values;
        say ("Saved \"" + p.name + "\".");
    }

    Processor& proc;
    Look& look;
    HostPanel* host = nullptr;
    TunerStrip tuner;
    Picker rigs;
    Chooser rigMenu;
    Control input, output;
    Lamp gate; Control gateLevel;
    Lamp doubler; Control doublerWidth;
    Meter inMeter, outMeter;
    TextButton prev { "<" }, next { ">" }, presetName { "Presets" }, save { "Save" }, audio { "Audio settings" }, viewVisual { "Visual" }, viewTechnical { "Technical" };
    std::unique_ptr<RigView> board;
    std::unique_ptr<AlertWindow> dialog;
    ScopedMessageBox box;
    Preset loaded;
    RigValues loadedValues {};
    Notice notice;
    String message;
    Rectangle<int> statusArea;
    int shownRig = 0, shownView = 0, page = 1, count = 0, noticeAge = 0;
};

//==============================================================================
Editor::Editor (Processor& p) : AudioProcessorEditor (p)
{
    setLookAndFeel (&look);
    canvas = std::make_unique<Canvas> (p, look);
    addAndMakeVisible (*canvas);
    limits.setFixedAspectRatio ((double) baseWidth / baseHeight);
    limits.setSizeLimits (baseWidth * 7 / 10, baseHeight * 7 / 10, baseWidth * 2, baseHeight * 2);
    setConstrainer (&limits);
    setResizable (true, false);
    setSize (baseWidth, baseHeight);
    startTimerHz (30);
}

Editor::~Editor()
{
    stopTimer();
    canvas.reset();
    setLookAndFeel (nullptr);
}

void Editor::setHostPanel (HostPanel* h) { canvas->setHost (h); }
void Editor::showPage (int p)            { canvas->showPage (p); }
void Editor::setSafeArea (BorderSize<int> b) { safe = b; resized(); }
void Editor::paint (Graphics& g)         { g.fillAll (look.theme().ground); }
void Editor::timerCallback()             { canvas->tick(); }

void Editor::resized()
{
    const auto r = safe.subtractedFrom (getLocalBounds()).toFloat();
    if (r.isEmpty()) return;
    const float k = Layout::compact ? r.getHeight() / phoneHeight : jmin (r.getWidth() / baseWidth, r.getHeight() / baseHeight);
    const float w = Layout::compact ? r.getWidth() / k : (float) baseWidth;
    canvas->setBounds (0, 0, roundToInt (w), Layout::compact ? phoneHeight : baseHeight);
    canvas->setTransform (AffineTransform::scale (k).translated (r.getCentreX() - w * k * 0.5f, r.getCentreY() - (Layout::compact ? (float) phoneHeight : (float) baseHeight) * k * 0.5f));
}
