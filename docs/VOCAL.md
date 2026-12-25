# Vocal engine

Chain: input, de-plosive, de-esser, breath, EQ and tone, compressor, saturation with exciter, doubler, stereo, output.
It sits first in the rack by default and can be moved.

- **De-esser:** acts when the sibilant band is both above Threshold and within a set distance of the whole voice (Sensitivity). Split Band turns a high shelf down, so nothing changes when it is idle. Broadband turns the whole voice down. Listen plays what the detector hears.
- **De-plosive:** looks for a burst below about 125 Hz that is louder than the voice above it and than the recent low end, then pulls down a low shelf.
- **Breath:** finds quiet, unvoiced sound 10-48 dB below the singing level. Positive raises it by up to 12 dB, negative lowers it by up to 20 dB. Steady room noise in that range is raised too, so use it on clean takes.
- **Clarity:** compares 3 kHz with 450 Hz and lifts only what is missing, up to 9 dB.
- **Low-mid cleanup:** a dynamic cut at 320 Hz with a threshold that follows the singer.
- **Exciter and Sparkle:** harmonics are made from a level-normalised signal, so quiet words get the same sheen as loud ones. Oversampled in Studio and Ultra.
- **Doubler:** two or four late copies whose pitch wanders slowly; not a fixed detune.
- **Stereo:** adds only side signal, so the mono sum is unchanged.

Speech recordings used for testing are not part of this repository. Run `SPEECH=voice.raw Tests/run_tests.sh` with a 48 kHz mono float file.
