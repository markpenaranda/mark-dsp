#include <juce_core/system/juce_TargetPlatform.h>

#if JUCE_ANDROID
#include "Editor.h"

using namespace juce;

namespace
{
/** An audio interface, as opposed to a microphone that would feed back into the speaker. */
bool isInstrumentInput (const String& name)
{
    for (auto* word : { "usb", "line analog", "line digital", "auxiliary line" })
        if (name.containsIgnoreCase (word)) return true;
    return false;
}

/** Sends the socket the player picked to the processor, whichever channel of the interface it is. */
class InputRouter final : public AudioIODeviceCallback
{
public:
    explicit InputRouter (AudioIODeviceCallback& t) : target (t) {}
    std::atomic<int> socket { 0 };

    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int n, const AudioIODeviceCallbackContext& c) override
    {
        std::array<const float*, 8> routed {};
        const int count = jmin (numIn, (int) routed.size());
        if (count > 0) routed.fill (in[jlimit (0, count - 1, socket.load())]);
        target.audioDeviceIOCallbackWithContext (routed.data(), count, out, numOut, n, c);
    }
    void audioDeviceAboutToStart (AudioIODevice* d) override { target.audioDeviceAboutToStart (d); }
    void audioDeviceStopped() override                       { target.audioDeviceStopped(); }
    void audioDeviceError (const String& e) override         { target.audioDeviceError (e); }
private:
    AudioIODeviceCallback& target;
};

struct DeviceNames
{
    StringArray in, out;
    bool operator== (const DeviceNames& o) const { return in == o.in && out == o.out; }
};

/** JUCE reads the device list once per device type, so a new one is made to see what is plugged in now. */
DeviceNames connectedDevices()
{
    std::unique_ptr<AudioIODeviceType> type (AudioIODeviceType::createAudioIODeviceType_Oboe());
    if (type == nullptr) return {};
    type->scanForDevices();
    return { type->getDeviceNames (true), type->getDeviceNames (false) };
}
} // namespace

//==============================================================================
/** Opens the audio devices, follows the interface as it is plugged in and out, and remembers the player's choices. */
class AudioHost final : private Timer
{
public:
    AudioHost (Processor& p, PropertiesFile& s) : processor (p), settings (s), router (player)
    {
        processor.inputMuted = true;
        router.socket = settings.getIntValue ("socket", 0);
        player.setProcessor (&processor);
    }
    ~AudioHost() override { stop(); player.setProcessor (nullptr); }

    void start()
    {
        if (active) return;
        active = true;
        if (RuntimePermissions::isGranted (RuntimePermissions::recordAudio)) { open(); return; }
        if (asked) { open(); return; } // refused: still play back, and say why there is no input
        asked = true;
        RuntimePermissions::request (RuntimePermissions::recordAudio, [weak = WeakReference<AudioHost> (this)] (bool) { if (weak != nullptr && weak->active) weak->open(); });
    }

    void stop()
    {
        active = false;
        stopTimer();
        close();
    }

    AudioIODevice* device() const { return devices != nullptr ? devices->getCurrentAudioDevice() : nullptr; }
    bool allowed() const          { return RuntimePermissions::isGranted (RuntimePermissions::recordAudio); }
    const DeviceNames& names() const { return connected; }
    String inputName() const  { return devices != nullptr ? devices->getAudioDeviceSetup().inputDeviceName : String(); }
    String outputName() const { return devices != nullptr ? devices->getAudioDeviceSetup().outputDeviceName : String(); }
    int inputSockets() const  { auto* d = device(); return d != nullptr ? d->getActiveInputChannels().countNumberOfSetBits() : 0; }
    int socket() const        { return router.socket; }

    void chooseInput (const String& n)  { settings.setValue ("input", n); open(); }
    void chooseOutput (const String& n) { settings.setValue ("output", n); open(); }
    void chooseSocket (int i)           { settings.setValue ("socket", i); router.socket = i; }
    void chooseBuffer (int frames)      { settings.setValue ("buffer", frames); open(); }

