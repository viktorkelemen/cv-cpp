# CV CV Tools

This repository now hosts two JUCE applications that target DC-coupled audio
interfaces such as the Expert Sleepers ES-8.

- `apps/cv-sender` – the original grid-based sequencer that can stream constant
  CV, gates, and clock pulses to multiple outputs. The default octave now maps
  0 V to C4 so it lines up with the calibration tool.
- `apps/calibration-tool` – a lightweight utility that parks an ES-8 output at a
  precise 1 V/oct note (C4–C6), mapping 0 V to C4 to match common Eurorack gear.

Both apps share supporting code under `core/` (currently the grid model) and use
the common tests in `tests/`.

## Prerequisites

- A local JUCE checkout (6.1+ recommended) with the JUCE CMake API available.
- CMake 3.15 or newer and a C++17 toolchain (Xcode, clang, MSVC, etc.).
- An audio interface with DC-coupled outputs if you intend to feed actual CV.

## Configure & Build

```bash
cmake -S . -B build -DJUCE_DIR=/path/to/JUCE
# build everything (cv_sender_app, es8_calibration_app, tests)
cmake --build build

# or target a single app
cmake --build build --target cv_sender_app
cmake --build build --target es8_calibration_app
```

On macOS the resulting app bundles appear under `build/*_artefacts/Debug/`.

- `cv_sender_app_artefacts/Debug/CV Sender.app`
- `es8_calibration_app_artefacts/Debug/ES-8 Calibration Tool.app`

Each app has its own README-worthy behaviour inside `apps/<name>/` with
opportunities to extend or specialise further.
