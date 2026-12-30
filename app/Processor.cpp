#include "Processor.h"
#include "Editor.h"

using namespace mdsp;

static juce::String format (Kind kind, float v)
{
    switch (kind)
    {
        case Kind::amount:   return juce::String (v, 1);
        case Kind::decibels: return (v > 0.04f ? "+" : "") + juce::String (std::abs (v) < 0.05f ? 0.0f : v, 1) + " dB";
        case Kind::millis:   return juce::String (v, v < 10 ? 1 : 0) + " ms";
        case Kind::hertz:    return v >= 1000 ? juce::String (v / 1000, 1) + " kHz" : juce::String (v, v < 20 ? 1 : 0) + " Hz";
        case Kind::seconds:  return juce::String (v, 1) + " s";
        case Kind::percent:  return juce::String (juce::roundToInt (v)) + "%";
        case Kind::pan:      { const int n = juce::roundToInt (v); return n == 0 ? juce::String ("Centre") : juce::String (std::abs (n)) + (n < 0 ? " L" : " R"); }
        case Kind::toggle:
        case Kind::choice:   break;
    }
    return juce::String (v);
}

static float parse (Kind kind, const juce::String& text)
{
    const float v = text.getFloatValue();
    if (kind == Kind::pan) return text.containsIgnoreCase ("l") ? -std::abs (v) : v;
    return kind == Kind::hertz && text.containsIgnoreCase ("k") ? v * 1000 : v;
}

static juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto make = [] (const juce::String& id, const juce::String& name, const ParamSpec& s, float def, const juce::StringArray& choices)
        -> std::unique_ptr<juce::RangedAudioParameter>
    {
        const juce::ParameterID pid { id, 1 };
        if (s.kind == Kind::toggle) return std::make_unique<juce::AudioParameterBool> (pid, name, def > 0.5f);
        if (s.kind == Kind::choice) return std::make_unique<juce::AudioParameterChoice> (pid, name, choices, juce::roundToInt (def));
        juce::NormalisableRange<float> range (s.min, s.max);
        if (s.skewCentre > 0 || s.skewCentre < 0) range.setSkewForCentre (s.skewCentre);
        const auto kind = s.kind;
        return std::make_unique<juce::AudioParameterFloat> (pid, name, range, def, juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([kind] (float v, int) { return format (kind, v); })
            .withValueFromStringFunction ([kind] (const juce::String& t) { return parse (kind, t); }));
    };

    juce::StringArray rigNames;
    for (int r = 0; r < kNumRigs; ++r) rigNames.add (rigInfo (r).name);
    for (int p = 0; p < kNumGlobalParams; ++p)
        layout.add (make (globalParam (p).id, globalParam (p).label, globalParam (p), globalParam (p).def, rigNames));

    for (int r = 0; r < kNumRigs; ++r)
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> (rigInfo (r).key, rigInfo (r).name, " | ");
        for (int p = 0; p < kNumRigParams; ++p)
        {
            juce::StringArray choices;
            if (p == AmpModel)   for (auto* n : rigInfo (r).amps) choices.add (n);
            if (p == CabModel)   for (auto* n : rigInfo (r).cabs) choices.add (n);
            if (p == MicAType || p == MicBType) for (auto* n : micTypes()) choices.add (n);
            if (p == ReverbType) for (auto* n : reverbTypes()) choices.add (n);
            const auto& s = rigParam (p);
            const auto name = juce::String (rigInfo (r).name) + " " + juce::String (s.id).replaceCharacter ('_', ' ');
            group->addChild (make (Processor::rigParamId (r, p), name, s, specDefault (r, p), choices));
        }
        layout.add (std::move (group));
    }
    return layout;
}

Processor::Processor()
    : AudioProcessor (BusesProperties().withInput ("Guitar", juce::AudioChannelSet::mono()).withOutput ("Output", juce::AudioChannelSet::stereo())),
      state (*this, nullptr, "MarkDSP", createLayout())
{
    for (int r = 0; r < kNumRigs; ++r)
        for (int p = 0; p < kNumRigParams; ++p)
            rigRaw[(size_t) r][(size_t) p] = state.getRawParameterValue (rigParamId (r, p));
    for (int p = 0; p < kNumGlobalParams; ++p)
        globalRaw[(size_t) p] = state.getRawParameterValue (globalParam (p).id);
    startTimerHz (25);
}

Processor::~Processor() { stopTimer(); }

juce::String Processor::rigParamId (int rig, int param) { return juce::String (rigInfo (rig).key) + "." + rigParam (param).id; }
juce::RangedAudioParameter& Processor::rigParameter (int rig, int param) const { return *state.getParameter (rigParamId (rig, param)); }
juce::RangedAudioParameter& Processor::globalParameter (int param) const       { return *state.getParameter (globalParam (param).id); }
int Processor::currentRig() const { return choiceIndex (globalRaw[RigSelect]->load(), kNumRigs); }

RigValues Processor::readRig (int rig) const
{
    RigValues v;
    for (size_t p = 0; p < v.size(); ++p) v[p] = rigRaw[(size_t) rig][p]->load (std::memory_order_relaxed);
    return v;
}

GlobalValues Processor::readGlobals() const
{
    GlobalValues v;
    for (size_t p = 0; p < v.size(); ++p) v[p] = globalRaw[p]->load (std::memory_order_relaxed);
    return v;
}

