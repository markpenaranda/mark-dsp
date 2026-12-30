# Mark DSP

A guitar amp and effects app for Apple Silicon Macs. Plug a guitar into an audio interface, pick a rig, play.

It is an original instrument: the amp and effect models, cabinet responses, presets, names and interface were all made for this project, with no captures or assets from other products.

| Rig | For | Pedals | Amps |
|---|---|---|---|
| **Ember** | Cleans and edge of breakup that follow your picking | Compressor, touch filter, boost, overdrive | Hearth, Cinder, Flare |
| **Girder** | Tight modern high gain | Compressor, tightening boost, overdrive, distortion | Truss, Gantry, Forge |

Both rigs continue into tremolo or chorus, a two-microphone cabinet (or your own impulse response), a seven-band EQ, delay and reverb. A noise gate, tuner, doubler and presets are always available.

## Build it on your Mac

You need Xcode (or its command line tools) and CMake 3.22 or newer (`brew install cmake`).

```sh
cmake -S . -B build
cmake --build build --parallel
open "build/app/MarkDSPApp_artefacts/Release/Standalone/Mark DSP.app"
```

The first configure downloads the JUCE framework. Every push is also built on a GitHub Mac runner, and the app is attached to the run as `Mark-DSP-mac`. That copy is not notarised, so macOS blocks it on first open: allow it under System Settings > Privacy & Security > Open Anyway.

## First run

1. Allow microphone access. macOS uses that permission for every audio input, including interfaces.
2. Open **Audio settings**, choose your interface for input and output, and tick the input your guitar is in.
3. Set the interface gain so hard strumming peaks around two thirds of the input meter.
4. If you feel latency, lower the buffer size to 64 samples. If you hear crackles, raise it.

If the selected input looks like a built-in microphone, the app keeps it off until you say otherwise, to avoid feedback.

## Layout

- `engine/` is the audio processing in plain C++20, with no framework dependency.
- `app/` is the JUCE processor, interface, presets and standalone app.
- `tests/` measures the engine: `ctest --test-dir build`.

`-DMARKDSP_PLUGINS=ON` also builds AU and VST3 versions from the same processor. They compile, but have not been tried in a DAW.

The app can also process a dry recording without an audio device, writing one WAV per factory preset:

```sh
"Mark DSP.app/Contents/MacOS/Mark DSP" --render dry-guitar.wav output-folder
```

## Licences

JUCE is used under the AGPLv3 or its commercial licence, which you have to choose between before distributing builds. The Barlow typeface is under the SIL Open Font License (`app/assets/OFL.txt`).
