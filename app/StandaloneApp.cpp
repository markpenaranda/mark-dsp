#include <juce_core/system/juce_TargetPlatform.h>

#if JucePlugin_Build_Standalone
#include "Editor.h"

using namespace juce;

/** Owns the audio device and the main window of the standalone app. */
class MainWindow final : public DocumentWindow, private HostPanel, private ChangeListener
{
public:
    explicit MainWindow (PropertiesFile& s) : DocumentWindow ("Mark DSP", Colours::black, DocumentWindow::allButtons), settings (s)
    {
        MemoryBlock saved;
        if (saved.fromBase64Encoding (settings.getValue ("state")))
            processor.setStateInformation (saved.getData(), (int) saved.getSize());

        processor.inputMuted = true;
        const auto xml = settings.getXmlValue ("audio");
        AudioDeviceManager::AudioDeviceSetup wanted;
        wanted.bufferSize = 128; // about 2.7 ms at 48 kHz: responsive, and safe on Apple Silicon
        devices.initialise (1, 2, xml.get(), true, {}, xml == nullptr ? &wanted : nullptr);
        player.setProcessor (&processor);
        devices.addAudioCallback (&player);
        devices.addChangeListener (this);
        changeListenerCallback (nullptr);

        auto* editor = static_cast<Editor*> (processor.createEditorAndMakeActive());
        editor->setHostPanel (this);
        setUsingNativeTitleBar (true);
        setContentOwned (editor, true);
        setResizable (true, false);
        setConstrainer (editor->getConstrainer());
        const auto screen = Desktop::getInstance().getDisplays().getPrimaryDisplay();
        if (screen != nullptr)
        {
            // MacBook screens are often smaller than the full-size layout.
            const auto area = screen->userBounds.reduced (20, 30);
            const double k = jmin (1.15, (double) area.getWidth() / Editor::baseWidth, (double) area.getHeight() / Editor::baseHeight);
            setContentComponentSize (roundToInt (Editor::baseWidth * k), roundToInt (Editor::baseHeight * k));
        }
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }

    ~MainWindow() override
    {
        save();
        dialog.reset();
        devices.removeChangeListener (this);
        devices.removeAudioCallback (&player);
        player.setProcessor (nullptr);
        devices.closeAudioDevice();
        clearContentComponent();
    }

    void save()
    {
        MemoryBlock block;
        processor.getStateInformation (block);
        settings.setValue ("state", block.toBase64Encoding());
        if (auto xml = devices.createStateXml()) settings.setValue ("audio", xml.get());
        settings.saveIfNeeded();
    }

    void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }

private:
    String summary() const override
    {
        auto* d = devices.getCurrentAudioDevice();
        if (d == nullptr) return "No audio device";
        const double fs = d->getCurrentSampleRate();
        const double ms = 1000.0 * (d->getInputLatencyInSamples() + d->getOutputLatencyInSamples() + 2 * d->getCurrentBufferSizeSamples() + processor.getLatencySamples()) / jmax (1.0, fs);
        return devices.getAudioDeviceSetup().inputDeviceName + ", " + String (fs / 1000, 1) + " kHz, about " + String (ms, 1) + " ms, CPU " + String (roundToInt (devices.getCpuUsage() * 100)) + "%";
    }

    String muteReason() const override
    {
        const auto in = devices.getAudioDeviceSetup().inputDeviceName;
        if (in.isEmpty()) return "No input is selected. Connect your audio interface, then choose it in Audio settings.";
        return "Input is off because \"" + in + "\" looks like a microphone and could feed back. Choose your interface in Audio settings.";
    }

    static bool looksLikeMicrophone (const String& name)
    {
        for (auto* word : { "microphone", "macbook", "built-in", "imac", "airpods", "iphone", "webcam", "camera" })
            if (name.containsIgnoreCase (word)) return true;
        return name.isEmpty();
    }

    void changeListenerCallback (ChangeBroadcaster*) override
    {
        const auto in = devices.getAudioDeviceSetup().inputDeviceName;
        if (in == lastInput && ! first) return;
        first = false;
        lastInput = in;
        processor.inputMuted = looksLikeMicrophone (in);
    }

    void openSettings() override
    {
        if (dialog != nullptr) { dialog->toFront (true); return; }
        auto panel = std::make_unique<AudioDeviceSelectorComponent> (devices, 1, 1, 2, 2, false, false, false, false);
        panel->setSize (540, 460);
        struct Window final : DocumentWindow
        {
            Window (std::function<void()> f) : DocumentWindow ("Audio settings", Colour (0xff22272d), closeButton), closed (std::move (f)) {}
            void closeButtonPressed() override { MessageManager::callAsync (closed); }
            std::function<void()> closed;
        };
        dialog = std::make_unique<Window> ([safe = SafePointer<MainWindow> (this)] { if (safe != nullptr) { safe->dialog.reset(); safe->save(); } });
        dialog->setUsingNativeTitleBar (true);
        dialog->setContentOwned (panel.release(), true);
        dialog->centreAroundComponent (this, dialog->getWidth(), dialog->getHeight());
        dialog->setVisible (true);
    }

    PropertiesFile& settings;
    Processor processor;
    AudioDeviceManager devices;
    AudioProcessorPlayer player;
    std::unique_ptr<DocumentWindow> dialog;
    String lastInput;
    bool first = true;
};

