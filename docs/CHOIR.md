# Choir engine

1. **Pitch tracker:** normalised autocorrelation at 12 kHz every 5 ms, 62-1100 Hz, with peak heights interpolated between samples.
2. **Pulse marker:** finds each vocal-fold pulse near where the tracker predicts it.
3. **Singers:** each rebuilds the voice from two-period grains at its own pulse spacing (pitch-synchronous overlap-add). Pitch and vowel are therefore independent.

Measured (`Tests/choir_test.cpp`): synthetic voices 70-988 Hz within 1 cent; thirds and octaves within 1 cent with the vowel resonance within 5%.
Against Praat: median difference 2-7 cents on three recordings. Octave disagreements: 0%, 1.9% and 6.4% of voiced frames; the last recording has a passage where one overtone dominates.

- **Harmony** moves by scale steps from the nearest scale note and keeps the singer's own inflection. **Tune** pulls towards the exact note.
- With **Chromatic**, intervals are fixed semitones, and Custom counts semitones rather than steps.
- **Breath** replaces pulses with randomly signed ones: the vowel stays, the pitch goes. At 100% it is a whisper.
- Singers sing at least 24 ms behind the lead. The lead itself has no added delay.
- It expects **one voice at a time**. Chords or full mixes give no reliable pitch.
