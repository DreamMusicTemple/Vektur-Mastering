#pragma once
#include <chrono>
#include <functional>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>
using namespace vm;
struct RvSt { std::vector<double> l, r; };
inline double rvNow() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
inline std::vector<double> rvParams(int algo, bool wetOnly = true) { std::vector<double> p(80, 0); for (auto& d : paramTable()) if (d.address / 100 == mReverb) p[d.address % 100] = d.def; for (auto& d : reverbDefaults(algo)) p[d.first] = d.second; p[0] = algo; if (wetOnly) p[Reverb::Mix] = 1; return p; }
inline void rvRun(Reverb& r, RvSt& s, const std::vector<double>& p, int blk = kSlice) { for (size_t i = 0; i < s.l.size(); i += (size_t)blk) { r.update(p.data(), 1); r.process(&s.l[i], &s.r[i], (int)std::min<size_t>((size_t)blk, s.l.size() - i)); } }
inline void rvSettle(Reverb& r, const std::vector<double>& p, double sr) { RvSt z; z.l.assign((size_t)(sr * 0.5), 0); z.r = z.l; rvRun(r, z, p); }
inline void rvRun(RvSt& s, const std::vector<double>& p, double sr) { auto r = std::make_unique<Reverb>(); r->prepare(sr); rvSettle(*r, p, sr); rvRun(*r, s, p); }
inline double rvRms(const std::vector<double>& x, size_t a, size_t b) { double e = 1e-30; for (size_t i = a; i < b && i < x.size(); i++) e += x[i] * x[i]; return 10 * std::log10(e / (double)(b - a)); }
inline RvSt rvMusic(double sec, double sr) { RvSt s; const size_t n = (size_t)(sec * sr); s.l.resize(n); s.r.resize(n); Rng32 r; for (size_t i = 0; i < n; i++) { const double t = i / sr, k = std::fmod(t, 0.5), sn = std::fmod(t + 0.5, 1); const double v = 0.4 * std::exp(-k * 9) * std::sin(2 * kPi * 60 * k) + 0.25 * std::exp(-sn * 18) * r.bi() + 0.12 * (std::sin(2 * kPi * 220 * t) + std::sin(2 * kPi * 277.2 * t) + std::sin(2 * kPi * 329.6 * t)) * (0.6 + 0.4 * std::sin(2 * kPi * 0.5 * t)); s.l[i] = v + 0.05 * std::sin(2 * kPi * 440 * t); s.r[i] = v + 0.05 * std::sin(2 * kPi * 554 * t); } return s; }
/// Decay time from the backward-integrated energy of an octave band after a noise burst (-5 to -30 dB, as ISO 3382 T25 x 2.4).
inline double rvRt60(int algo, std::vector<double> p, double sr, double band, int quality = -1) { (void)algo; if (quality >= 0) p[Reverb::QualityP] = quality; p[Reverb::Early] = 0; const double sec = std::min(20.0, 0.8 + p[Reverb::Decay] * 1.3); RvSt s; s.l.assign((size_t)(sr * sec), 0); s.r = s.l; Rng32 g; SvfCoef c; c.bandpass(band, 1.414, sr); SvfState f[4]; for (size_t i = 0; i < (size_t)(sr * 0.3); i++) { s.l[i] = f[0].tick(c, f[1].tick(c, 0.8 * g.bi())); s.r[i] = f[2].tick(c, f[3].tick(c, 0.8 * g.bi())); } rvRun(s, p, sr);
    SvfState h[4]; std::vector<double> e(s.l.size()); double sum = 0; for (size_t i = 0; i < e.size(); i++) { const double a = h[0].tick(c, h[1].tick(c, s.l[i])), b = h[2].tick(c, h[3].tick(c, s.r[i])); e[i] = a * a + b * b; } for (size_t i = e.size(); i-- > 0;) { sum += e[i]; e[i] = sum; }
    const size_t o = (size_t)(sr * (0.32 + p[Reverb::PreDelay] * 0.001)); const double ref = e[o]; size_t a = 0, b = 0; for (size_t i = o; i < e.size(); i++) { const double d = 10 * std::log10(e[i] / ref + 1e-30); if (!a && d < -5) a = i; if (!b && d < -30) { b = i; break; } } return a && b ? (double)(b - a) / sr * 60 / 25 : -1; }