bool Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void Processor::prepareToPlay (double sampleRate, int maxBlock)
{
    const juce::ScopedLock sl (cabLock);
    engine.prepare (sampleRate);
    std::array<RigValues, kNumRigs> all;
    for (int r = 0; r < kNumRigs; ++r) all[(size_t) r] = readRig (r);
    engine.snap (all, readGlobals());
    mono.setSize (1, juce::jmax (maxBlock, 32));
    muteGain = 0;
    prepared = true;
    refreshCabs (true);
    setLatencySamples (engine.latency());
}

void Processor::pushParameters()
{
    engine.setGlobals (readGlobals());
    for (int r = 0; r < kNumRigs; ++r) engine.setRig (r, readRig (r));
}

void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples(), ins = getMainBusNumInputChannels(), capacity = mono.getNumSamples();
    if (buffer.getNumChannels() < 2 || capacity == 0) { buffer.clear(); return; }
    pushParameters();

    const bool silent = tuning.load(), muted = inputMuted.load();
    const float step = (float) (1.0 / (getSampleRate() * 0.01));
    for (int start = 0; start < total; start += capacity)
    {
        const int n = juce::jmin (capacity, total - start);
        auto* in = mono.getWritePointer (0);
        if (ins == 0 || muted) juce::FloatVectorOperations::clear (in, n);
        else
        {
            juce::FloatVectorOperations::copy (in, buffer.getReadPointer (0, start), n);
            if (ins > 1) // a mono guitar track in a stereo slot
            {
                juce::FloatVectorOperations::add (in, buffer.getReadPointer (1, start), n);
                juce::FloatVectorOperations::multiply (in, 0.5f, n);
            }
        }
        auto* l = buffer.getWritePointer (0, start);
        auto* r = buffer.getWritePointer (1, start);
        engine.process (in, l, r, n);
        for (int i = 0; i < n; ++i)
        {
            muteGain = silent ? juce::jmax (0.0f, muteGain - step) : juce::jmin (1.0f, muteGain + step);
            l[i] *= muteGain;
            r[i] *= muteGain;
        }
    }
}

void Processor::timerCallback()
{
    const juce::ScopedLock sl (cabLock);
    refreshCabs (false);
}

void Processor::refreshCabs (bool force)
{
    if (! prepared) return;
    for (int r = 0; r < kNumRigs; ++r)
    {
        const auto k = (size_t) r;
        const auto v = readRig (r);
        bool changed = force;
        for (size_t p = CabModel; p <= MicBPhase; ++p) changed = changed || ! juce::exactlyEqual (v[p], cabBuiltFor[k][p]);
        if (! changed) continue;
        cabBuiltFor[k] = v;
        const auto& ir = irs[k];
        if (ir.l.empty())  engine.publishIr (r, designCab (r, v, engine.sampleRate()));
        else if (force)    engine.publishIr (r, conditionIr (ir.l, ir.r, ir.rate, engine.sampleRate()));
    }
}

juce::String Processor::loadIr (int rig, const juce::File& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr) return "That file could not be read as audio. WAV and AIFF work best.";

    const int n = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 2.0));
    juce::AudioBuffer<float> audio (2, juce::jmax (1, n));
    audio.clear();
    if (n <= 0 || ! reader->read (&audio, 0, n, 0, true, true)) return "That file has no audio in it.";
    LoadedIr ir { { audio.getReadPointer (0), audio.getReadPointer (0) + n }, { audio.getReadPointer (1), audio.getReadPointer (1) + n }, reader->sampleRate, file };

    const juce::ScopedLock sl (cabLock);
    if (conditionIr (ir.l, ir.r, ir.rate, 48000) == nullptr) return "That file is silent, so it can't be used as a cabinet.";
    irs[(size_t) rig] = std::move (ir);
    state.state.setProperty (juce::String (rigInfo (rig).key) + "_ir", file.getFullPathName(), nullptr);
    if (prepared) refreshCabs (true);
    return {};
}

void Processor::clearIr (int rig)
{
    const juce::ScopedLock sl (cabLock);
    irs[(size_t) rig] = {};
    state.state.removeProperty (juce::String (rigInfo (rig).key) + "_ir", nullptr);
    refreshCabs (true);
}

juce::File Processor::irFile (int rig) const { return irs[(size_t) rig].file; }

void Processor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = state.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void Processor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (state.state.getType())) return;
    // Version 0.1 had one Width control where there are now two pans.
    for (int r = 0; r < kNumRigs; ++r)
    {
        const auto prefix = juce::String (rigInfo (r).key) + ".";
        if (auto* old = xml->getChildByAttribute ("id", prefix + "cab_width"))
        {
            const double width = old->getDoubleAttribute ("value");
            old->setAttribute ("id", prefix + rigParam (MicAPan).id);
            old->setAttribute ("value", -width);
            auto* other = xml->createNewChildElement (old->getTagName());
            other->setAttribute ("id", prefix + rigParam (MicBPan).id);
            other->setAttribute ("value", width);
        }
    }
    state.replaceState (juce::ValueTree::fromXml (*xml));
    for (int r = 0; r < kNumRigs; ++r)
    {
        const auto path = state.state.getProperty (juce::String (rigInfo (r).key) + "_ir").toString();
        if (path.isEmpty() || ! juce::File::isAbsolutePath (path) || loadIr (r, juce::File (path)).isNotEmpty()) clearIr (r);
    }
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
