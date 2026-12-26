# Status against the original specification

The original product specification governs this project. A row is **Done** only when it is implemented *and* measured or tested;
**Partial** says what is missing. Nothing is marked done because it is visible on screen.

| Part | Requirement | Status |
|---|---|---|
| 1 | Vertical hardware rack, six pages, per-module identity, info button | Built. All pages checked on iPad simulator screenshots, and the Master page on iPhone. Not yet touched on a real iPad. 13 dial designs, chosen separately for each module (`Rack/Dials.swift`) |
| 2 | Modular C++ DSP separate from UI; no allocation, locks or I/O when rendering; smoothing; anti-aliasing; denormals; latency | Done for the modules that exist (off-device tests) |
| 2 | Tail reporting for time-based processors | Done: follows algorithm, decay, pre-delay and feedback; endless tails report 60 s |
| 3.1 | Input gain, balance, DC filter, mono, peak metering | Done |
| 3.2 | Mastering EQ: all filter types, dynamic, mid/side, slopes, accurate response read-out | Done, with a draggable response display that shows the exact filter curve |
| 3.3 | Clean, bus, glue, parallel, multiband, mid/side compression; sidechain filter; linking | Done |
| 3.4 | Original variable-mu compressor | Done, with its own needle meter |
| 3.5 | Transparent limiter, look-ahead, inter-sample protection | Done. Full-band white noise can exceed the ceiling by about 0.2 dB |
| 3.6 | LUFS (integrated, short, momentary), true/sample peak, range, crest, gain reduction, correlation, matched A/B | Done |
| 3.7 | Reference track | Not started |
| 3.8 | Mastering assistant (suggests only) | Not started |
| 4.1 | Vocal EQ: high-pass with slopes, three parametric / dynamic bands, presence, air, warmth, low-mid cleanup | Done in the engine |
| 4.2 | De-esser: broadband, split band, frequency, threshold, sensitivity, reduction, attack, release, listen, two detectors | Done. Checked on two real voices; needs more voices and listening |
| 4.3 | De-plosive, compressor, saturation, exciter, warmth, presence, air and sparkle, doubler, stereo, clarity, breath | Done in the engine. De-plosive checked on synthetic pops only |
| 4 | Vocal reverb send | Done |
| 5.1 | Twelve choir modes | Done in the engine: each sets the ensemble and its starting settings. Mode also chooses the mix of voice types |
| 5.2 | Voice count (1-16), pitch, timing and formant variation, levels, positions, character, harmony, sends, width | Done in the engine |
| 5.3 | Harmonisation: 10 scales and chromatic, key, thirds, fifths, octaves, custom intervals | Done. The key is set by hand; it is not detected |
| 5.4 | Eight characters | Done in the engine |
| 5 | Audio quality and pitch stability | Pitch checked against Praat on three real voices. Listening tests still to do |
| 6.1-6.5 | 40 reverb algorithms in five families | Done in the engine, measured. Not yet judged by ear |
| 6.6 | Essential controls, early/late balance, stable feedback, build-up protection | Done. Some controls apply only to certain families (listed in `REVERB.md`); the final rack must grey those out |
| 6.7 | ECO / STUDIO / ULTRA / MAXIMUM, algorithm-appropriate | Done |
| 6.8 | Interstellar integration | Done as a 41st algorithm using the shipping engine, byte for byte. Its LFOs, segment controls and visuals are not exposed |
| 7.1 | Transient shaping, parallel | Done |
| 7.2 | Three / four band dynamics | Done in the engine |
| 7.3 | Heat: tape-, valve-, transistor-inspired | Done. No hardware authenticity is claimed |
| 7.4 | Smash | Done |
| 7.5 | Soft / hard clipping, oversampled | Done. Distortion monitoring is a clip-amount read-out only |
| 8 | Width, mid/side, correlation, phase warning, bass mono, balance | Partial: vectorscope, correlation and mono warning done; stereo EQ and dynamics done through mid/side |
| 9 | Enable, bypass, reorder, save, compare; latency compensation | Partial: parallel routing exists as per-module mix; the reverb works as insert or send; vocal and choir have their own reverb sends |
| 10 | Presets | All 45 factory presets, save, rename, delete, import, export, A/B snapshots. Files are versioned and validated. The app and the plug-in keep separate user lists: sharing them needs an App Group on the developer account |
| 11 | Quality scaling, low CPU | Partial: four instances with every module on need 150 % of real time on the Intel build Mac, so everything at once is still too heavy for older iPads. No iPad measurement yet |
| 12 | AUv3 and standalone on one DSP core, automation, state, latency, tail, formats | Partial: all 10 plug-in tests pass on the iPad simulator. Not tested in a DAW |
| 13 | Defaults, values, bypass, reset (double tap), matched compare, preset descriptions, meters, A/B | Done, except tooltips. Reverb controls that do nothing for the current algorithm are greyed out; the same is still to do for choir and vocal |
| 14 | Website, privacy, contact, version, settings, quality, IP disclaimer | Done. The wording is not legal advice; have it reviewed before release |
| 15 | Release testing | Partial: DSP and simulator tests. No real iPad, DAW, interruption or background testing yet |
