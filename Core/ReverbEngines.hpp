// Late-reverberation engines. Each family has its own structure; they share only primitives.
//   Room      16-line feedback delay network, line lengths and wall losses from the room table
//   Ring      two- or four-stage all-pass ring (Plate, Vintage Digital, Studio Digital)
//   Spring    dispersive all-pass cascades in a feedback loop
//   Burst     sparse velvet-noise convolution with drawn envelopes (Gated, Reverse)
//   Grain     grain cloud into a small network
//   Spectral  power-spectrum decay with phase resynthesis
//   Interstellar  the shipping Vektur Interstellar engine, unmodified
#pragma once
#include "Interstellar/InterstellarEngine.hpp"
#include "ReverbAlgorithms.hpp"
#include "ReverbCommon.hpp"
namespace vm {
struct RvControls { float decay = 2, size = 1, diffusion = .7f, density = .6f, damping = .3f, dampHz = 5000, low = 1, high = .6f, modDepth = .2f, modRate = .5f, pitch = 12, shimmer = 0, feedback = 0, width = 1; bool freeze = false; float inPeak = 0; };
struct RvEngine {
    virtual ~RvEngine() = default;
    virtual void init(Arena&, float sr, const RvAlgo&, int quality) = 0;   // render thread; arena already cleared; no allocation
    virtual void process(const RvControls&, const float* inL, const float* inR, float* outL, float* outR, int n) = 0;
    virtual float guard() const { return 1; }
};
inline float airCoef(float damping, float sr) { return damping <= 0.001f ? 1.f : (float)onePole(1 / (2 * kPi * 20000 * std::pow(0.09, damping)), sr); }

/// Feedback delay network used by rooms, halls, shimmers and, at half size, the granular engine.
class Network {
public:
    static constexpr int kMax = 16;
    void init(Arena& a, float rate, float minMs, float maxMs, int lines, int ip, uint32_t seed) {
        sr = rate; N = lines; interp = ip; rng.s = seed * 2654435761u | 1; first = true; guard.reset();
        for (int i = 0; i < N; i++) {
            const float x = ((float)i + 0.35f * rng.uni()) / (float)(N - 1 + 0.35f); base[i] = minMs * std::pow(maxMs / minMs, std::min(1.f, x)) * 0.001f;
            line[i].init(a, (int)(base[i] * 2.05f * sr) + 260 + (int)(0.004f * sr)); ap[i].init(a, (int)((0.0031f + 0.0049f * rng.uni()) * sr)); f[i] = {}; ph[i] = rng.uni(); rate_[i] = 0.7f + 0.6f * rng.uni(); cur[i] = 0; }
        // rows of a Hadamard matrix as output signs: left and right are orthogonal, so the tail is wide but mono-safe
        for (int i = 0; i < N; i++) { sL[i] = (__builtin_popcount((unsigned)(i & 5)) & 1) ? -1.f : 1.f; sR[i] = (__builtin_popcount((unsigned)(i & 6)) & 1) ? -1.f : 1.f; }
    }
    struct Set { float t60, size, density, damping, dampHz, low, high, modMs, modHz, loop = 1, hold = 0, evolve = 0; };
    void process(const Set& s, const float* inL, const float* inR, float* oL, float* oR, int n) {
        float x[kMax][kSlice]; const float cl = (float)onePole(1 / (2 * kPi * 220), sr), ch = (float)onePole(1 / (2 * kPi * s.dampHz), sr), ca = airCoef(s.damping, sr), g = 0.65f * s.density; const float k = first ? 1.f : 1 - std::exp(-(float)n / (0.12f * sr));
        if (first || s.t60 != lt || s.size != ls || s.low != ll || s.high != lh || g != lg) { lt = s.t60; ls = s.size; ll = s.low; lh = s.high; lg = g; float e = 0; for (int i = 0; i < N; i++) { dg[i].set(base[i] * s.size + ap[i].d / sr, s.t60, s.low, s.high); e += 1 - dg[i].g * dg[i].g; } norm = std::pow(std::max(e / N, 1e-4f), 0.42f); }
        const float hold = s.hold, inG = (1 - hold) * norm / std::sqrt((float)N * 0.5f); evo += 0.02f * (float)n / sr; if (evo >= 1) evo -= 1;
        float pk = 0;
        for (int i = 0; i < N; i++) {
            ph[i] += s.modHz * rate_[i] * (float)n / sr; ph[i] -= std::floor(ph[i]);
            float t = base[i] * s.size * sr; const float m = s.modMs * 0.001f * sr * (1 - hold); if (m > 0.01f) t += m * (1 + std::sin(6.2831853f * ph[i])); else t = std::round(t);
            t = clampd(t, kSlice + 6, line[i].len - 6); const float from = cur[i] > 0 ? cur[i] : t; float to = from + (t - from) * k; if (m <= 0.01f && std::fabs(t - to) < 0.02f) to = t; cur[i] = to;
            line[i].read(x[i], n, from, to, interp); ap[i].process(x[i], n, g);
            if (hold < 1) { float y[kSlice]; std::copy(x[i], x[i] + n, y); f[i].process(y, n, dg[i].g, dg[i].rl, dg[i].rh, cl, ch, ca); for (int j = 0; j < n; j++) x[i][j] = y[j] + (x[i][j] - y[j]) * hold; }
        }
        first = false; const float o = std::sqrt(2.f / (float)N);
        for (int j = 0; j < n; j++) { float l = 0, r = 0; for (int i = 0; i < N; i++) { const float w = s.evolve > 0 ? 1 + s.evolve * std::sin(6.2831853f * (evo * (float)(1 + i % 3) + (float)i * 0.31f)) : 1.f; l += sL[i] * x[i][j] * w; r += sR[i] * x[i][j] * w; } oL[j] = l * o; oR[j] = r * o; }
        for (int h = N / 2; h >= 1; h /= 2) for (int a = 0; a < N; a += 2 * h) for (int b = a; b < a + h; b++) for (int j = 0; j < n; j++) { const float u = x[b][j], v = x[b + h][j]; x[b][j] = u + v; x[b + h][j] = u - v; }
        const float mg = s.loop * guard.g / std::sqrt((float)N);
        for (int i = 0; i < N; i++) { const float* in = i & 1 ? inR : inL; const float sg = (i & 2 ? -inG : inG); for (int j = 0; j < n; j++) { x[i][j] = x[i][j] * mg + in[j] * sg; pk = std::max(pk, std::fabs(x[i][j])); } line[i].write(x[i], n); }
        guard.next(pk, 1.6f, n, sr);
    }
    LoopGuard guard;
private:
    float sr = 48000, base[kMax], ph[kMax], rate_[kMax], cur[kMax], sL[kMax], sR[kMax], norm = 1, evo = 0, lt = -1, ls = 0, ll = 0, lh = 0, lg = -1; int N = 16, interp = 1; bool first = true;
    Ring line[kMax]; Diffuser ap[kMax]; LoopFilter f[kMax]; DecayGains dg[kMax]; Rng32 rng;
};

class RoomEngine : public RvEngine {
public:
    void init(Arena& a, float rate, const RvAlgo& al, int q) override { sr = rate; mode = al.mode; net.init(a, rate, al.lineMin, al.lineMax, q == 0 ? 8 : 16, q == 0 ? 0 : q == 3 ? 2 : 1, (uint32_t)(al.lineMax * 10 + al.w)); hold = 0; act = 0; }
    void process(const RvControls& c, const float* l, const float* r, float* ol, float* orr, int n) override {
        const bool inf = mode == rmInfinite || mode == rmHold; hold += ((c.freeze ? 1.f : 0.f) - hold) * (1 - std::exp(-(float)n / (0.03f * sr))); if (c.freeze && hold > 0.999f) hold = 1; if (!c.freeze && hold < 0.001f) hold = 0;
        Network::Set s{inf ? 4000.f : c.decay, c.size, c.density, inf ? 0 : c.damping, c.dampHz, inf ? 1 : c.low, inf ? 1 : c.high, c.modDepth * c.modDepth * 2.6f, 0.05f + c.modRate};
        if (mode == rmHold) { const bool on = c.inPeak > 0.02f; act += ((on ? 1.f : 0.f) - act) * (1 - std::exp(-(float)n / ((on ? 0.05f : 0.4f) * sr))); s.t60 = c.decay + (4000 - c.decay) * (1 - act) * (1 - act); }   // new phrases replace the held one
        if (mode == rmInfinite) s.t60 = 60 + c.decay * 60;
        s.hold = hold; if (mode == rmEvolve) s.evolve = 0.85f * (1 - hold); net.process(s, l, r, ol, orr, n); }
    float guard() const override { return net.guard.g; }
private: Network net; RvMode mode = rmNormal; float sr = 48000, hold = 0, act = 0;
};

/// All-pass ring. Signal circulates through every stage, so echoes thicken quickly with a bright, even onset.
/// Stage: all-pass 1 -> delay 1 -> loop filter -> all-pass 2 -> delay 2 -> next stage; the last stage feeds the first.
class RingEngine : public RvEngine {
public:
    void init(Arena& a, float rate, const RvAlgo& al, int quality) override {
        sr = rate; mode = al.mode; q = quality; S = mode == rmNormal ? 2 : 4; first = true; hold = 0; guard_.reset(); for (int c = 0; c < 2; c++) { lp1[c] = lp2[c] = 0; os[c].reset(); }
        static constexpr float P[2][4] = {{11.9f, 71.3f, 31.1f, 60.7f}, {16.3f, 67.9f, 42.1f, 52.3f}};      // ms
        static constexpr float V[4][4] = {{13.1f, 37.9f, 21.7f, 53.3f}, {17.3f, 43.1f, 25.9f, 61.1f}, {15.7f, 40.7f, 23.3f, 57.7f}, {19.9f, 47.3f, 28.1f, 67.9f}};
        static constexpr float D[4][4] = {{8.9f, 31.7f, 13.7f, 44.9f}, {10.7f, 36.1f, 16.3f, 49.7f}, {9.7f, 33.9f, 14.9f, 47.1f}, {11.9f, 39.7f, 18.1f, 52.9f}};
        for (int s = 0; s < S; s++) { const float* t = mode == rmNormal ? P[s] : mode == rmVintage ? V[s] : D[s]; for (int k = 0; k < 4; k++) { ms[s][k] = t[k] * 0.001f; r[s][k].init(a, (int)(ms[s][k] * 2.05f * sr) + 300); cur[s][k] = 0; } f[s] = {}; ph[s] = 0.25f * (float)s; }
    }
    void process(const RvControls& c, const float* inL, const float* inR, float* oL, float* oR, int n) override {
        const float cl = (float)onePole(1 / (2 * kPi * 220), sr), ch = (float)onePole(1 / (2 * kPi * c.dampHz), sr), ca = airCoef(c.damping, sr), k = first ? 1.f : 1 - std::exp(-(float)n / (0.12f * sr)); const bool vin = mode == rmVintage;
        const float g1 = 0.35f + 0.35f * c.density, g2 = 0.3f + 0.25f * c.density; float in[2][kSlice]; std::copy(inL, inL + n, in[0]); std::copy(inR, inR + n, in[1]);
        if (vin) {   // converter of an early unit: soft overload, 10 kHz bandwidth, 13-bit steps; oversampled because the overload makes harmonics
            const int oq = q <= 1 ? kEco : q == 2 ? kStudio : kUltra; const float a = (float)onePole(1 / (2 * kPi * 9800), sr);
            for (int s = 0; s < 2; s++) for (int i = 0; i < n; i++) { const float v = (float)os[s].process(in[s][i], oq, [](double x) { return x / std::sqrt(1 + 0.25 * x * x); }); lp1[s] += a * (v - lp1[s]); lp2[s] += a * (lp1[s] - lp2[s]); in[s][i] = std::round(lp2[s] * 4096.f) * (1 / 4096.f); } }
        const float fr = c.freeze ? 1.f : 0.f; hold += (fr - hold) * (1 - std::exp(-(float)n / (0.03f * sr))); if (std::fabs(fr - hold) < 0.001f) hold = fr;
        float x[4][4][kSlice], acc[2][kSlice] = {}, pk = 0;
        for (int s = 0; s < S; s++) { ph[s] += (0.05f + c.modRate) * (1 + 0.13f * (float)s) * (float)n / sr; ph[s] -= std::floor(ph[s]);
            for (int j = 0; j < 4; j++) { float t = ms[s][j] * c.size * sr; const float m = c.modDepth * c.modDepth * 0.0022f * sr * (1 - hold); if (j == 0 && m > 0.01f) { t += m * (1 + std::sin(6.2831853f * ph[s])); if (vin) t = std::round(t * 0.5f) * 2; } else t = std::round(t);
                t = clampd(t, kSlice + 6, r[s][j].len - 6); const float from = cur[s][j] > 0 ? cur[s][j] : t; float to = from + (t - from) * k; if (std::fabs(t - to) < 0.02f) to = t; cur[s][j] = to; r[s][j].read(x[s][j], n, from, to, vin || q == 0 ? 0 : q == 3 ? 2 : 1); } }
        const float lg = guard_.g;
        for (int s = 0; s < S; s++) {
            float sec = 0; for (int j = 0; j < 4; j++) sec += ms[s][j] * c.size; if (S == 2) sec *= 1.04f + 0.1f * c.density;      // measured: the short ring's all-passes store energy a little longer
            DecayGains d; d.set(sec, c.decay, c.low, c.high); const float nrm = std::pow(std::max(1 - d.g * d.g, 1e-4f), 0.42f) * (1 - hold);
            float y[kSlice], w[4][kSlice]; std::copy(x[s][1], x[s][1] + n, y); f[s].process(y, n, d.g, d.rl, d.rh, cl, ch, ca);
            const float *src = in[s & 1], *prev = x[(s + S - 1) % S][3]; const int sd = s & 1;
            for (int i = 0; i < n; i++) {
                y[i] += (x[s][1][i] - y[i]) * hold; const float v = src[i] * nrm + prev[i] * lg;
                w[0][i] = v + g1 * x[s][0][i]; w[1][i] = x[s][0][i] - g1 * w[0][i];
                w[2][i] = y[i] - g2 * x[s][2][i]; w[3][i] = x[s][2][i] + g2 * w[2][i]; pk = std::max(pk, std::fabs(w[0][i]));
                acc[sd][i] += x[s][3][i] * 0.7f + x[s][2][i] * 0.35f; acc[1 - sd][i] += x[s][1][i] * 0.55f - x[s][2][i] * 0.35f; }
            for (int j = 0; j < 4; j++) r[s][j].write(w[j], n);
        }
        guard_.next(pk, 1.8f, n, sr); first = false; const float o = 1.4f / std::sqrt((float)S); for (int i = 0; i < n; i++) { oL[i] = acc[0][i] * o; oR[i] = acc[1][i] * o; }
    }
    float guard() const override { return guard_.g; }
private:
    float sr = 48000, ms[4][4], cur[4][4], ph[4], lp1[2], lp2[2], hold = 0; int S = 2, q = 1; bool first = true; RvMode mode = rmNormal; Ring r[4][4]; LoopFilter f[4]; LoopGuard guard_; Oversampler os[2];
};

/// Three springs. Each is a loop through a long cascade of stretched all-passes, which delays high notes more than low ones: the chirp of a real coil.
class SpringEngine : public RvEngine {
public:
    static constexpr int kSprings = 3, kMaxSec = 72;
    void init(Arena& a, float rate, const RvAlgo&, int q) override { sr = rate; secs = q == 0 ? 28 : q == 1 ? 44 : q == 2 ? 60 : kMaxSec; st = std::max(1, (int)std::lround(sr / 9600)); guard_.reset(); hold = 0;
        for (int s = 0; s < kSprings; s++) { r[s].init(a, (int)(0.12f * sr) + 80); z[s] = a.take((size_t)(kMaxSec * st)); f[s] = {}; tone[s][0].reset(); tone[s][1].reset(); cur[s] = 0; pos = 0; ph[s] = 0.33f * (float)s; } lp.lowpass(4300, 0.8, sr); hp.highpass(90, 0.7, sr); }
    void process(const RvControls& c, const float* inL, const float* inR, float* oL, float* oR, int n) override {
        static constexpr float len[3] = {33.1f, 38.7f, 45.3f}; static constexpr float pan[3] = {0.15f, 0.85f, 0.5f};
        const float a = 0.35f + 0.32f * c.density, cl = (float)onePole(1 / (2 * kPi * 220), sr), ch = (float)onePole(1 / (2 * kPi * std::min(c.dampHz, 3000.f)), sr), ca = airCoef(c.damping, sr), gd = (float)(secs * st) * (1 - a) / (1 + a) / sr;
        { const float fr = c.freeze ? 1.f : 0.f; hold += (fr - hold) * (1 - std::exp(-(float)n / (0.03f * sr))); if (std::fabs(fr - hold) < 0.001f) hold = fr; } std::fill(oL, oL + n, 0.f); std::fill(oR, oR + n, 0.f); float pk = 0; int p0 = pos;
        for (int s = 0; s < kSprings; s++) {
            ph[s] += (0.05f + c.modRate) * (float)n / sr; ph[s] -= std::floor(ph[s]); float t = len[s] * 0.001f * c.size * sr; const float m = c.modDepth * c.modDepth * 0.0009f * sr * (1 - hold); if (m > 0.01f) t += m * (1 + std::sin(6.2831853f * ph[s])); else t = std::round(t); t = clampd(t, kSlice + 6, r[s].len - 6);
            const float from = cur[s] > 0 ? cur[s] : t; float to = from + (t - from) * (1 - std::exp(-(float)n / (0.12f * sr))); if (std::fabs(t - to) < 0.02f) to = t; cur[s] = to; float x[kSlice]; r[s].read(x, n, from, to, 1);
            DecayGains d; d.set(to / sr + gd, c.decay, c.low, c.high); const float nrm = std::pow(std::max(1 - d.g * d.g, 1e-4f), 0.42f) * 1.6f * (1 - hold); float y[kSlice]; std::copy(x, x + n, y); f[s].process(y, n, d.g, d.rl, d.rh, cl, ch, ca); for (int i = 0; i < n; i++) y[i] += (x[i] - y[i]) * hold;
            pos = p0; for (int i = 0; i < n; i++) {
                const float in = 0.5f * (inL[i] + inR[i]); float v = (float)tone[s][0].tick(lp, tone[s][1].tick(hp, in)) * nrm - y[i] * guard_.g;      // each reflection inverts, as at a clamped spring end
                float* q = z[s] + pos * kMaxSec; for (int k = 0; k < secs; k++) { const float w = v - a * q[k]; v = q[k] + a * w; q[k] = w; } if (++pos >= st) pos = 0;
                pk = std::max(pk, std::fabs(v)); x[i] = v; oL[i] += v * (1 - pan[s]) * 1.3f; oR[i] += v * pan[s] * 1.3f * (s == 1 ? -1.f : 1.f); }
            r[s].write(x, n); }
        guard_.next(pk, 1.8f, n, sr); }
    float guard() const override { return guard_.g; }
private: float sr = 48000, *z[3], cur[3], ph[3], hold = 0; int secs = 40, st = 5, pos = 0; Ring r[3]; LoopFilter f[3]; SvfCoef lp, hp; SvfState tone[3][2];  LoopGuard guard_;
};

/// Velvet-noise convolution: hundreds of single echoes with random signs under a drawn envelope. Gated keeps full density then stops dead; Reverse swells.
class BurstEngine : public RvEngine {
public:
    static constexpr int kMaxTaps = 420;
    void init(Arena& a, float rate, const RvAlgo& al, int q) override { sr = rate; mode = al.mode; taps = q == 0 ? 130 : q == 1 ? 220 : q == 2 ? 320 : kMaxTaps; maxS = 2.2f; ring[0].init(a, (int)(maxS * sr) + 200); ring[1].init(a, (int)(maxS * sr) + 200); lastLen = -1; fade = 1; bank = 0; held = false; lp[0] = lp[1] = 0; for (int c = 0; c < 2; c++) for (int k = 0; k < 2; k++) post[c][k].init(a, (int)((0.0047f + 0.0031f * (float)k + 0.0007f * (float)c) * sr)); }
    void process(const RvControls& c, const float* inL, const float* inR, float* oL, float* oR, int n) override {
        const float length = clampd(c.decay * (0.6f + 0.4f * c.size), 0.03, maxS - 0.05); const float dens = 0.35f + 0.65f * c.density, key = length * 1000 + dens * 7;
        if (std::fabs(key - lastLen) > 0.5f && fade >= 1) { bank ^= 1; draw(bank, length, dens); fade = lastLen < 0 ? 1 : 0; lastLen = key; }
        if (!c.freeze) { ring[0].write(inL, n); ring[1].write(inR, n); } else for (auto& r : ring) { const int loop = (int)(std::max(length, 0.5f) * sr); for (int i = 0; i < n; i++) r.push(r.at(loop)); }      // hold: the last stretch of input goes round for ever
        float a[2][kSlice] = {}, b[2][kSlice] = {}; run(bank, a, n); const float df = (float)n / (0.04f * sr); if (fade < 1) { run(bank ^ 1, b, n); for (int s = 0; s < 2; s++) for (int i = 0; i < n; i++) { const float w = fade + df * (float)i / (float)n; a[s][i] = a[s][i] * std::min(1.f, w) + b[s][i] * std::max(0.f, 1 - w); } fade = std::min(1.f, fade + df); }
        const float ca = airCoef(c.damping, sr); for (int s = 0; s < 2; s++) { post[s][0].process(a[s], n, 0.55f * c.diffusion); post[s][1].process(a[s], n, 0.5f * c.diffusion); float* o = s ? oR : oL; for (int i = 0; i < n; i++) { lp[s] += ca * (a[s][i] - lp[s]); o[i] = lp[s]; } } }
private:
    void draw(int k, float length, float dens) { count[k] = (int)((float)taps * dens); Rng32 rng; float e = 0; const float cell = length * sr / (float)count[k];
        for (int s = 0; s < 2; s++) for (int i = 0; i < count[k]; i++) { const float t = ((float)i + rng.uni()) * cell, x = t / (length * sr); float g = mode == rmGated ? (x < 0.02f ? x * 50 : 1 - 0.25f * x) : std::pow(10.f, -2.2f * (1 - x)); if (x > 0.985f) g *= (1 - x) / 0.015f; tap[k][s][i] = (int)t + kSlice + 1; gain[k][s][i] = rng.next() & 1 ? g : -g; e += g * g; }
        const float nrm = 1.0f / std::sqrt(e * 0.5f); for (int s = 0; s < 2; s++) for (int i = 0; i < count[k]; i++) gain[k][s][i] *= nrm; }
    void run(int k, float a[2][kSlice], int n) const { for (int s = 0; s < 2; s++) { const Ring& r = ring[s]; for (int i = 0; i < count[k]; i++) { int p = r.w - n - tap[k][s][i]; if (p < 0) p += r.len; const float g = gain[k][s][i]; if (p + n <= r.len) { const float* x = r.b + p; for (int j = 0; j < n; j++) a[s][j] += g * x[j]; } else for (int j = 0; j < n; j++) { int u = p + j; if (u >= r.len) u -= r.len; a[s][j] += g * r.b[u]; } } } }
    float sr = 48000, maxS = 2, lastLen = -1, fade = 1, lp[2]; int taps = 200, bank = 0, count[2] = {}, tap[2][2][kMaxTaps]; float gain[2][2][kMaxTaps]; bool held = false; RvMode mode = rmGated; Ring ring[2]; Diffuser post[2][2];
};

/// Grain cloud over a few seconds of recorded input, softened by a small network. Six behaviours, from smooth diffusion to scattered reversed fragments.
class GrainEngine : public RvEngine {
public:
    static constexpr int kGrains = 48; static constexpr float kSpan = 4;
    void init(Arena& a, float rate, const RvAlgo& al, int quality) override { sr = rate; mode = al.mode; q = quality; maxG = q == 0 ? 14 : q == 1 ? 24 : q == 2 ? 36 : kGrains; rec[0].init(a, (int)(kSpan * sr)); rec[1].init(a, (int)(kSpan * sr)); net.init(a, rate, al.lineMin, al.lineMax, 8, q == 0 ? 0 : 1, 77 + al.mode); for (auto& g : gr) g.on = false; clock = 0; filled = 0; frozen = 0; act = 0; rng.s = 99 + (uint32_t)al.mode; hold = 0; }
    void process(const RvControls& c, const float* inL, const float* inR, float* oL, float* oR, int n) override {
        const bool phrase = mode == rgFreeze && !c.freeze; if (phrase) act = c.inPeak > 0.02f ? 1 : std::max(0.f, act - (float)n / (0.25f * sr)); const bool stop = c.freeze || (mode == rgFreeze && act <= 0);   // Granular Freeze records while you play and holds when you stop
        if (!stop) { rec[0].write(inL, n); rec[1].write(inR, n); filled = std::min(filled + n, rec[0].len - 8); frozen = 0; }
        struct P { float len, spread, rev, jitter; }; static constexpr P tab[6] = {{0.09f, 0.12f, 0, 0}, {0.32f, 0.9f, 0.15f, 0.08f}, {0.11f, 0.7f, 0.25f, 0}, {0.42f, 1.0f, 0.3f, 0.06f}, {0.2f, 0.6f, 0.1f, 0.05f}, {0.16f, 2.6f, 0.5f, 0}}; const P& t = tab[mode - rgDiffuse];
        const float glen = clampd(t.len * c.size, 0.02, 0.9), over = 2 + (float)(maxG - 4) * c.density; const float step = std::max(24.f, glen * sr / over); float a[2][kSlice] = {};
        clock -= (float)n; while (clock <= 0) { spawn(c, t.spread * (0.4f + 0.6f * c.size), glen, t.rev, t.jitter); clock += step * (0.6f + 0.8f * rng.uni()); }
        const float amp = 1.15f / std::sqrt(over * 0.375f); const int w0 = rec[0].w;
        for (auto& g : gr) { if (!g.on) continue; for (int i = 0; i < n; i++) { if (g.wait > 0) { g.wait--; continue; } if (g.age >= g.len) { g.on = false; break; }
                const float wn = 0.5f - 0.5f * std::cos(6.2831853f * (float)g.age / (float)g.len); double p = g.pos; g.pos += g.inc; const int L = rec[0].len; if (g.pos >= L) g.pos -= L; else if (g.pos < 0) g.pos += L; g.age++;
                double d = (double)w0 - p; if (d <= 3) d += L; if (d > L - 4) d = L - 4; if (d < 3) d = 3; const float e = wn * amp; a[0][i] += e * g.l * rd(0, (float)d); a[1][i] += e * g.r * rd(1, (float)d); } }
        const float wetNet = 0.25f + 0.55f * c.diffusion; float nl[kSlice], nr[kSlice];
        hold += ((c.freeze ? 1.f : 0.f) - hold) * 0.05f; const float k = airCoef(c.damping, sr); for (int i = 0; i < n; i++) { lp[0] += k * (a[0][i] - lp[0]); lp[1] += k * (a[1][i] - lp[1]); a[0][i] = lp[0]; a[1][i] = lp[1]; }
        Network::Set s{c.decay, std::min(c.size, 1.6f), c.density, c.damping, c.dampHz, c.low, c.high, c.modDepth * c.modDepth * 2.6f, 0.05f + c.modRate}; net.process(s, a[0], a[1], nl, nr, n);
        for (int i = 0; i < n; i++) { oL[i] = a[0][i] * (1 - wetNet) + nl[i] * wetNet * 1.4f; oR[i] = a[1][i] * (1 - wetNet) + nr[i] * wetNet * 1.4f; } }
    float guard() const override { return net.guard.g; }
private:
    struct G { bool on = false; double pos = 0, inc = 1; float l = 1, r = 1; int age = 0, len = 1, wait = 0; };
    float rd(int c, float d) const { return q == 0 ? rec[c].linear(d) : rec[c].cubic(d); }
    void spawn(const RvControls& c, float spread, float glen, float rev, float jit) {
        int live = 0; G* g = nullptr; for (auto& x : gr) { if (x.on) live++; else if (!g) g = &x; } if (!g || live >= maxG || filled < 256) return;
        float semis = c.pitch; if (mode == rgScatter) { static constexpr float set[6] = {0, 0, 1, -1, 0.5833f, -0.4167f}; semis = c.pitch * set[(int)(rng.uni() * 5.99f)]; }      // unison, plus and minus the chosen interval, and close fifths
        semis += jit * rng.bi() * 2; double inc = std::exp2(clampd(semis, -24, 24) / 12.0); const bool back = rng.uni() < rev; const float len = glen * (0.7f + 0.6f * rng.uni()) * sr;
        const float L = (float)rec[0].len, travel = (float)inc * len, room = std::min((float)filled, L - 8) - 8; float d = 40 + rng.uni() * spread * sr;                          // start this far behind the newest sample
        if (back) d += 0; else d = std::max(d, (float)(inc - 1) * len + 40); if (d + (back ? travel + len : (inc < 1 ? (1 - (float)inc) * len : 0)) > room) d = std::max(40.f, std::min(d, room * 0.5f)); if (back) inc = -inc;
        double p = (double)rec[0].w - d; if (p < 0) p += L; const float pan = 0.5f + 0.5f * rng.bi() * std::min(1.f, c.width); *g = G{true, p, inc, std::sqrt(1 - pan) * 1.41421f, std::sqrt(pan) * 1.41421f, 0, (int)len, 0}; g->wait = (int)(rng.uni() * 8); }
    float sr = 48000, clock = 0, act = 0, hold = 0, lp[2] = {}; int maxG = 24, q = 1, filled = 0, frozen = 0; RvMode mode = rgCloud; Ring rec[2]; G gr[kGrains]; Network net; Rng32 rng;
};

/// Spectral reverb: the power in every frequency bin decays at its own rate and is resynthesised with fresh phases, so there are no echoes at all, only a cloud.
class SpectralEngine : public RvEngine {
public:
    void prepare(float rate) { big = rate > 60000 ? 8192 : 4096; fft.prepare(big); }
    void init(Arena& a, float rate, const RvAlgo& al, int quality) override {
        sr = rate; mode = al.mode; q = quality; N = q == 0 ? big / 4 : q == 3 ? big : big / 2; ov = q >= 2 ? 8 : 4; H = N / ov; B = N / 2 + 1;
        for (int c = 0; c < 2; c++) { in[c] = a.take((size_t)N); ola[c] = a.take((size_t)N); pw[c] = a.take((size_t)B); tmp[c] = a.take((size_t)B); phase[c] = a.take((size_t)B); x[c] = a.take((size_t)N); } re = a.take((size_t)N); im = a.take((size_t)N); win = a.take((size_t)N);
        for (int i = 0; i < N; i++) win[i] = 0.5f - 0.5f * std::cos(6.2831853f * (float)i / (float)N); wp = 0; cnt = 0; rng.s = 4242; onset = 0; ph = 0; guard_.reset(); cap = 0; capL = 0; }
    void process(const RvControls& c, const float* inL, const float* inR, float* oL, float* oR, int n) override {
        float pk = 0; for (int i = 0; i < n; i++) { in[0][wp] = inL[i]; in[1][wp] = inR[i]; oL[i] = ola[0][wp]; oR[i] = ola[1][wp]; ola[0][wp] = ola[1][wp] = 0; pk = std::max({pk, std::fabs(oL[i]), std::fabs(oR[i])}); if (++wp >= N) wp = 0; if (++cnt >= H) { cnt = 0; frame(c); } } guard_.next(pk, 1.6f, n, sr); }
    float guard() const override { return guard_.g; }
private:
    void frame(const RvControls& c) {
        for (int i = 0; i < N; i++) { int p = wp + i; if (p >= N) p -= N; re[i] = in[0][p] * win[i]; im[i] = in[1][p] * win[i]; } fft.run(re, im, N, false);      // both channels in one transform
        const float hz = sr / (float)N, hop = (float)H / sr; float eIn = 0; const float nIn = 1 / (float)N;
        for (int k = 0; k < B; k++) { const int m = k ? N - k : 0; const float ar = 0.5f * (re[k] + re[m]), ai = 0.5f * (im[k] - im[m]), br = 0.5f * (im[k] + im[m]), bi = 0.5f * (re[m] - re[k]); tmp[0][k] = (ar * ar + ai * ai) * nIn; tmp[1][k] = (br * br + bi * bi) * nIn; eIn += tmp[0][k] + tmp[1][k]; }
        const float dMid = std::pow(10.f, -6 * hop / c.decay), dHold = c.freeze ? 1.f : 0.f; float inGain = std::pow(std::max(1 - dMid, 1e-4f), 0.84f) * 1.2f; bool capture = false;
        if (mode == rsFreeze && !c.freeze) { onset += 0.3f * (eIn - onset); if (eIn > 1e-6f && eIn > 2.2f * capL) { cap = 8 * ov / 4; capL = eIn; } capL = std::max(eIn * 0.5f, capL * std::pow(10.f, -0.4f * hop)); if (cap > 0) { cap--; capture = true; } }      // each new attack replaces the held spectrum
        ph += (0.03f + c.modRate * 0.35f) * hop; ph -= std::floor(ph); const float ch = std::exp2(c.pitch / 12.f), aGain = guard_.g * guard_.g;
        for (int s = 0; s < 2; s++) { float* P = pw[s]; const float* X = tmp[s];
            for (int k = 0; k < B; k++) { const float f = (float)k * hz; float t = c.decay; const float lw = 1 / (1 + (f / 220) * (f / 220)), hw = (f / c.dampHz) * (f / c.dampHz) / (1 + (f / c.dampHz) * (f / c.dampHz)); t *= (1 + (c.low - 1) * lw) * (1 + (c.high - 1) * hw) / (1 + 2.5f * c.damping * hw); float d = std::exp(-13.8155f * hop / std::max(t, 0.02f));
                if (mode == rsFreeze) { if (capture) P[k] = P[k] * 0.72f + X[k] * 0.28f * 1.4f; else P[k] *= c.freeze ? 1 : std::exp(-13.8155f * hop / (t * 6)); }
                else if (c.freeze) { /* held exactly */ } else P[k] = P[k] * d * aGain + X[k] * inGain; }
            if (dHold < 1) {
                const float w = mode == rsSmear ? 0.06f + 0.3f * c.diffusion * c.size : 0.012f * c.diffusion * c.size;      // blur width as a fraction of frequency
                const float mixB = mode == rsSmear ? std::min(1.f, 6 * hop) : std::min(1.f, 1.5f * hop); double run = 0; int lo = 0, hi = -1; for (int k = 0; k < B; k++) { const int a = (int)((float)k * (1 - w)), b = std::min(B - 1, (int)std::ceil((float)k * (1 + w)) + (mode == rsSmear ? 1 : 0)); while (hi < b) run += P[++hi]; while (lo < a) run -= P[lo++]; tmp2(s, k) = (float)std::max(0.0, run) / (float)(b - a + 1); }
                float e0 = 1e-20f, e1 = 1e-20f; for (int k = 0; k < B; k++) { e0 += P[k]; e1 += x[s][k]; } const float fix = e0 / e1; for (int k = 0; k < B; k++) P[k] += (x[s][k] * fix - P[k]) * mixB;
                const float sh = mode == rsHarmonic ? c.shimmer : mode == rsFeedback ? c.feedback : 0; if (sh > 0) {   // energy climbs (or falls) by the chosen interval on every pass
                    const float rate = std::min(0.5f, sh * hop * (mode == rsHarmonic ? 2.2f : 6.f)); std::fill(x[s], x[s] + B, 0.f); for (int k = 1; k < B; k++) { const float e = P[k] * rate; P[k] -= e * (mode == rsHarmonic ? 0.6f : 1.f); auto put = [&](float t, float g) { const int j = (int)t; if (j + 1 < B && j > 0) { const float fr = t - (float)j; x[s][j] += e * g * (1 - fr); x[s][j + 1] += e * g * fr; } }; if (mode == rsHarmonic) { put((float)k * ch, 0.6f); put((float)k * ch * 1.5f, 0.25f); } else put((float)k * ch, 1.f); } for (int k = 0; k < B; k++) P[k] += x[s][k]; } }
        }
        const float md = mode == rsModulate ? 0.95f * c.modDepth : 0.35f * c.modDepth, coh = 1 - c.density; const float adv = 6.2831853f * (float)H / (float)N; std::fill(re, re + N, 0.f); std::fill(im, im + N, 0.f);
        for (int k = 1; k < B - 1; k++) { const float lf = std::log2(1 + (float)k * hz / 60); float mL = std::sqrt(pw[0][k]), mR = std::sqrt(pw[1][k]);
            if (md > 0.001f) { const float w = 6.2831853f * (ph * (mode == rsModulate ? 3 : 1) + lf * 0.9f); mL *= 1 + md * std::sin(w); mR *= 1 + md * std::sin(w + 1.9f); }
            // Density sets how freely the phases wander: low is glassy and tonal, high is a smooth cloud
            const float j = 3.14159f * (1 - 0.85f * coh); phase[0][k] += adv * (float)k + j * rng.bi(); phase[1][k] += adv * (float)k + j * rng.bi(); phase[0][k] -= 6.2831853f * std::floor(phase[0][k] * 0.15915494f); phase[1][k] -= 6.2831853f * std::floor(phase[1][k] * 0.15915494f);
            const float a = mL * std::cos(phase[0][k]), b = mL * std::sin(phase[0][k]), u = mR * std::cos(phase[1][k]), v = mR * std::sin(phase[1][k]); re[k] = a - v; im[k] = b + u; re[N - k] = a + v; im[N - k] = u - b; }
        fft.run(re, im, N, true); const float g = 1 / std::sqrt((float)N) / std::sqrt((float)ov * 0.375f) * 1.63f; for (int i = 0; i < N; i++) { int p = wp + i; if (p >= N) p -= N; ola[0][p] += re[i] * win[i] * g; ola[1][p] += im[i] * win[i] * g; }
    }
    float& tmp2(int s, int k) { return x[s][k]; }
    float sr = 48000, *in[2], *ola[2], *pw[2], *tmp[2], *phase[2], *x[2], *re, *im, *win, onset = 0, ph = 0, capL = 0; int big = 4096, N = 2048, ov = 4, H = 512, B = 1025, wp = 0, cnt = 0, q = 1, cap = 0; RvMode mode = rsDiffuse; Fft fft; Rng32 rng; LoopGuard guard_;
};

/// The shipping Vektur Interstellar engine (Core/Interstellar, unmodified), wet only, driven from this module's controls.
class InterstellarReverb : public RvEngine {
public:
    void prepare(double sr) { e.prepare(sr, 0x5EED1u); }
    void init(Arena&, float, const RvAlgo&, int q) override { vi::Params p; p.quality = std::min(q, 2); e.setParams(p); e.reset(); quality = p.quality; }
    void process(const RvControls& c, const float* l, const float* r, float* oL, float* oR, int n) override {
        vi::Params p; p.quality = quality; p.mix = 1; p.level = 0; p.predelay = 0; p.space = 0.85; p.size = clampd((c.size - 0.25) / 1.75, 0, 1); p.decay = std::sqrt(clampd((c.decay - 0.5) / 30, 0, 1)); p.damp = c.damping; p.revMod = c.modDepth; p.evolve = clampd(c.modRate / 2, 0, 1); p.drift = c.modDepth;
        p.bloom = c.diffusion; p.density = c.density; p.shimmer = c.shimmer; p.width = 1; p.revFreeze = c.freeze; p.freeze = c.freeze; p.band[0] = 6 * std::log2(c.low); p.band[5] = 6 * std::log2(std::max(0.1f, c.high) / 0.6f); p.band[4] = clampd(3 * std::log2(c.dampHz / 5000), -12, 6); const double st = std::round(std::fabs(c.pitch)); if (st >= 1) (c.pitch > 0 ? p.pitchUp : p.pitchDown) = st;
        e.setParams(p); e.process(l, r, oL, oR, n); }
private: vi::InterstellarEngine e; int quality = 1;
};
} // namespace vm