class App final : public JUCEApplication
{
public:
    const String getApplicationName() override    { return "Mark DSP"; }
    const String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override    { return false; }

    void initialise (const String&) override
    {
        const auto args = getCommandLineParameterArray();
        if (const int i = args.indexOf ("--snapshot-phone"); i >= 0)
        {
            Layout::touch = Layout::compact = true;
            setApplicationReturnValue (phoneSnapshot (File::getCurrentWorkingDirectory().getChildFile (args[i + 1])) ? 0 : 1);
            quit();
            return;
        }
        if (const int i = args.indexOf ("--snapshot"); i >= 0)
        {
            setApplicationReturnValue (snapshot (File::getCurrentWorkingDirectory().getChildFile (args[i + 1])) ? 0 : 1);
            quit();
            return;
        }
        if (const int i = args.indexOf ("--render"); i >= 0)
        {
            const auto cwd = File::getCurrentWorkingDirectory();
            setApplicationReturnValue (render (cwd.getChildFile (args[i + 1]), cwd.getChildFile (args[i + 2])) ? 0 : 1);
            quit();
            return;
        }
        PropertiesFile::Options o;
        o.applicationName = "Mark DSP";
        o.folderName = "Mark DSP";
        o.filenameSuffix = ".settings";
        o.osxLibrarySubFolder = "Application Support";
        properties.setStorageParameters (o);
        window = std::make_unique<MainWindow> (*properties.getUserSettings());
    }

    void shutdown() override             { window.reset(); properties.closeFiles(); }
    void systemRequestedQuit() override  { quit(); }

private:
    /** Saved settings come back as they were, and version 0.1 settings (one Width knob) become two pans. */
    static bool stateSurvives()
    {
        auto near = [] (float a, float b) { return std::abs (a - b) < 0.5f; };
        Processor a, b, c;
        auto& gain = a.rigParameter (mdsp::Fathom, mdsp::AmpGain);
        gain.setValueNotifyingHost (gain.convertTo0to1 (8));
        a.state.state.setProperty ("view", 1, nullptr);
        MemoryBlock block;
        a.getStateInformation (block);
        b.setStateInformation (block.getData(), (int) block.getSize());
        const bool same = near (b.readRig (mdsp::Fathom)[mdsp::AmpGain], 8) && (int) b.state.state.getProperty ("view") == 1;

        const auto xml = XmlDocument::parse ("<MarkDSP><PARAM id=\"ember.cab_width\" value=\"70\"/><PARAM id=\"ember.amp_gain\" value=\"3\"/></MarkDSP>");
        AudioProcessor::copyXmlToBinary (*xml, block);
        c.setStateInformation (block.getData(), (int) block.getSize());
        const auto old = c.readRig (mdsp::Ember);
        const bool upgraded = near (old[mdsp::MicAPan], -70) && near (old[mdsp::MicBPan], 70) && near (old[mdsp::AmpGain], 3) && near (old[mdsp::AmpMid], 5);
        if (! same || ! upgraded) std::cerr << "Saved settings did not load correctly: " << same << upgraded << std::endl;
        return same && upgraded;
    }