    /** Round trip as Android reports it, including the processing. Zero while it is still being measured. */
    double latencyMs() const
    {
        auto* d = device();
        if (d == nullptr || d->getCurrentSampleRate() <= 0) return 0;
        const int in = d->getInputLatencyInSamples(), out = d->getOutputLatencyInSamples();
        return in <= 0 || out <= 0 ? 0 : 1000.0 * (in + out + processor.getLatencySamples()) / d->getCurrentSampleRate();
    }

    String summary() const
    {
        auto* d = device();
        if (d == nullptr) return problem.isNotEmpty() ? problem : String ("Audio is off");
        const double ms = latencyMs();
        return String (d->getCurrentSampleRate() / 1000, 1) + " kHz, buffer " + String (d->getCurrentBufferSizeSamples())
             + (ms > 0 ? ", about " + String (roundToInt (ms)) + " ms delay" : String())
             + ", CPU " + String (roundToInt (devices->getCpuUsage() * 100)) + "%, dropouts " + String (jmax (0, d->getXRunCount()));
    }

    std::function<void()> changed;

private:
    void close()
    {
        if (devices == nullptr) return;
        devices->removeAudioCallback (&router);
        devices->closeAudioDevice();
        devices.reset();
    }

    static String pick (const StringArray& names, const String& wanted, std::initializer_list<const char*> preferred)
    {
        if (names.contains (wanted)) return wanted;
        for (auto* word : preferred) for (auto& n : names) if (n.containsIgnoreCase (word)) return n;
        return names[0];
    }

    void open()
    {
        close();
        connected = seen = connectedDevices();
        devices = std::make_unique<AudioDeviceManager>();
        AudioDeviceManager::AudioDeviceSetup wanted;
        wanted.inputDeviceName = pick (connected.in, settings.getValue ("input"), { "usb" });
        wanted.outputDeviceName = pick (connected.out, settings.getValue ("output"), { "usb", "wired head" });
        wanted.sampleRate = 48000; // what phones run at, so Android does not resample
        const int inputs = allowed() ? 2 : 0;
        problem = devices->initialise (inputs, 2, nullptr, true, {}, &wanted);

        // JUCE starts with a cautious 40 ms buffer. Ask for a short one the device supports.
        if (auto* d = devices->getCurrentAudioDevice())
        {
            const int target = settings.getIntValue ("buffer", 192);
            int best = 0;
            for (int size : d->getAvailableBufferSizes()) if (size >= target && (best == 0 || size < best)) best = size;
            if (best > 0 && best != d->getCurrentBufferSizeSamples())
            {
                auto setup = devices->getAudioDeviceSetup();
                setup.bufferSize = best;
                if (const auto e = devices->setAudioDeviceSetup (setup, true); e.isNotEmpty()) problem = e;
            }
        }
        processor.inputMuted = ! isInstrumentInput (inputName());
        devices->addAudioCallback (&router);
        Logger::writeToLog ("Mark DSP audio: in \"" + inputName() + "\", out \"" + outputName() + "\", " + summary());
        startTimer (1500);
        if (changed) changed();
    }

    void timerCallback() override
    {
        // Reopen once a change in the list has settled, since plugging in one interface arrives as several changes.
        const auto now = connectedDevices();
        const bool settled = now == seen;
        seen = now;
        if (settled && ! (now == connected)) open();
    }

    Processor& processor;
    PropertiesFile& settings;
    AudioProcessorPlayer player;
    InputRouter router;
    std::unique_ptr<AudioDeviceManager> devices;
    DeviceNames connected, seen;
    String problem;
    bool active = false, asked = false;
    JUCE_DECLARE_WEAK_REFERENCEABLE (AudioHost)
};

