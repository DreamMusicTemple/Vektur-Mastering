// Building blocks of the reverb engine. Single-precision audio, processed in blocks of at most kSlice frames.
#pragma once
#include "Common.hpp"
#include <cstring>
namespace vm {
/// One memory block shared by all reverb algorithms. Only one algorithm runs at a time, so forty of them cost no more memory than the largest.
struct Arena {
    std::vector<float> mem; size_t used = 0, high = 0; bool overflow = false;
    void prepare(size_t n) { mem.assign(n, 0.f); used = high = 0; }
    void begin() { used = 0; overflow = false; }
    float* take(size_t n) { if (used + n > mem.size()) { overflow = true; return mem.data(); } float* p = mem.data() + used; used += n; high = std::max(high, used); return p; }
};
struct Rng32 { uint32_t s = 0x1234567; uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; } float uni() { return (float)(next() >> 8) * (1.f / 16777216.f); } float bi() { return uni() * 2 - 1; } };

/// Circular delay. Fractional reads use Lagrange interpolation, whose gain never exceeds one, so it is safe inside feedback loops.
struct Ring {
    float* b = nullptr; int len = 1, w = 0;
    void init(Arena& a, int n) { len = std::max(n, 80); b = a.take((size_t)len); w = 0; if (a.overflow) len = 80; }
    void push(float x) { b[w] = x; if (++w >= len) w = 0; }
    void write(const float* x, int n) { const int k = std::min(n, len - w); std::memcpy(b + w, x, sizeof(float) * (size_t)k); if (n > k) std::memcpy(b, x + k, sizeof(float) * (size_t)(n - k)); w += n; if (w >= len) w -= len; }
    float at(int d) const { int r = w - d; if (r < 0) r += len; return b[r]; }        // d = 1 is the newest sample
    float cubic(float d) const {
        const int i = (int)d; const float f = d - (float)i; const float y0 = at(i - 1), y1 = at(i), y2 = at(i + 1), y3 = at(i + 2);
        const float a = f + 1, c = f - 1, e = f - 2;
        return -f * c * e * (1 / 6.f) * y0 + a * c * e * 0.5f * y1 - a * f * e * 0.5f * y2 + a * f * c * (1 / 6.f) * y3; }
    float sixth(float d) const {   // six-point Lagrange, for MAXIMUM
        const int i = (int)d; const float f = d - (float)i, x = f; const float m2 = x + 2, m1 = x + 1, p1 = x - 1, p2 = x - 2, p3 = x - 3;
        return -m1 * x * p1 * p2 * p3 / 120.f * at(i - 2) + m2 * x * p1 * p2 * p3 / 24.f * at(i - 1) - m2 * m1 * p1 * p2 * p3 / 12.f * at(i) + m2 * m1 * x * p2 * p3 / 12.f * at(i + 1) - m2 * m1 * x * p1 * p3 / 24.f * at(i + 2) + m2 * m1 * x * p1 * p2 / 120.f * at(i + 3); }
    float linear(float d) const { const int i = (int)d; const float f = d - (float)i, y = at(i); return y + (at(i + 1) - y) * f; }
    /// Reads n consecutive outputs before those n inputs are written. Delay glides from d0 to d1. Needs d >= n + 3.
    void read(float* o, int n, float d0, float d1, int interp) const {
        if (d0 == d1 && d0 == std::floor(d0)) { int r = w - (int)d0; if (r < 0) r += len; const int k = std::min(n, len - r); std::memcpy(o, b + r, sizeof(float) * (size_t)k); if (n > k) std::memcpy(o + k, b, sizeof(float) * (size_t)(n - k)); return; }
        const float st = (d1 - d0) / (float)n;
        for (int i = 0; i < n; i++) { const float d = d0 + st * (float)(i + 1) - (float)i; o[i] = interp == 0 ? linear(d) : interp == 1 ? cubic(d) : sixth(d); }
    }
};
/// Schroeder all-pass on a ring; block version needs delay >= n.
struct Diffuser { Ring r; int d = 1;
    void init(Arena& a, int delay) { d = std::max(delay, kSlice + 1); r.init(a, d + 2); }
    void process(float* x, int n, float g) { float t[kSlice], v[kSlice]; r.read(t, n, (float)d, (float)d, 0); for (int i = 0; i < n; i++) { v[i] = x[i] + g * t[i]; x[i] = t[i] - g * v[i]; } r.write(v, n); } };

/// Decay in three bands plus air damping: first-order shelves, unconditionally stable for the multiplier range used here.
struct LoopFilter { float lo = 0, hi = 0, air = 0;
    void process(float* x, int n, float g, float rl, float rh, float cl, float ch, float ca) { for (int i = 0; i < n; i++) { float v = x[i] * g; lo += cl * (v - lo); v += (rl - 1) * lo; hi += ch * (v - hi); v = hi + rh * (v - hi); air += ca * (v - air); x[i] = air; } } };
struct DecayGains { float g, rl, rh;
    void set(double seconds, double t60, double low, double high) { const double e = -3 * seconds; g = (float)std::pow(10, e / t60); rl = (float)(std::pow(10, e / (t60 * low)) / g); rh = (float)(std::pow(10, e / (t60 * high)) / g); } };

