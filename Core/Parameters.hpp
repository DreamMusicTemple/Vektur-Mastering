// The one parameter table. AU addresses, UI, presets and DSP all read it, so they cannot drift apart.
// address = module * 100 + index. Addresses and ids are PERMANENT after the first release: append only.
#pragma once
#include "Common.hpp"
#include <cstring>
#include <string>
namespace vm {
enum ModuleId { mInput = 0, mEq, mComp, mVariMu, mMultiband, mHeat, mTransient, mSmash, mClip, mStereo, mLimiter, mGlobal, kModuleCount };
constexpr int kFirstMovable = mEq, kMovable = 9;                // mEq ... mStereo can be reordered; input first, limiter last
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
        return t; }();
    return table;
}
constexpr int gOutput = mGlobal * 100, gQuality = gOutput + 1, gCompare = gOutput + 2, gOnFirst = gOutput + 3;
inline int onAddress(int module) { return gOnFirst + module - mEq; }
} // namespace vm
