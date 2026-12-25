# Status against the original specification

The original product specification governs this project. A row is **Done** only when it is implemented *and* measured or tested;
**Partial** says what is missing. Nothing is marked done because it is visible on screen.

| Part | Requirement | Status |
|---|---|---|
| 1 | Vertical hardware rack, six pages, per-module identity, info button | Not started. The current panel is a temporary engineering panel |
| 2 | Modular C++ DSP separate from UI; no allocation, locks or I/O when rendering; smoothing; anti-aliasing; denormals; latency | Done for the modules that exist (off-device tests) |
| 2 | Tail reporting for time-based processors | Partial: fixed 0.25 s until the reverb exists |
| 3.1 | Input gain, balance, DC filter, mono, peak metering | Done |
| 3.2 | Mastering EQ: all filter types, dynamic, mid/side, slopes, accurate response read-out | Done in the engine. Graphic display not started |
| 3.3 | Clean, bus, glue, parallel, multiband, mid/side compression; sidechain filter; linking | Done |
| 3.4 | Original variable-mu compressor | Done in the engine. Hardware-style interface not started |
| 3.5 | Transparent limiter, look-ahead, inter-sample protection | Done. Full-band white noise can exceed the ceiling by about 0.2 dB |
| 3.6 | LUFS (integrated, short, momentary), true/sample peak, range, crest, gain reduction, correlation, matched A/B | Done |
| 3.7 | Reference track | Not started |
| 3.8 | Mastering assistant (suggests only) | Not started |
| 4 | Vocal engine | Not started |
| 5 | Choir engine | Not started |
| 6 | Reverb engine, all five families, four quality levels, Interstellar integration | Not started. Interstellar inspected; its tests pass |
| 7.1 | Transient shaping, parallel | Done |
| 7.2 | Three / four band dynamics | Done in the engine |
| 7.3 | Heat: tape-, valve-, transistor-inspired | Done. No hardware authenticity is claimed |
| 7.4 | Smash | Done |
| 7.5 | Soft / hard clipping, oversampled | Done. Distortion monitoring is a clip-amount read-out only |
| 8 | Width, mid/side, correlation, phase warning, bass mono, balance | Partial: vectorscope and stereo reverb management not started |
| 9 | Enable, bypass, reorder, save, compare; latency compensation | Partial: parallel routing exists as per-module mix; vocal, choir and reverb sends not started |
| 10 | Presets | Partial: host user presets and versioned state. Factory library, import, export, snapshots not started |
| 11 | Quality scaling, low CPU | Partial: measured off-device only |
| 12 | AUv3 and standalone on one DSP core, automation, state, latency, tail, formats | Partial: implemented; see the Build workflow for simulator results. Not tested in a DAW |
| 13 | Tooltips, preset descriptions, final UX | Not started |
| 14 | Website, privacy, contact | Partial: links in the app. Settings, About and the legal text not started |
| 15 | Release testing | Partial: DSP and simulator tests. No real iPad, DAW, interruption or background testing yet |
