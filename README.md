# Vektur Mastering

Professional mastering, vocal, choir and reverb suite for iPad and iPhone (standalone and AUv3), in development.
What exists today is the mastering and dynamics engine, the reverb engine (41 algorithms), the vocal engine, the choir engine, an AUv3 / standalone shell and the hardware rack interface.
`docs/SPEC-STATUS.md` tracks every part of the specification. Not yet tested on a real iPad or in a DAW.

`brew install xcodegen && xcodegen` creates the Xcode project. The Build workflow does the same on GitHub's Macs.

| Folder | What |
|---|---|
| `Core/` | C++20 engine, no Apple dependencies |
| `Bridge/`, `AU/` | Objective-C++ render bridge and the audio unit (`aufx` `vMst` `Dmtp`; never change after release) |
| `App/`, `Extension/` | Standalone app, AUv3 extension |
| `Rack/`, `Art/` | Rack interface and its materials; `tools/art/render.py` draws every texture and knob |
| `Tests/`, `XCTests/` | Engine measurements (any machine), audio unit tests (simulator) |

| File | What |
|---|---|
| `Core/Rack.hpp` | Entry point: ordering, bypass, latency, matched A/B, telemetry |
| `Core/Parameters.hpp` | The single parameter table (309). Addresses are permanent after release |
| `Core/Equaliser.hpp` | 8 bands: parametric, dynamic, mid/side, 12-48 dB/oct |
| `Core/Dynamics.hpp` | Compressor (Clean / Bus / Glue), Vari-Mu, Multiband, Transient |
| `Core/Saturation.hpp` | Heat, Clipper, Smash |
| `Core/Output.hpp` | Stereo field, true-peak limiter, loudness and correlation meters |
| `Core/Reverb*.hpp` | Reverb module, engines, algorithm table (see `docs/REVERB.md`) |
| `Core/Vocal.hpp` | Vocal channel (see `docs/VOCAL.md`) |
| `Core/Choir.hpp` | Choir (see `docs/CHOIR.md`) |
| `Core/Presets.hpp` | Factory presets |
| `Core/Interstellar/` | The Vektur Interstellar engine, unmodified |
| `Core/Common.hpp` | Filters, oversampling, true-peak detector |

Run `Tests/run_tests.sh` (needs clang++). `SAN=1 Tests/run_tests.sh` adds memory and undefined-behaviour checks (needs g++).

## DSP notes
- **Filters** are trapezoidal state-variable, so they can be automated without clicks. Bells near the top of the band narrow slightly at 44.1/48 kHz.
- **Oversampling** is linear phase with a whole-sample delay, so parallel blends stay aligned.
- **Limiter:** sliding minimum of the required gain, smoothed by two box filters spanning the look-ahead. Full reduction is reached before the peak. Peaks are read with 8x, 64-tap interpolation, plus a 0.15 dB margin.
- **Multiband** uses 24 dB/oct Linkwitz-Riley crossovers with all-pass alignment. Its dry blend is the phase-matched band sum.
- **Vari-Mu** and **Glue** use feedback detection; attack is bounded to keep the loop stable.
- **Quality, module order and look-ahead** change inside a short fade. Quality changes latency, so the host must be told.
