# Mark DSP

A guitar amp and effects app for Apple Silicon Macs, with a version for Android phones and tablets. Plug a guitar or bass into an audio interface, pick a rig, play.

It is an original instrument: the amp and effect models, cabinet responses, presets, names and interface were all made for this project, with no captures or assets from other products.

| Rig | For | Pedals | Amps |
|---|---|---|---|
| **Ember** | Cleans and edge of breakup that follow your picking | Compressor, touch filter, boost, overdrive | Hearth, Cinder, Flare |
| **Girder** | Tight modern high gain | Compressor, tightening boost, overdrive, distortion | Truss, Gantry, Forge |
| **Fathom** | Bass: clean, punchy and quick | Compressor, touch filter, thump boost, overdrive that keeps the lows clean | Buoy, Keel, Riptide |

Every rig starts with a wah (rocked by hand, or by your picking in auto mode) and continues into tremolo or chorus, a cabinet with two microphones (or your own impulse response), a seven-band EQ, delay and reverb. A noise gate, tuner, doubler and presets are always available.

## Two interfaces

**Visual** shows pedals, amps and cabinets you can grab, one page at a time, following the signal path along the bottom. **Technical** puts every control on one screen. Switch between them at the top at any time: they are two views of the same settings, so the sound does not change, and the app remembers your choice.

## Build it on your Mac

You need Xcode (or its command line tools) and CMake 3.22 or newer (`brew install cmake`).

```sh
cmake -S . -B build
cmake --build build --parallel
open "build/app/MarkDSPApp_artefacts/Release/Standalone/Mark DSP.app"
```

The first configure downloads the JUCE framework. Every push is also built on a GitHub Mac runner, and a disk image is attached to the run as `Mark-DSP-mac`: unzip the download, open the DMG and drag the app to Applications. That copy is not notarised, so macOS blocks it on first open: allow it under System Settings > Privacy & Security > Open Anyway.

## First run

1. Allow microphone access. macOS uses that permission for every audio input, including interfaces.
2. Open **Audio settings**, choose your interface for input and output, and tick the input your instrument is in.
3. Set the interface gain so hard strumming peaks around two thirds of the input meter.
4. If you feel latency, lower the buffer size to 64 samples. If you hear crackles, raise it.

If the selected input looks like a built-in microphone, the app keeps it off until you say otherwise, to avoid feedback.

## Android

Needs Android 8 or newer, a USB audio interface (with a USB-C or OTG adapter if necessary) and wired headphones or speakers, ideally plugged into the interface. Bluetooth audio is far too delayed to play through.

Every push builds an APK, attached to the run as `Mark-DSP-android`. Unzip it on the phone, open the APK and let Android install from that source. Allow microphone access: Android uses that permission for interfaces too. The app switches to a USB interface when you plug one in, and keeps the input off while the only input is a microphone.

**Audio** in the top bar has the input, output and buffer choices, the delay Android reports and a dropout count. Delay depends heavily on the phone. Phones get one page of gear at a time; tablets get the same two interfaces as the Mac. Audio stops when you leave the app.

To build it yourself, clone JUCE 9.0.7 to `android/JUCE`, build its Projucer, run `Projucer --resave android/MarkDSP.jucer`, then `./gradlew assembleRelease_Release` in `android/Builds/Android`. JUCE's CMake support does not cover Android, so new source files also need adding to `android/MarkDSP.jucer`.

APKs are signed with `android/test.keystore`, which is public so that each test build can update the last. It must not be used for a release: anyone could sign with it.

## Layout

- `engine/` is the audio processing in plain C++20, with no framework dependency.
- `app/` is the JUCE processor, both interfaces, presets and standalone app. All hardware artwork is drawn in code in `Gear.cpp`.
- `android/` is the Android project definition, icon and emulator check. The app itself is `app/AndroidApp.cpp`.
- `tests/` measures the engine: `ctest --test-dir build`.

`-DMARKDSP_PLUGINS=ON` also builds AU and VST3 versions from the same processor. They compile, but have not been tried in a DAW.

The app can also process a dry recording without an audio device, writing one WAV per factory preset:

```sh
"Mark DSP.app/Contents/MacOS/Mark DSP" --render dry-guitar.wav output-folder
```

## Licences

JUCE is used under the AGPLv3 or its commercial licence, which you have to choose between before distributing builds. The Barlow typeface is under the SIL Open Font License (`app/assets/OFL.txt`).
