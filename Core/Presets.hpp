// Factory presets. A preset is a complete state: every parameter returns to its default, then these values apply.
#pragma once
#include "Parameters.hpp"
namespace vm {
struct FactoryPreset { const char* category; const char* name; const char* description; std::vector<std::pair<const char*, double>> values; };
inline const std::vector<FactoryPreset>& factoryPresets() {
    static const std::vector<FactoryPreset> list = {
        {"Vocals", "Natural Vocal", "Light control and gentle cleanup. The voice, only steadier.", {{"vocal.essrange", 5}, {"vocal.cratio", 2.2}, {"vocal.cthresh", -20}, {"vocal.cmakeup", 2}, {"vocal.presence", 1}, {"vocal.air", 1.5}, {"vocal.sat", 0.05}, {"vocal.exciter", 0}, {"vocal.sparkle", 0}}},
        {"Vocals", "Vocal Shine", "Brighter top and a touch of harmonics for a finished sound.", {{"vocal.essrange", 9}, {"vocal.esssens", 0.6}, {"vocal.presence", 2.5}, {"vocal.air", 4.5}, {"vocal.exciter", 0.2}, {"vocal.sparkle", 0.3}, {"vocal.clarity", 0.5}, {"vocal.cratio", 3}, {"vocal.cmakeup", 3}}},
        {"Vocals", "Air and Clarity", "Opens dull recordings. Clarity lifts only while the voice needs it.", {{"vocal.clarity", 0.9}, {"vocal.air", 6}, {"vocal.cleanup", 0.6}, {"vocal.warmth", 0}, {"vocal.presence", 1}, {"vocal.sparkle", 0.25}, {"vocal.essrange", 9}, {"vocal.esssens", 0.6}, {"vocal.sat", 0}}},
        {"Vocals", "Warm Vocal", "Fuller low end, softer top and valve-inspired colour.", {{"vocal.warmth", 0.7}, {"vocal.focus", -0.3}, {"vocal.sat", 0.3}, {"vocal.presence", 0.5}, {"vocal.air", 1}, {"vocal.exciter", 0}, {"vocal.sparkle", 0}, {"vocal.cattack", 12}, {"vocal.crelease", 160}, {"vocal.hpf", 65}}},
        {"Vocals", "Rap Vocal", "Tight, forward and dense, with firm pop control.", {{"vocal.hpf", 95}, {"vocal.hpfslope", 2}, {"vocal.plosive", 0.8}, {"vocal.cthresh", -26}, {"vocal.cratio", 5}, {"vocal.cattack", 2.5}, {"vocal.crelease", 55}, {"vocal.cmakeup", 6}, {"vocal.presence", 3.5}, {"vocal.sat", 0.25}, {"vocal.cleanup", 0.5}, {"vocal.essrange", 8}}},
        {"Vocals", "Pop Vocal", "Polished and level, with width from a quiet double.", {{"vocal.cthresh", -25}, {"vocal.cratio", 4}, {"vocal.cattack", 4}, {"vocal.crelease", 70}, {"vocal.cmakeup", 5.5}, {"vocal.presence", 2.5}, {"vocal.air", 4}, {"vocal.sparkle", 0.2}, {"vocal.double", 0.18}, {"vocal.dbldetune", 8}, {"vocal.essrange", 9}, {"vocal.esssens", 0.6}}},
        {"Vocals", "Electronic Vocal", "Hard-edged and wide, with four doubled voices.", {{"vocal.hpf", 120}, {"vocal.cthresh", -30}, {"vocal.cratio", 8}, {"vocal.cattack", 1}, {"vocal.crelease", 45}, {"vocal.cmakeup", 8}, {"vocal.sat", 0.5}, {"vocal.exciter", 0.4}, {"vocal.presence", 3}, {"vocal.double", 0.5}, {"vocal.dblvoices", 1}, {"vocal.dbldetune", 18}, {"vocal.stereo", 0.4}, {"vocal.essrange", 10}, {"vocal.esssens", 0.65}}},
        {"Vocals", "Spoken Voice", "Clear, even speech for narration and podcasts. Breaths are softened.", {{"vocal.hpf", 75}, {"vocal.plosive", 0.8}, {"vocal.cthresh", -24}, {"vocal.cratio", 3}, {"vocal.crelease", 180}, {"vocal.cmakeup", 4}, {"vocal.cleanup", 0.5}, {"vocal.clarity", 0.5}, {"vocal.air", 1}, {"vocal.sparkle", 0}, {"vocal.exciter", 0}, {"vocal.sat", 0.05}, {"vocal.breath", -0.5}}},
        {"Vocals", "Sibilance Control", "Strong split-band de-essing and little else. A repair tool.", {{"vocal.essrange", 14}, {"vocal.esssens", 0.75}, {"vocal.essthresh", -58}, {"vocal.essfreq", 6000}, {"vocal.presence", 0}, {"vocal.air", 0}, {"vocal.exciter", 0}, {"vocal.sparkle", 0}, {"vocal.sat", 0}, {"vocal.warmth", 0}, {"vocal.cleanup", 0}, {"vocal.clarity", 0}, {"vocal.cratio", 1}, {"vocal.cmakeup", 0}}},
        {"Choir", "Gospel Ensemble", "Ten powerful singers in close three-part harmony. Set Key and Scale to your song.", {{"choir.mode", 1}, {"choir.level", -3}, {"reverb.algorithm", 4}, {"reverb.mix", 0.5}}},
        {"Choir", "Classical Choir", "Twelve voices in four parts, men and women, in a concert hall.", {{"choir.mode", 2}, {"choir.level", -3}, {"reverb.algorithm", 6}, {"reverb.mix", 0.6}}},
        {"Choir", "Cinematic Choir", "Sixteen voices with octaves above and below, softened into a wide wall.", {{"choir.mode", 11}, {"choir.level", 0}, {"choir.lead", -6}, {"reverb.algorithm", 7}, {"reverb.mix", 0.6}}},
        {"Choir", "Ethereal Voices", "Breathy, slow and weightless, with a shimmer tail.", {{"choir.mode", 9}, {"choir.character", 6}, {"choir.level", -1}, {"choir.lead", -8}, {"reverb.algorithm", 17}, {"reverb.mix", 0.6}}},
        {"Choir", "Synthetic Choir", "Perfectly tuned machine voices in four parts.", {{"choir.mode", 10}, {"choir.level", -2}, {"reverb.algorithm", 14}, {"reverb.mix", 0.5}}},
        {"Choir", "Wide Vocal Ensemble", "Six extra singers in unison, spread wide around the lead.", {{"choir.mode", 4}, {"choir.width", 1}, {"choir.level", -5}, {"reverb.algorithm", 1}, {"reverb.mix", 0.35}}},
    };
    return list;
}
inline const ParamDef* findParam(const std::string& id) { for (const auto& d : paramTable()) if (d.id == id) return &d; return nullptr; }
/// Calls set(address, value) for every parameter of a preset.
template <class F> void applyPreset(const FactoryPreset& p, F&& set) {
    for (const auto& d : paramTable()) set(d.address, d.def);
    if (std::string(p.category) == "Vocals") set(onAddress(mVocal), 1.0);
    if (std::string(p.category) == "Choir") {      // choir presets bring their own room, fed only by the sends
        set(onAddress(mChoir), 1.0); set(onAddress(mReverb), 1.0);
        for (const auto& v : p.values) { if (!std::strcmp(v.first, "choir.mode")) for (const auto& d : choirDefaults((int)v.second)) set(mChoir * 100 + d.first, d.second); if (!std::strcmp(v.first, "reverb.algorithm")) for (const auto& d : reverbDefaults((int)v.second)) set(mReverb * 100 + d.first, d.second); }
        set(mReverb * 100 + 25, 1.0);
    }
    for (const auto& v : p.values) if (const ParamDef* d = findParam(v.first)) set(d->address, v.second);
}
} // namespace vm