    /** Renders the interface of every rig, page by page, to PNG files, with a test tone playing. Used by CI. */
    static bool snapshot (const File& folder)
    {
        if (! folder.createDirectory()) return false;
        bool ok = stateSurvives();
        for (int rig = 0; rig < mdsp::kNumRigs; ++rig)
        {
            Processor p;
            auto& select = p.globalParameter (mdsp::RigSelect);
            select.setValueNotifyingHost (select.convertTo0to1 ((float) rig));
            p.prepareToPlay (48000, 512);
            AudioBuffer<float> b (2, 512);
            MidiBuffer m;
            float peak = 0;
            for (int k = 0; k < 60; ++k)
            {
                for (int i = 0; i < 512; ++i) b.setSample (0, i, 0.2f * std::sin ((float) (k * 512 + i) * 0.0144317f)); // A2, 0.3 cents sharp
                p.processBlock (b, m);
                peak = jmax (peak, b.getMagnitude (0, 512));
            }
            ok = ok && peak > 0.02f && peak <= 1.0f;
            // Wah and effects on, so their pages show live gear.
            for (int q : { mdsp::WahOn, mdsp::CompOn, mdsp::DriveOn, mdsp::ModOn, mdsp::DelayOn, mdsp::EqOn }) p.rigParameter (rig, q).setValueNotifyingHost (1);
            static const char* const pages[] = { "wah", "pedals", "amp", "cabinet", "eq", "effects", "technical" };
            for (int page = 0; page < 7; ++page)
            {
                p.state.state.setProperty ("view", page == 6 ? 1 : 0, nullptr);
                std::unique_ptr<AudioProcessorEditor> e (p.createEditor());
                if (page < 6) static_cast<Editor*> (e.get())->showPage (page);
                for (int k = 0; k < 7; ++k)
                {
                    Thread::sleep (36);
                    Timer::callPendingTimersSynchronously();
                }
                const auto image = e->createComponentSnapshot (e->getLocalBounds(), true, 1.5f);
                const auto file = folder.getChildFile (String (mdsp::rigInfo (rig).key) + "-" + pages[page] + ".png");
                file.deleteFile();
                FileOutputStream out (file);
                ok = ok && out.openedOk() && PNGImageFormat().writeImageToStream (image, out);
            }
        }
        return ok;
    }

    /** The phone layout, on a small 16:9 screen and a common 20:9 one with a camera cutout. */
    static bool phoneSnapshot (const File& folder)
    {
        struct Host final : HostPanel
        {
            String summary() const override    { return {}; }
            String muteReason() const override { return {}; }
            void openSettings() override {}
        } host;
        bool ok = folder.createDirectory().wasOk();
        for (int rig = 0; rig < mdsp::kNumRigs; ++rig)
            for (const int width : { 640, 914 })
            {
                Processor p;
                auto& select = p.globalParameter (mdsp::RigSelect);
                select.setValueNotifyingHost (select.convertTo0to1 ((float) rig));
                p.prepareToPlay (48000, 512);
                std::unique_ptr<AudioProcessorEditor> e (p.createEditor());
                auto& editor = *static_cast<Editor*> (e.get());
                editor.setSize (width, width == 640 ? 360 : 411);
                editor.setHostPanel (&host);
                p.inputMuted = width == 640;
                if (width == 914) editor.setSafeArea ({ 0, 38, 0, 0 });
                for (int page = 0; page < 7; ++page)
                {
                    editor.showPage (page);
                    Thread::sleep (36);
                    Timer::callPendingTimersSynchronously();
                    const auto file = folder.getChildFile (String (mdsp::rigInfo (rig).key) + "-" + String (width) + "-" + String (page) + ".png");
                    file.deleteFile();
                    FileOutputStream out (file);
                    ok = ok && out.openedOk() && PNGImageFormat().writeImageToStream (editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.5f), out);
                }
            }
        return ok;
    }

    /** Plays a dry guitar recording through every factory preset and writes one WAV per preset. */
    static bool render (const File& source, const File& folder)
    {
        AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (source));
        if (reader == nullptr || ! folder.createDirectory()) return false;
        const int length = (int) jmin (reader->lengthInSamples, (int64) (reader->sampleRate * 600));
        AudioBuffer<float> dry (1, length);
        reader->read (&dry, 0, length, 0, true, false);

        constexpr int block = 128;
        for (auto& preset : factoryPresets())
        {
            Processor p;
            applyPreset (p, preset);
            p.prepareToPlay (reader->sampleRate, block);
            AudioBuffer<float> wet (2, length), b (2, block);
            MidiBuffer m;
            for (int at = 0; at < length; at += block)
            {
                const int n = jmin (block, length - at);
                b.clear();
                b.copyFrom (0, 0, dry, 0, at, n);
                p.processBlock (b, m);
                for (int c = 0; c < 2; ++c) wet.copyFrom (c, at, b, c, 0, n);
            }
            const auto file = folder.getChildFile (String (mdsp::rigInfo (preset.rig).name) + " - " + preset.name + ".wav");
            file.deleteFile();
            std::unique_ptr<OutputStream> out = file.createOutputStream();
            if (out == nullptr) return false;
            auto writer = WavAudioFormat().createWriterFor (out, AudioFormatWriterOptions().withSampleRate (reader->sampleRate).withNumChannels (2).withBitsPerSample (24));
            if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (wet, 0, length)) return false;
        }
        return true;
    }

    ApplicationProperties properties;
    std::unique_ptr<MainWindow> window;
};

START_JUCE_APPLICATION (App)
#endif
