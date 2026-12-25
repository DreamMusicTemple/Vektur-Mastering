// The one parameter table. AU addresses, UI, presets and DSP all read it, so they cannot drift apart.
// address = module * 100 + index. Addresses and ids are PERMANENT after the first release: append only.
#pragma once
#include "Common.hpp"
#include "Choir.hpp"
#include "ReverbAlgorithms.hpp"
#include <cstring>
#include <string>
namespace vm {
enum ModuleId { mInput = 0, mEq, mComp, mVariMu, mMultiband, mHeat, mTransient, mSmash, mClip, mStereo, mLimiter, mGlobal, mReverb, mVocal, mChoir, kModuleCount };
constexpr int kMovable = 12;                                    // everything except input (first) and limiter (last)
constexpr int kDefaultOrder[kMovable] = {mVocal, mChoir, mEq, mComp, mVariMu, mMultiband, mHeat, mTransient, mSmash, mClip, mStereo, mReverb};
inline bool isMovable(int m) { return (m >= mEq && m <= mStereo) || m == mReverb || m == mVocal || m == mChoir; }
inline bool isProcessor(int m) { return isMovable(m) || m == mLimiter; }
struct ParamDef { int address; std::string id, name, unit; double min, max, def; const char* labels; bool log; };

inline const std::vector<ParamDef>& paramTable() {
    static const std::vector<ParamDef> table = [] {
        std::vector<ParamDef> t; int m = 0, i = 0; std::string pre;
        auto mod = [&](int id, const char* p) { m = id; i = 0; pre = p; };
        auto add = [&](std::string id, std::string name, const char* unit, double lo, double hi, double def, const char* labels = nullptr, bool lg = false) { t.push_back({m * 100 + i++, pre + "." + id, name, unit, lo, hi, def, labels, lg}); };
        const char* onoff = "Off|On";
        mod(mInput, "input");
        add("gain", "Input", "dB", -24, 24, 0); add("balance", "Balance", "", -1, 1, 0); add("dc", "DC Filter", "", 0, 1, 1, onoff); add("mono", "Mono", "", 0, 1, 0, onoff);
        mod(mEq, "eq");
        static const double f[8] = {30, 90, 250, 700, 1800, 4500, 10000, 18000}; static const int ty[8] = {3, 1, 0, 0, 0, 0, 2, 4};
        for (int b = 0; b < 8; b++) { const std::string n = std::to_string(b + 1), N = "EQ " + n + " ";
            add("on" + n, N + "On", "", 0, 1, (b == 0 || b == 7) ? 0 : 1, onoff); add("type" + n, N + "Type", "", 0, 5, ty[b], "Bell|Low Shelf|High Shelf|High Pass|Low Pass|Notch");
            add("freq" + n, N + "Frequency", "Hz", 10, 22000, f[b], nullptr, true); add("gain" + n, N + "Gain", "dB", -18, 18, 0); add("q" + n, N + "Q", "", 0.2, 20, 0.707, nullptr, true);
            add("slope" + n, N + "Slope", "", 1, 4, 1, "12 dB|24 dB|36 dB|48 dB"); add("chan" + n, N + "Channel", "", 0, 2, 0, "Stereo|Mid|Side");
            add("dyn" + n, N + "Dynamic Range", "dB", -18, 18, 0); add("thr" + n, N + "Dynamic Threshold", "dB", -60, 0, -30); }
        mod(mComp, "comp");
        add("mode", "Comp Mode", "", 0, 2, 1, "Clean|Bus|Glue"); add("thresh", "Comp Threshold", "dB", -60, 0, -16); add("ratio", "Comp Ratio", ":1", 1, 20, 2, nullptr, true); add("attack", "Comp Attack", "ms", 0.05, 200, 20, nullptr, true);
        add("release", "Comp Release", "ms", 5, 2000, 150, nullptr, true); add("knee", "Comp Knee", "dB", 0, 24, 6); add("makeup", "Comp Makeup", "dB", -12, 24, 0); add("schpf", "Comp Sidechain HPF", "Hz", 20, 500, 80, nullptr, true);
        add("link", "Comp Stereo Link", "", 0, 1, 1); add("mix", "Comp Mix", "", 0, 1, 1); add("ms", "Comp Mid/Side", "", 0, 1, 0, onoff); add("auto", "Comp Auto Release", "", 0, 1, 1, onoff);
        mod(mVariMu, "varimu");
        add("mode", "Vari-Mu Mode", "", 0, 2, 0, "Linked|Dual L/R|Mid/Side"); add("drive", "Vari-Mu Drive", "dB", -12, 24, 0); add("thresh", "Vari-Mu Threshold", "dB", -40, 0, -18); add("time", "Vari-Mu Time", "", 0, 5, 2, "1|2|3|4|5 Auto|6 Auto");
        add("recovery", "Vari-Mu Recovery", "x", 0.5, 2, 1, nullptr, true); add("character", "Vari-Mu Character", "", 0, 1, 0.3); add("output", "Vari-Mu Output", "dB", -24, 24, 0); add("mix", "Vari-Mu Mix", "", 0, 1, 1);
        mod(mMultiband, "mb");
        add("bands", "Multiband Bands", "", 3, 4, 3, "3|4"); add("x1", "Crossover 1", "Hz", 40, 1000, 160, nullptr, true); add("x2", "Crossover 2", "Hz", 200, 8000, 2500, nullptr, true); add("x3", "Crossover 3", "Hz", 1000, 16000, 8000, nullptr, true);
        add("link", "Multiband Link", "", 0, 1, 1); add("mix", "Multiband Mix", "", 0, 1, 1);
        static const double at[4] = {30, 15, 8, 4}, re[4] = {220, 150, 100, 80};
        for (int b = 0; b < 4; b++) { const std::string n = std::to_string(b + 1), N = "Band " + n + " ";
            add("thr" + n, N + "Threshold", "dB", -60, 0, -20); add("ratio" + n, N + "Ratio", ":1", 1, 20, 2, nullptr, true); add("att" + n, N + "Attack", "ms", 0.1, 200, at[b], nullptr, true); add("rel" + n, N + "Release", "ms", 5, 1500, re[b], nullptr, true); add("gain" + n, N + "Gain", "dB", -18, 18, 0); }
        mod(mHeat, "heat");
        add("model", "Heat Model", "", 0, 2, 0, "Tape|Valve|Transistor"); add("drive", "Heat Drive", "dB", 0, 30, 6); add("tone", "Heat Tone", "dB", -6, 6, 0); add("balance", "Heat Harmonics", "", 0, 1, 0.3); add("warmth", "Heat Warmth", "", 0, 1, 0.2); add("output", "Heat Output", "dB", -24, 12, 0); add("mix", "Heat Mix", "", 0, 1, 1);
        mod(mTransient, "trans");
        add("attack", "Transient Attack", "", -1, 1, 0); add("sustain", "Transient Sustain", "", -1, 1, 0); add("output", "Transient Output", "dB", -12, 12, 0); add("mix", "Transient Mix", "", 0, 1, 1);
        mod(mSmash, "smash");
        add("amount", "Smash Amount", "", 0, 1, 0.5); add("punch", "Smash Punch", "", 0, 1, 0.3); add("speed", "Smash Speed", "", 0, 1, 0.5); add("grit", "Smash Grit", "", 0, 1, 0.3); add("output", "Smash Output", "dB", -24, 12, -6); add("mix", "Smash Mix", "", 0, 1, 0.35);
        mod(mClip, "clip");
        add("drive", "Clip Drive", "dB", 0, 18, 0); add("thresh", "Clip Threshold", "dB", -24, 0, -1); add("hard", "Clip Hardness", "", 0, 1, 0.5); add("even", "Clip Even Harmonics", "", 0, 1, 0); add("output", "Clip Output", "dB", -18, 12, 0); add("mix", "Clip Mix", "", 0, 1, 1);
        mod(mStereo, "stereo");
        add("width", "Stereo Width", "", 0, 2, 1); add("bassmono", "Bass Mono", "Hz", 20, 400, 20, nullptr, true); add("balance", "Output Balance", "", -1, 1, 0);
        mod(mLimiter, "limit");
        add("input", "Limiter Input", "dB", -12, 24, 0); add("thresh", "Limiter Threshold", "dB", -24, 0, -1); add("ceiling", "Limiter Ceiling", "dBTP", -12, 0, -1); add("release", "Limiter Release", "ms", 5, 1000, 80, nullptr, true); add("look", "Limiter Look-ahead", "ms", 0.5, 5, 3); add("link", "Limiter Link", "", 0, 1, 1); add("trim", "Limiter Trim", "dB", -24, 0, 0);
        mod(mGlobal, "global");
        add("output", "Output", "dB", -24, 24, 0); add("quality", "Quality", "", 0, 2, 1, "Eco|Studio|Ultra"); add("compare", "Compare (matched)", "", 0, 1, 0, onoff);
        for (int k = mEq; k <= mLimiter; k++) { static const char* n[] = {"", "EQ", "Compressor", "Vari-Mu", "Multiband", "Heat", "Transient", "Smash", "Clip", "Stereo", "Limiter"}; add(std::string("on") + std::to_string(k), std::string(n[k]) + " On", "", 0, 1, (k == mEq || k == mStereo || k == mLimiter) ? 1 : 0, onoff); }
        i++;                                                    // 1113 would belong to the global row
        add("on12", "Reverb On", "", 0, 1, 0, onoff); add("on13", "Vocal On", "", 0, 1, 0, onoff); add("on14", "Choir On", "", 0, 1, 0, onoff);
        mod(mReverb, "reverb");
        static const std::string names = [] { std::string s; for (const auto& a : kRvAlgos) { if (!s.empty()) s += '|'; s += a.name; } return s; }();
        const RvDefaults& d = kRvAlgos[5].d;                    // Hall
        add("algorithm", "Reverb Algorithm", "", 0, kRvCount - 1, 5, names.c_str()); add("quality", "Reverb Quality", "", 0, 3, 1, "Eco|Studio|Ultra|Maximum"); add("routing", "Reverb Routing", "", 0, 1, 0, "Insert|Send"); add("mix", "Reverb Wet/Dry", "", 0, 1, 0.25);
        add("predelay", "Reverb Pre-delay", "ms", 0, 500, d.pre); add("decay", "Reverb Decay", "s", 0.1, 60, d.decay, nullptr, true); add("size", "Reverb Size", "x", 0.25, 2, d.size, nullptr, true); add("diffusion", "Reverb Diffusion", "", 0, 1, d.diffusion); add("density", "Reverb Density", "", 0, 1, d.density);
        add("damping", "Reverb Damping", "", 0, 1, d.damping); add("dampfreq", "Reverb Damping Frequency", "Hz", 500, 16000, 5000, nullptr, true); add("early", "Reverb Early Reflections", "", 0, 1, d.early); add("late", "Reverb Late Reflections", "", 0, 1, d.late); add("balance", "Reverb Early/Late Balance", "", -1, 1, 0);
        add("moddepth", "Reverb Modulation Depth", "", 0, 1, d.modDepth); add("modrate", "Reverb Modulation Rate", "Hz", 0.02, 5, d.modRate, nullptr, true); add("width", "Reverb Stereo Width", "", 0, 2, d.width); add("low", "Reverb Low Decay", "x", 0.25, 1.9, d.low, nullptr, true); add("high", "Reverb High Decay", "x", 0.1, 1.5, d.high, nullptr, true);
        add("feedback", "Reverb Feedback", "", 0, 1, 0); add("freeze", "Reverb Freeze", "", 0, 1, 0, onoff); add("pitch", "Reverb Pitch Shift", "st", -24, 24, 12); add("shimmer", "Reverb Shimmer Amount", "", 0, 1, 0); add("shift", "Reverb Frequency Shift", "Hz", -500, 500, 40); add("lowcut", "Reverb Low Cut", "Hz", 20, 800, 40, nullptr, true); add("source", "Reverb Source", "", 0, 1, 0, "Everything|Sends Only");
        mod(mVocal, "vocal");
        add("input", "Vocal Input", "dB", -24, 24, 0); add("hpf", "Vocal High-pass", "Hz", 20, 400, 80, nullptr, true); add("hpfslope", "Vocal High-pass Slope", "", 1, 4, 2, "12 dB|24 dB|36 dB|48 dB"); add("plosive", "De-Plosive", "", 0, 1, 0.5);
        add("essmode", "De-Esser Mode", "", 0, 1, 0, "Split Band|Broadband"); add("essfreq", "De-Esser Frequency", "Hz", 2500, 12000, 5500, nullptr, true); add("essdetect", "De-Esser Detector", "", 0, 1, 1, "Band|High"); add("essthresh", "De-Esser Threshold", "dB", -70, 0, -54); add("esssens", "De-Esser Sensitivity", "", 0, 1, 0.5); add("essrange", "De-Esser Reduction", "dB", 0, 24, 7); add("essattack", "De-Esser Attack", "ms", 0.1, 20, 0.6, nullptr, true); add("essrelease", "De-Esser Release", "ms", 10, 400, 45, nullptr, true); add("esslisten", "De-Esser Listen", "", 0, 1, 0, onoff);
        static const double vf[3] = {250, 1000, 3000}; for (int b = 0; b < 3; b++) { const std::string n = std::to_string(b + 1), N = "Vocal EQ " + n + " "; add("freq" + n, N + "Frequency", "Hz", 40, 16000, vf[b], nullptr, true); add("gain" + n, N + "Gain", "dB", -15, 15, 0); add("q" + n, N + "Q", "", 0.3, 12, 1, nullptr, true); add("dyn" + n, N + "Dynamic Range", "dB", -15, 15, 0); add("thr" + n, N + "Dynamic Threshold", "dB", -60, 0, -30); }
        add("warmth", "Vocal Warmth", "", 0, 1, 0.15); add("cleanup", "Low-Mid Cleanup", "", 0, 1, 0.3); add("presence", "Vocal Presence", "dB", 0, 12, 1.5); add("air", "Vocal Air", "dB", 0, 12, 2); add("clarity", "Vocal Clarity", "", 0, 1, 0.3); add("breath", "Vocal Breath", "", -1, 1, 0);
        add("cthresh", "Vocal Comp Threshold", "dB", -50, 0, -20); add("cratio", "Vocal Comp Ratio", ":1", 1, 20, 3, nullptr, true); add("cattack", "Vocal Comp Attack", "ms", 0.1, 100, 6, nullptr, true); add("crelease", "Vocal Comp Release", "ms", 10, 1000, 90, nullptr, true); add("cmakeup", "Vocal Comp Makeup", "dB", 0, 24, 3); add("cmix", "Vocal Comp Mix", "", 0, 1, 1);
        add("sat", "Vocal Saturation", "", 0, 1, 0.1); add("exciter", "Vocal Exciter", "", 0, 1, 0.1); add("excfreq", "Vocal Exciter Frequency", "Hz", 1500, 8000, 3000, nullptr, true); add("sparkle", "Vocal Sparkle", "", 0, 1, 0.1);
        add("double", "Vocal Doubler", "", 0, 1, 0); add("dblvoices", "Doubler Voices", "", 0, 1, 0, "2|4"); add("dbldetune", "Doubler Detune", "ct", 0, 40, 9); add("dbltime", "Doubler Time", "ms", 10, 45, 20); add("dblspread", "Doubler Spread", "", 0, 1, 0.9); add("stereo", "Vocal Stereo", "", 0, 1, 0); add("output", "Vocal Output", "dB", -24, 24, 0); add("focus", "Vocal EQ Focus", "", -1, 1, 0); add("send", "Vocal Reverb Send", "", 0, 1, 0);
        mod(mChoir, "choir");
        static const std::string modes = [] { std::string s; for (const auto& a : kChoirModes) { if (!s.empty()) s += '|'; s += a.name; } return s; }();
        const ChoirMode& c = kChoirModes[0]; const char* notes = "C|C#|D|Eb|E|F|F#|G|Ab|A|Bb|B";
        add("mode", "Choir Mode", "", 0, kChoirModeCount - 1, 0, modes.c_str()); add("voices", "Choir Voices", "", 1, 16, c.voices, "1|2|3|4|5|6|7|8|9|10|11|12|13|14|15|16"); add("pitchvar", "Choir Pitch Variation", "ct", 0, 50, c.pitchVar); add("timing", "Choir Timing Variation", "ms", 0, 80, c.timing); add("formantvar", "Choir Formant Variation", "st", 0, 4, c.formantVar);
        add("vibrato", "Choir Vibrato", "", 0, 1, c.vibrato); add("vibrate", "Choir Vibrato Rate", "Hz", 3, 8, c.vibRate); add("formant", "Choir Formant", "st", -6, 6, c.formant); add("character", "Choir Character", "", 0, 7, c.character, kChoirCharacters); add("charamount", "Choir Character Amount", "", 0, 1, 0.8);
        add("harmony", "Choir Harmony", "", 0, 10, c.harmony, kChoirHarmonies); for (int i = 1; i <= 4; i++) add("custom" + std::to_string(i), "Custom Interval " + std::to_string(i), "steps", -14, 14, 0, "-14|-13|-12|-11|-10|-9|-8|-7|-6|-5|-4|-3|-2|-1|Off|+1|+2|+3|+4|+5|+6|+7|+8|+9|+10|+11|+12|+13|+14");
        add("scale", "Choir Scale", "", 0, 10, 1, kChoirScales); add("key", "Choir Key", "", 0, 11, 0, notes); add("intensity", "Harmony Intensity", "", 0, 1, c.intensity); add("tune", "Choir Tune", "", 0, 1, c.tune); add("breath", "Choir Breath", "", 0, 1, c.breath); add("blur", "Choir Blur", "", 0, 1, c.blur); add("width", "Choir Width", "", 0, 1, c.width);
        add("lead", "Lead Level", "dB", -60, 6, 0); add("level", "Choir Level", "dB", -40, 12, -4); add("send", "Choir Reverb Send", "", 0, 1, c.send); add("quality", "Choir Quality", "", 0, 2, 1, "Eco|Studio|Ultra"); add("lowcut", "Choir Low Cut", "Hz", 20, 500, 90, nullptr, true);
        for (int i = 1; i <= 16; i++) add("v" + std::to_string(i) + "level", "Voice " + std::to_string(i) + " Level", "dB", -40, 6, 0);
        for (int i = 1; i <= 16; i++) add("v" + std::to_string(i) + "pan", "Voice " + std::to_string(i) + " Pan", "", -1, 1, 0);
        return t; }();
    return table;
}
constexpr int gOutput = mGlobal * 100, gQuality = gOutput + 1, gCompare = gOutput + 2, gOnFirst = gOutput + 3;
inline int onAddress(int module) { return gOnFirst + module - mEq; }
/// The settings a choir mode starts from, as (parameter index, value).
inline std::array<std::pair<int, float>, 15> choirDefaults(int mode) { const ChoirMode& m = kChoirModes[(int)clampd(mode, 0, kChoirModeCount - 1)];
    return {{{1, m.voices}, {2, m.pitchVar}, {3, m.timing}, {4, m.formantVar}, {5, m.vibrato}, {6, m.vibRate}, {7, m.formant}, {8, (float)m.character}, {10, (float)m.harmony}, {17, m.intensity}, {18, m.tune}, {19, m.breath}, {20, m.blur}, {21, m.width}, {24, m.send}}}; }
/// The settings an algorithm starts from, as (parameter index, value). The interface applies them when an algorithm is picked.
inline std::array<std::pair<int, float>, 16> reverbDefaults(int algorithm) { const RvDefaults& d = kRvAlgos[(int)clampd(algorithm, 0, kRvCount - 1)].d;
    return {{{4, d.pre}, {5, d.decay}, {6, d.size}, {7, d.diffusion}, {8, d.density}, {9, d.damping}, {11, d.early}, {12, d.late}, {14, d.modDepth}, {15, d.modRate}, {16, d.width}, {17, d.low}, {18, d.high}, {19, d.feedback}, {21, d.pitch}, {22, d.shimmer}}}; }
} // namespace vm
