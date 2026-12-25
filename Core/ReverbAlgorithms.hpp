// The reverb algorithm table: which engine each algorithm uses, its geometry, and the settings it starts from.
#pragma once
namespace vm {
enum RvEngineId { eRoom = 0, ePlate, eSpring, eBurst, eGrain, eSpectral, eInterstellar, kRvEngines };
enum RvMode { rmNormal = 0, rmInfinite, rmHold, rmEvolve, rmVintage, rmStudio, rmGated, rmReverse,
              rgDiffuse, rgCloud, rgScatter, rgFreeze, rgFeedback, rgTime,
              rsDiffuse, rsFreeze, rsSmear, rsHarmonic, rsModulate, rsFeedback };
enum RvShift { shPitch = 0, shDual, shOctave, shFifth, shReverse, shFreq };
struct RvDefaults { float pre, decay, size, diffusion, density, damping, early, late, modDepth, modRate, width, low, high, feedback, pitch, shimmer; };
struct RvAlgo {
    const char* name; const char* family; RvEngineId engine; RvMode mode; RvShift shift;
    float w, l, h;             // room for the early reflections, metres
    float wall;                // reflection coefficient of its surfaces
    float lineMin, lineMax;    // late network delays, ms
    float fbMs;                // outer feedback delay, ms
    float trim;                // output trim, dB (Tests/reverb_calibrate.cpp)
    RvDefaults d;
};
//                                                                                          room w/l/h, wall   lines ms    fb  trim   pre decay size diff dens damp early late  modD modR width low  high  fb  pitch shim
inline const RvAlgo kRvAlgos[] = {
    {"Small Room",          "Acoustic", eRoom, rmNormal, shPitch,   3.1f, 4.2f, 2.5f, .80f,  9, 31, 90, -4.3f, {0, .4f, 1, .6f, .5f, .35f, .8f, .7f, .1f, .5f, .9f, .9f, .6f, 0, 12, 0}},
    {"Large Room",          "Acoustic", eRoom, rmNormal, shPitch,   7.5f, 10.2f, 3.6f, .82f, 15, 52, 120, -2.3f, {8, .9f, 1, .65f, .5f, .35f, .7f, .8f, .12f, .5f, 1, 1.05f, .55f, 0, 12, 0}},
    {"Studio Room",         "Acoustic", eRoom, rmNormal, shPitch,   5.2f, 6.8f, 3.1f, .70f, 11, 41, 100, -0.6f, {4, .55f, 1, .7f, .6f, .25f, .75f, .7f, .08f, .4f, .9f, .85f, .75f, 0, 12, 0}},
    {"Chamber",             "Acoustic", eRoom, rmNormal, shPitch,   4.4f, 6.1f, 3.4f, .93f, 13, 47, 110, -1.0f, {10, 1.6f, 1, .8f, .7f, .2f, .5f, .9f, .12f, .5f, 1, 1, .7f, 0, 12, 0}},
    {"Large Chamber",       "Acoustic", eRoom, rmNormal, shPitch,   8.3f, 12.4f, 5.1f, .93f, 19, 68, 150, 2.2f, {16, 2.6f, 1, .8f, .7f, .22f, .45f, .9f, .15f, .45f, 1, 1.1f, .6f, 0, 12, 0}},
    {"Hall",                "Acoustic", eRoom, rmNormal, shPitch,   18, 28, 11, .86f, 29, 88, 220, 1.3f, {22, 2.2f, 1, .75f, .55f, .3f, .5f, .9f, .22f, .4f, 1, 1.15f, .5f, 0, 12, 0}},
    {"Concert Hall",        "Acoustic", eRoom, rmNormal, shPitch,   23, 45, 17, .88f, 37, 109, 260, 2.0f, {30, 2.9f, 1, .75f, .55f, .32f, .5f, .9f, .25f, .35f, 1.1f, 1.2f, .45f, 0, 12, 0}},
    {"Cathedral",           "Acoustic", eRoom, rmNormal, shPitch,   31, 84, 29, .94f, 53, 149, 340, 3.3f, {45, 6.5f, 1, .85f, .6f, .35f, .35f, 1, .2f, .25f, 1.15f, 1.25f, .35f, 0, 12, 0}},
    {"Scoring Stage",       "Acoustic", eRoom, rmNormal, shPitch,   19, 27, 9, .78f, 25, 79, 200, 1.3f, {18, 1.4f, 1, .7f, .6f, .25f, .7f, .75f, .15f, .4f, 1.1f, 1.05f, .65f, 0, 12, 0}},
    {"Ambience",            "Acoustic", eRoom, rmNormal, shPitch,   6.2f, 8.1f, 3.3f, .75f, 8, 37, 100, -4.3f, {0, .35f, 1, .85f, .8f, .2f, .9f, .4f, .1f, .5f, 1.1f, .8f, .8f, 0, 12, 0}},
    {"Early Reflections",   "Acoustic", eRoom, rmNormal, shPitch,   9.4f, 13.7f, 4.6f, .88f, 12, 45, 120, -4.5f, {0, .3f, 1, .3f, .4f, .2f, 1, 0, 0, .5f, 1, 1, .8f, 0, 12, 0}},
    {"Plate",               "Classic", ePlate, rmNormal, shPitch,    2.4f, 3.1f, 1.2f, .60f, 0, 0, 90, 1.6f, {0, 2.1f, 1, .85f, .7f, .15f, 0, 1, .2f, .7f, 1, .8f, .75f, 0, 12, 0}},
    {"Spring",              "Classic", eSpring, rmNormal, shPitch,   2.4f, 3.1f, 1.2f, .60f, 33, 0, 90, 2.8f, {0, 2.2f, 1, .3f, .5f, .3f, 0, 1, .15f, .8f, .7f, .8f, .7f, 0, 12, 0}},
    {"Vintage Digital",     "Classic", ePlate, rmVintage, shPitch,   12, 17, 7, .80f, 0, 0, 180, -1.7f, {20, 2.8f, 1, .7f, .5f, .25f, .3f, 1, .5f, .9f, 1.1f, 1.2f, .5f, 0, 12, 0}},
    {"Studio Digital",      "Classic", ePlate, rmStudio, shPitch,    11, 16, 6, .85f, 0, 0, 170, -1.5f, {14, 2.0f, 1, .8f, .7f, .15f, .4f, 1, .25f, .5f, 1.1f, 1, .75f, 0, 12, 0}},
    {"Gated",               "Classic", eBurst, rmGated, shPitch,     8, 11, 4, .85f, 0, 0, 200, -3.5f, {0, .35f, 1, .8f, .7f, .15f, .3f, 1, 0, .5f, 1.1f, 1, .9f, 0, 12, 0}},
    {"Reverse",             "Classic", eBurst, rmReverse, shPitch,   8, 11, 4, .85f, 0, 0, 300, -3.9f, {0, .9f, 1, .85f, .7f, .2f, 0, 1, .1f, .5f, 1.1f, 1, .9f, 0, 12, 0}},
    {"Shimmer",             "Shimmer", eRoom, rmNormal, shPitch,     21, 38, 14, .88f, 37, 113, 260, 0.3f, {30, 5, 1, .85f, .6f, .3f, .2f, 1, .3f, .3f, 1.2f, .8f, .6f, 0, 12, .45f}},
    {"Dual Shimmer",        "Shimmer", eRoom, rmNormal, shDual,      21, 38, 14, .88f, 37, 113, 260, -0.3f, {30, 6, 1, .85f, .6f, .3f, .2f, 1, .3f, .3f, 1.25f, .8f, .6f, 0, 7, .5f}},
    {"Octave Shimmer",      "Shimmer", eRoom, rmNormal, shOctave,    21, 38, 14, .88f, 37, 113, 260, 0.1f, {30, 5.5f, 1, .85f, .6f, .35f, .2f, 1, .3f, .3f, 1.2f, .8f, .55f, 0, 12, .45f}},
    {"Fifth Shimmer",       "Shimmer", eRoom, rmNormal, shFifth,     21, 38, 14, .88f, 37, 113, 260, 0.3f, {30, 5, 1, .85f, .6f, .35f, .2f, 1, .3f, .3f, 1.2f, .8f, .55f, 0, 7, .4f}},
    {"Infinite Reverb",     "Shimmer", eRoom, rmInfinite, shPitch,   28, 52, 21, .90f, 43, 131, 320, 3.0f, {20, 20, 1, .9f, .7f, 0, .1f, 1, .2f, .2f, 1.2f, 1, 1, 0, 12, 0}},
    {"Freeze",              "Shimmer", eRoom, rmHold, shPitch,       21, 38, 14, .88f, 41, 127, 300, 3.0f, {0, 8, 1, .9f, .7f, .1f, .1f, 1, .15f, .2f, 1.2f, 1, .8f, 0, 12, 0}},
    {"Evolving Reverb",     "Shimmer", eRoom, rmEvolve, shPitch,     28, 52, 21, .90f, 41, 137, 420, 0.6f, {25, 9, 1, .85f, .6f, .3f, .2f, 1, .5f, .15f, 1.3f, 1, .5f, .2f, 12, .12f}},
    {"Modulated Reverb",    "Shimmer", eRoom, rmNormal, shPitch,     18, 29, 11, .87f, 31, 97, 240, 3.8f, {20, 3.6f, 1, .8f, .55f, .3f, .3f, 1, .85f, .8f, 1.2f, 1, .5f, 0, 12, 0}},
    {"Feedback Reverb",     "Shimmer", eRoom, rmNormal, shPitch,     18, 29, 11, .87f, 31, 97, 430, 5.8f, {60, 1.8f, 1, .8f, .5f, .35f, .3f, 1, .3f, .4f, 1.2f, .9f, .5f, .6f, 12, 0}},
    {"Reverse Shimmer",     "Shimmer", eRoom, rmNormal, shReverse,   21, 38, 14, .88f, 37, 113, 280, 0.0f, {40, 5, 1, .85f, .6f, .3f, .1f, 1, .3f, .3f, 1.3f, .8f, .6f, 0, 12, .55f}},
    {"Granular Diffusion",  "Granular", eGrain, rgDiffuse, shPitch,  14, 21, 8, .85f, 29, 97, 240, -2.0f, {10, 3, 1, .8f, .7f, .25f, .2f, 1, .3f, .4f, 1.2f, 1, .6f, 0, 0, 0}},
    {"Grain Clouds",        "Granular", eGrain, rgCloud, shPitch,    21, 38, 14, .88f, 37, 113, 260, -1.8f, {20, 5, 1, .8f, .6f, .3f, .1f, 1, .4f, .3f, 1.3f, 1, .5f, 0, 0, .1f}},
    {"Grain Scatter",       "Granular", eGrain, rgScatter, shPitch,  14, 21, 8, .85f, 29, 97, 240, -0.7f, {0, 2.5f, 1, .6f, .4f, .2f, .1f, 1, .5f, .5f, 1.2f, 1, .7f, 0, 12, 0}},
    {"Granular Freeze",     "Granular", eGrain, rgFreeze, shPitch,   21, 38, 14, .88f, 37, 113, 260, 0.2f, {0, 4, 1, .85f, .7f, .25f, 0, 1, .4f, .3f, 1.3f, 1, .6f, 0, 0, 0}},
    {"Granular Feedback",   "Granular", eGrain, rgFeedback, shPitch, 18, 29, 11, .87f, 31, 101, 360, -0.8f, {0, 3, 1, .75f, .6f, .3f, .1f, 1, .4f, .4f, 1.3f, .9f, .6f, .55f, 0, 0}},
    {"Time Scatter",        "Granular", eGrain, rgTime, shPitch,     14, 21, 8, .85f, 29, 97, 300, 0.0f, {0, 2, 1, .5f, .3f, .2f, .1f, 1, .3f, .4f, 1.25f, 1, .8f, .2f, 0, 0}},
    {"Spectral Diffusion",  "Spectral", eSpectral, rsDiffuse, shPitch,  14, 21, 8, .85f, 0, 0, 240, -7.2f, {0, 4, 1, .5f, .7f, .2f, .15f, 1, .2f, .4f, 1.2f, 1, .6f, 0, 12, 0}},
    {"Spectral Freeze",     "Spectral", eSpectral, rsFreeze, shPitch,   14, 21, 8, .85f, 0, 0, 240, -8.3f, {0, 12, 1, .5f, .8f, .1f, 0, 1, .2f, .3f, 1.3f, 1, .9f, 0, 12, 0}},
    {"Frequency Shifting",  "Spectral", eRoom, rmNormal, shFreq,        18, 29, 11, .87f, 31, 97, 240, 4.4f, {20, 4, 1, .8f, .55f, .25f, .2f, 1, .2f, .3f, 1.2f, 1, .6f, 0, 12, .5f}},
    {"Spectral Smearing",   "Spectral", eSpectral, rsSmear, shPitch,    14, 21, 8, .85f, 0, 0, 240, -6.8f, {0, 3, 1, .8f, .8f, .2f, .1f, 1, .2f, .3f, 1.3f, 1, .7f, 0, 12, 0}},
    {"Harmonic Shimmer",    "Spectral", eSpectral, rsHarmonic, shPitch, 14, 21, 8, .85f, 0, 0, 240, -8.1f, {0, 6, 1, .5f, .7f, .2f, .1f, 1, .2f, .3f, 1.3f, .9f, .7f, 0, 12, .4f}},
    {"Spectral Modulation", "Spectral", eSpectral, rsModulate, shPitch, 14, 21, 8, .85f, 0, 0, 240, -8.6f, {0, 5, 1, .5f, .7f, .2f, .1f, 1, .7f, .25f, 1.3f, 1, .7f, 0, 12, 0}},
    {"Spectral Feedback",   "Spectral", eSpectral, rsFeedback, shPitch, 14, 21, 8, .85f, 0, 0, 200, -7.4f, {0, 3, 1, .5f, .7f, .25f, .1f, 1, .2f, .3f, 1.3f, 1, .6f, .5f, 7, 0}},
    {"Interstellar",        "Vektur", eInterstellar, rmNormal, shPitch, 21, 38, 14, .88f, 0, 0, 300, 2.3f, {0, 12, 1, .5f, .5f, .4f, 0, 1, .4f, .4f, 1.2f, 1, .6f, 0, 12, 0}},
};
constexpr int kRvCount = (int)(sizeof(kRvAlgos) / sizeof(kRvAlgos[0]));
} // namespace vm
