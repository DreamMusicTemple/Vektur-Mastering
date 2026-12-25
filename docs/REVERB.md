# Reverb engine

Signal path: low cut, pre-delay, input diffusion, engine; early reflections run beside it; shimmer and feedback loops return to the pre-delay.

| Engine | Structure | Algorithms |
|---|---|---|
| Room | 16-line feedback delay network (8 in Eco), Hadamard mixing, an all-pass in every line | Acoustic family, Shimmer family, Frequency Shifting |
| Ring | Two- or four-stage all-pass ring | Plate, Vintage Digital, Studio Digital |
| Spring | Three loops through 28-72 dispersive all-passes | Spring |
| Burst | Velvet-noise convolution under a drawn envelope | Gated, Reverse |
| Grain | Cloud of 14-48 grains into a small network | Granular family |
| Spectral | Per-bin power decay with phase resynthesis | Spectral family except Frequency Shifting |
| Interstellar | The shipping engine, unmodified | Interstellar |

## Decisions
- **Early reflections** come from an image-source model of a box room with per-algorithm dimensions and wall loss, picked up by a spaced pair.
- **Decay** is set per line in three bands, so the knob is the real RT60. Measured within about 12% at 1 kHz for the structured engines (`Tests/reverb_test.cpp`). Damping shortens it further.
- **Quality:** linear reverbs gain nothing from oversampling, so they are not oversampled. Higher settings use better interpolation, more lines, grains, taps, spring sections or a longer FFT. Only the saturating loop and the Vintage Digital converter are oversampled (2x Ultra, 4x Maximum).
- **Pitch shifters** in the shimmer loop filter before shifting up, so high notes do not fold back.
- **Feedback** is shifted by about one hertz per pass, which keeps single notes from ringing, and passes a soft limiter. A guard lowers loop gain if a network builds up; its action shows as gain reduction.
- **Freeze** bypasses loop filters and modulation, so the held sound does not fade. Interstellar uses its own freeze.
- **Memory:** algorithms share one block (2.7 MB at 48 kHz) because only one runs at a time. Interstellar needs a further 5.8 MB.
- **Switching** fades out, clears memory over many slices, then fades in. Selecting Interstellar costs one 0.5 ms reset on the test machine.
- **Latency** is zero. The spectral engine's window adds to the wet pre-delay only.

## Where a control means something different
| Control | Burst | Grain | Spectral |
|---|---|---|---|
| Density | Echo count | Overlapping grains | Phase freedom: glassy to smooth |
| Size | Length | Grain length and time spread | Blur width |
| Diffusion | Smear of each echo | Amount of network after the cloud | Blur |
| Low / High decay | Not used (fixed length) | Network tail | Per frequency |

Pitch is used by shimmer loops, grains, Harmonic Shimmer, Spectral Feedback and Interstellar. Frequency Shift is used by Frequency Shifting only.