/// Keeps a feedback network from building up: when its level passes the threshold the loop gain is eased down.
struct LoopGuard { float env = 0, g = 1, worst = 1; void reset() { env = 0; g = worst = 1; }
    float next(float peak, float thr, int n, float sr) { const float dec = std::exp(-(float)n / (0.25f * sr)); env = std::max(peak, env * dec); const float t = env > thr ? thr / env : 1.f; g += (t - g) * (t < g ? 0.35f : 0.02f); worst = g; return g; } };

/// Overlapping-grain pitch shifter for reverberant signals: forwards or reversed, any ratio, with an anti-alias filter for upward shifts.
struct GrainShifter {
    Ring r; int heads = 2; float win = 4000, sr = 48000; struct H { float p = 0, ratio = 1, jit = 0; } h[4]; SvfCoef aa; SvfState s1, s2, s3; SvfCoef ab, ac; bool reverse = false; float cur = 0; Rng32 rng; int interp = 1;
    void init(Arena& a, float rate, float ms, int n, bool rev, int ip) { sr = rate; heads = n; win = ms * 0.001f * sr; reverse = rev; interp = ip; r.init(a, (int)(win * (rev ? 5.2f : 3.2f)) + 64); for (int k = 0; k < heads; k++) { h[k] = {}; h[k].p = (float)k / (float)heads; } cur = 0; s1.reset(); s2.reset(); s3.reset(); }
    void process(const float* x, float* o, int n, float semis) {
        const float ratio = std::exp2(clampd(semis, -24, 24) / 12.0); if (cur != ratio) { const double fc = std::min(0.45, 0.38 / std::max(1.0, (double)ratio)) * sr; aa.lowpass(fc, 0.5176, sr); ab.lowpass(fc, 0.7071, sr); ac.lowpass(fc, 1.9319, sr); if (cur == 0) for (auto& k : h) k.ratio = ratio; cur = ratio; }
        const float norm = 1 / std::sqrt((float)heads * 0.375f);      // the grains are uncorrelated, so their powers add
        for (int i = 0; i < n; i++) {
            r.push((float)s3.tick(ac, s2.tick(ab, s1.tick(aa, x[i])))); float y = 0;
            for (int k = 0; k < heads; k++) { H& q = h[k]; q.p += 1 / win; if (q.p >= 1) { q.p -= 1; q.ratio = cur; q.jit = rng.uni() * 0.12f * win; }
                float d; if (reverse) d = 4 + (1 + q.ratio) * win * q.p; else { const float sp = std::fabs(1 - q.ratio) * win; d = 4 + q.jit + (q.ratio > 1 ? sp * (1 - q.p) : sp * q.p); }
                d = std::min(d, (float)r.len - 6); const float w = 0.5f - 0.5f * std::cos(6.2831853f * q.p); y += w * (interp == 2 ? r.sixth(d) : r.cubic(d)); }
            o[i] = y * norm; }
    }
};
/// Single-sideband frequency shifter: every partial moves by the same number of hertz.
struct FreqShifter { double z[8][2][2] = {}, dl = 0, ph = 0; void reset() { *this = FreqShifter{}; }
    float tick(float in, double hz, double sr) {
        static constexpr double c[8] = {0.6923878, 0.9360654322959, 0.9882295226860, 0.9987488452737, 0.4021921162426, 0.8561710882420, 0.9722909545651, 0.9952884791278};
        double v[2]; for (int p = 0; p < 2; p++) { double x = in; for (int k = 0; k < 4; k++) { auto& s = z[p * 4 + k]; const double a = c[p * 4 + k] * c[p * 4 + k], y = a * (x + s[1][1]) - s[0][1]; s[0][1] = s[0][0]; s[0][0] = x; s[1][1] = s[1][0]; s[1][0] = y; x = y; } v[p] = x; }
        const double re = dl; dl = v[0]; ph += hz / sr; ph -= std::floor(ph); const double a = 2 * kPi * ph; return (float)(re * std::cos(a) + v[1] * std::sin(a)); } };

/// In-place radix-2 complex FFT with tables built off the audio thread.
struct Fft { int n = 0; std::vector<float> c, s; std::vector<int> rev;
    void prepare(int size) { n = size; c.resize(n / 2); s.resize(n / 2); rev.resize(n); int bits = 0; while ((1 << bits) < n) bits++; for (int i = 0; i < n / 2; i++) { c[i] = (float)std::cos(2 * kPi * i / n); s[i] = (float)-std::sin(2 * kPi * i / n); } for (int i = 0; i < n; i++) { int r = 0; for (int b = 0; b < bits; b++) if (i >> b & 1) r |= 1 << (bits - 1 - b); rev[i] = r; } }
    void run(float* re, float* im, int size, bool inv) const { const int m = n / size; int sh = 0; while ((m >> sh) > 1) sh++;
        for (int i = 0; i < size; i++) { const int j = rev[i] >> sh; if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); } }
        for (int len = 2; len <= size; len <<= 1) { const int h = len / 2, st = n / len; for (int i = 0; i < size; i += len) for (int k = 0; k < h; k++) { const float wr = c[k * st], wi = inv ? -s[k * st] : s[k * st]; const int a = i + k, b = a + h; const float xr = re[b] * wr - im[b] * wi, xi = re[b] * wi + im[b] * wr; re[b] = re[a] - xr; im[b] = im[a] - xi; re[a] += xr; im[a] += xi; } } } };
} // namespace vm