//==============================================================================
/** Audio settings with finger-sized rows. Tap outside to close. */
class AudioPanel final : public Component, private Timer
{
public:
    AudioPanel (AudioHost& h, Processor& p) : host (h), processor (p)
    {
        for (auto* b : { &input, &socket, &output, &buffer, &listen, &done }) addAndMakeVisible (b);
        input.onClick = [this] { choose (input, host.names().in, host.inputName(), [this] (int i) { host.chooseInput (host.names().in[i]); }); };
        output.onClick = [this] { choose (output, host.names().out, host.outputName(), [this] (int i) { host.chooseOutput (host.names().out[i]); }); };
        socket.onClick = [this]
        {
            StringArray list;
            for (int i = 0; i < jmax (1, host.inputSockets()); ++i) list.add ("Input " + String (i + 1));
            choose (socket, list, list[host.socket()], [this] (int i) { host.chooseSocket (i); });
        };
        buffer.onClick = [this]
        {
            auto* d = host.device();
            if (d == nullptr) return;
            Array<int> sizes;
            for (int s : d->getAvailableBufferSizes()) if (s <= 2048 && sizes.size() < 8) sizes.add (s);
            StringArray list;
            for (int s : sizes) list.add (String (s) + " samples");
            choose (buffer, list, String (d->getCurrentBufferSizeSamples()) + " samples", [this, sizes] (int i) { host.chooseBuffer (sizes[i]); });
        };
        listen.onClick = [this] { processor.inputMuted = ! processor.inputMuted; refresh(); };
        done.onClick = [this] { setVisible (false); };
    }

    void visibilityChanged() override { if (isVisible()) { refresh(); startTimer (500); } else stopTimer(); }
    void mouseUp (const MouseEvent& e) override { if (! card().contains (e.getPosition())) setVisible (false); }

    void paint (Graphics& g) override
    {
        const auto& t = Look::of (*this);
        g.fillAll (Colours::black.withAlpha (0.55f));
        g.setColour (t.panel); g.fillRoundedRectangle (card().toFloat(), 12);
        g.setColour (t.edge);  g.drawRoundedRectangle (card().toFloat(), 12, 1.5f);
        auto r = card().reduced (18, 12);
        auto head = r.removeFromTop (44);
        g.setColour (t.ink); g.setFont (uiFont (Face::narrowBold, 24));
        g.drawText ("Audio settings", head, Justification::centredLeft, false);
        const char* const labels[] = { "Input", "Instrument is in", "Output", "Buffer" };
        g.setFont (uiFont (Face::body, 16));
        for (auto* l : labels) g.drawText (l, r.removeFromTop (rowHeight), Justification::centredLeft, false);
        g.setColour (t.faint);
        g.setFont (uiFont (Face::body, 14.5f));
        g.drawFittedText (host.summary() + ".\n" + (processor.inputMuted && host.allowed() ? "The input is off so a microphone can't feed back. Plug in a USB interface, or turn it on yourself." : "Crackles: raise the buffer. Delay: lower it. Bluetooth is too slow to play through."), r.reduced (0, 2), Justification::centredLeft, 3, 1.0f);
    }

    void resized() override
    {
        auto r = card().reduced (18, 12);
        auto head = r.removeFromTop (44);
        done.setBounds (head.removeFromRight (90).reduced (0, 3));
        head.removeFromRight (8);
        listen.setBounds (head.removeFromRight (140).reduced (0, 3));
        for (auto* b : { &input, &socket, &output, &buffer }) b->setBounds (r.removeFromTop (rowHeight).withTrimmedLeft (130).reduced (0, 3));
    }

    void refresh()
    {
        input.setButtonText (host.allowed() ? host.inputName() : "Microphone access is off in Android settings");
        output.setButtonText (host.outputName());
        socket.setButtonText ("Input " + String (host.socket() + 1));
        if (auto* d = host.device()) buffer.setButtonText (String (d->getCurrentBufferSizeSamples()) + " samples");
        listen.setButtonText (processor.inputMuted ? "Turn input on" : "Turn input off");
        repaint();
    }

private:
    static constexpr int rowHeight = 46;
    Rectangle<int> card() const { return getLocalBounds().withSizeKeepingCentre (jmin (620, getWidth() - 24), jmin (326, getHeight() - 12)); }
    void timerCallback() override { refresh(); }

    static void choose (TextButton& button, const StringArray& list, const String& current, std::function<void (int)> done)
    {
        PopupMenu menu;
        for (int i = 0; i < list.size(); ++i) menu.addItem (i + 1, list[i], true, list[i] == current);
        menu.showMenuAsync (menuFor (button).withMinimumWidth (button.getWidth()), [safe = SafePointer<TextButton> (&button), done] (int id) { if (safe != nullptr && id > 0) done (id - 1); });
    }

    AudioHost& host;
    Processor& processor;
    TextButton input, socket, output, buffer, listen, done { "Done" };
};

//==============================================================================
/** The whole screen: the editor, with the audio settings over it. */
class Screen final : public Component, private HostPanel
{
public:
    explicit Screen (PropertiesFile& s) : settings (s), audio (processor, s), panel (audio, processor)
    {
        MemoryBlock saved;
        if (saved.fromBase64Encoding (settings.getValue ("state")))
            processor.setStateInformation (saved.getData(), (int) saved.getSize());
        setOpaque (true);
        audio.changed = [this] { if (panel.isVisible()) panel.refresh(); };
    }
    ~Screen() override { audio.stop(); save(); setLookAndFeel (nullptr); editor.reset(); }

    void save()
    {
        MemoryBlock block;
        processor.getStateInformation (block);
        settings.setValue ("state", block.toBase64Encoding());
        settings.saveIfNeeded();
    }

    void suspend() { save(); audio.stop(); }
    void resume()  { audio.start(); }
    bool back()    { const bool open = panel.isVisible(); panel.setVisible (false); return open; }

    void paint (Graphics& g) override { g.fillAll (Colours::black); }

    void resized() override
    {
        if (getWidth() <= 0 || getHeight() <= 0) return;
        BorderSize<int> safe;
        if (const auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay()) safe = d->safeAreaInsets;
        const bool compact = getHeight() < 600; // phones; tablets have room for the desktop layout
        if (editor == nullptr || compact != Layout::compact)
        {
            Layout::touch = true;
            Layout::compact = compact;
            setLookAndFeel (nullptr);
            editor.reset();
            editor.reset (static_cast<Editor*> (processor.createEditorAndMakeActive()));
            editor->setHostPanel (this);
            addAndMakeVisible (*editor);
            setLookAndFeel (&editor->getLookAndFeel());
            addChildComponent (panel);
            panel.toFront (false);
        }
        editor->setSafeArea (safe);
        editor->setBounds (getLocalBounds());
        panel.setBounds (safe.subtractedFrom (getLocalBounds()));
    }

private:
    String summary() const override { return audio.summary(); }
    String muteReason() const override
    {
        if (! audio.allowed()) return "Mark DSP needs microphone access to hear your guitar. Allow it in Android's app settings.";
        return "Input is off so the microphone can't feed back. Plug in a USB audio interface.";
    }
    void openSettings() override { panel.setVisible (true); panel.toFront (false); }

    PropertiesFile& settings;
    Processor processor;
    AudioHost audio;
    AudioPanel panel;
    std::unique_ptr<Editor> editor;
};

class AndroidApp final : public JUCEApplication
{
public:
    const String getApplicationName() override    { return "Mark DSP"; }
    const String getApplicationVersion() override { return JUCE_STRINGIFY (JUCE_APP_VERSION); }

    void initialise (const String&) override
    {
        PropertiesFile::Options o;
        o.applicationName = "Mark DSP";
        o.folderName = "Mark DSP";
        o.filenameSuffix = ".settings";
        properties.setStorageParameters (o);
        Desktop::getInstance().setOrientationsEnabled (Desktop::rotatedClockwise | Desktop::rotatedAntiClockwise);
        Desktop::getInstance().setScreenSaverEnabled (false); // hands are on the guitar, not the screen
        screen = std::make_unique<Screen> (*properties.getUserSettings());
        screen->addToDesktop (0);
        Desktop::getInstance().setKioskModeComponent (screen.get(), false);
        screen->setVisible (true);
        screen->resume();
    }

    void shutdown() override            { screen.reset(); properties.closeFiles(); }
    void systemRequestedQuit() override { quit(); }
    void suspended() override           { if (screen != nullptr) screen->suspend(); }
    void resumed() override             { if (screen != nullptr) screen->resume(); }
    bool backButtonPressed() override   { return screen != nullptr && screen->back(); } // otherwise Android leaves the app

private:
    ApplicationProperties properties;
    std::unique_ptr<Screen> screen;
};

START_JUCE_APPLICATION (AndroidApp)
#endif
