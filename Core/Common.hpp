// Vektur Mastering - shared DSP building blocks. Platform-independent C++20; no Apple headers.
// Real-time rule for the whole Core: prepare() allocates, process() never allocates, locks or does I/O.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>
#if defined(__x86_64__) || defined(__i386__)
#include <xmmintrin.h>
#endif

namespace vm {
constexpr double kPi = 3.14159265358979323846;
constexpr int kSlice = 32;                       // control-rate step and largest block a module sees
enum Quality { kEco = 0, kStudio = 1, kUltra = 2 };   // 1x / 2x / 4x oversampling of the nonlinear stages

inline double clampd(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline double dbToLin(double db) { return std::exp(db * 0.11512925464970229); }
inline double linToDb(double x) { return 8.685889638065035 * std::log(std::max(x, 1e-10)); }
inline double onePole(double seconds, double sr) { return 1.0 - std::exp(-1.0 / std::max(1e-9, seconds * sr)); }

/// Flush-to-zero for the duration of a render call; restores the caller's mode.
struct FlushDenormals {
#if defined(__aarch64__)
    uint64_t saved;
    FlushDenormals() { uint64_t f; __asm__ __volatile__("mrs %0, fpcr" : "=r"(f)); saved = f; f |= 1ull << 24; __asm__ __volatile__("msr fpcr, %0" : : "r"(f)); }
    ~FlushDenormals() { __asm__ __volatile__("msr fpcr, %0" : : "r"(saved)); }
#elif defined(__x86_64__) || defined(__i386__)
    unsigned saved;
    FlushDenormals() { saved = _mm_getcsr(); _mm_setcsr(saved | 0x8040); }
    ~FlushDenormals() { _mm_setcsr(saved); }
#endif
    FlushDenormals(const FlushDenormals&) = delete;
};

/// Per-sample one-pole parameter smoother. Snaps on the first target after reset().
struct Smooth {
    double y = 0, t = 0, a = 1; bool fresh = true;
    void prepare(double sr, double seconds = 0.015) { a = onePole(seconds, sr); fresh = true; }
    void reset() { fresh = true; }
    void set(double v) { t = v; if (fresh) { y = v; fresh = false; } }
    double next() { y += (t - y) * a; if (std::fabs(t - y) < 1e-9) y = t; return y; }
    double skip(int n) { for (int i = 0; i < n; i++) next(); return y; }
};

/// Trapezoidal state-variable filter: stays stable and click-free when its frequency or gain moves.
struct SvfCoef {
    double a1 = 1, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0;
    void base(double g, double k) { a1 = 1 / (1 + g * (g + k)); a2 = g * a1; a3 = g * a2; }
    static double warp(double f, double sr) { return std::tan(kPi * clampd(f, 5, sr * 0.49) / sr); }
    void lowpass(double f, double q, double sr)  { base(warp(f, sr), 1 / q); m0 = 0; m1 = 0; m2 = 1; }
    void highpass(double f, double q, double sr) { const double k = 1 / q; base(warp(f, sr), k); m0 = 1; m1 = -k; m2 = -1; }
    void bandpass(double f, double q, double sr) { const double k = 1 / q; base(warp(f, sr), k); m0 = 0; m1 = k; m2 = 0; }
    void notch(double f, double q, double sr)    { const double k = 1 / q; base(warp(f, sr), k); m0 = 1; m1 = -k; m2 = 0; }
    void allpass(double f, double q, double sr)  { const double k = 1 / q; base(warp(f, sr), k); m0 = 1; m1 = -2 * k; m2 = 0; }
    void bell(double f, double q, double db, double sr) {
        const double A = std::pow(10.0, db / 40), k = 1 / (q * A); base(warp(f, sr), k); m0 = 1; m1 = k * (A * A - 1); m2 = 0; }
    void lowshelf(double f, double q, double db, double sr) {
        const double A = std::pow(10.0, db / 40), k = 1 / q; base(warp(f, sr) / std::sqrt(A), k); m0 = 1; m1 = k * (A - 1); m2 = A * A - 1; }
    void highshelf(double f, double q, double db, double sr) {
        const double A = std::pow(10.0, db / 40), k = 1 / q; base(warp(f, sr) * std::sqrt(A), k); m0 = A * A; m1 = k * (1 - A) * A; m2 = 1 - A * A; }
};
struct SvfState {
    double s1 = 0, s2 = 0;
    void reset() { s1 = s2 = 0; }
    double tick(const SvfCoef& c, double x) {
        const double v3 = x - s2, v1 = c.a1 * s1 + c.a2 * v3, v2 = s2 + c.a2 * s1 + c.a3 * v3;
        s1 = 2 * v1 - s1; s2 = 2 * v2 - s2;
        return c.m0 * x + c.m1 * v1 + c.m2 * v2;
    }
};

/// Integer delay with fixed storage.
struct FixedDelay {
    std::vector<double> b; int p = 0, d = 0;
    void prepare(int maxDelay) { b.assign((size_t)maxDelay + 1, 0.0); p = 0; d = 0; }
    void setDelay(int n) { d = std::min(n, (int)b.size() - 1); }
    void reset() { std::fill(b.begin(), b.end(), 0.0); }
    double tick(double x) { b[p] = x; int r = p - d; if (r < 0) r += (int)b.size(); if (++p >= (int)b.size()) p = 0; return b[r]; }
};

/// Dot product the compiler may vectorise (only here: the rest of the Core keeps strict floating point).
template <class T> inline T dot(const T* a, const T* b, int n) {
#if defined(__clang__)
#pragma clang fp reassociate(on)
#endif
    T s = 0; for (int k = 0; k < n; k++) s += a[k] * b[k];
    return s;
}

inline double besselI0(double x) { double s = 1, t = 1; for (int k = 1; k < 40; k++) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; }

/// Two-times halfband resampler, linear phase, 4K-1 taps (Kaiser). Single precision: its rounding noise is about -140 dB, far below the stop band, at half the cost. Up then down delays by exactly 2K-1 base samples.
template <int K> struct Halfband {
    static constexpr int M = 2 * K;
    static const std::array<float, M>& taps() {
        static const std::array<float, M> h = [] {
            std::array<double, M> t{}; const double beta = 8.0, c = 2 * K - 1; double sum = 0;
            for (int k = 0; k < M; k++) { const double x = 2 * k - c, r = x / (c + 1);
                t[k] = std::sin(kPi * x / 2) / (kPi * x) * besselI0(beta * std::sqrt(1 - r * r)) / besselI0(beta); sum += t[k]; }
            std::array<float, M> f{}; for (int k = 0; k < M; k++) f[k] = (float)(t[k] * 0.5 / sum);
            return f; }();
        return h;
    }
    const float* h = taps().data();
    float u[2 * M] = {}, e[2 * M] = {}, o[K] = {}; int pu = 0, pe = 0, po = 0;
    void reset() { std::fill(u, u + 2 * M, 0.f); std::fill(e, e + 2 * M, 0.f); std::fill(o, o + K, 0.f); }
    static double fir(const float* h, const float* z) { return dot(h, z, M); }
    void up(double x, double& y0, double& y1) {
        pu = pu ? pu - 1 : M - 1; u[pu] = u[pu + M] = (float)x;
        y0 = 2 * fir(h, u + pu); y1 = u[pu + K - 1];
    }
    double down(double x0, double x1) {
        pe = pe ? pe - 1 : M - 1; e[pe] = e[pe + M] = (float)x0;
        const double od = o[po]; o[po] = (float)x1; po = po + 1 == K ? 0 : po + 1;
        return fir(h, e + pe) + 0.5 * od;
    }
};

/// Runs a memoryless shaper at 1x, 2x or 4x. Linear phase, whole-sample latency.
struct Oversampler {
    static constexpr int K1 = 24, K2 = 8;
    Halfband<K1> a; Halfband<K2> b; double hold = 0;
    static int latency(int q) { return q == kEco ? 0 : q == kStudio ? 2 * K1 - 1 : 2 * K1 - 1 + K2; }
    void reset() { a.reset(); b.reset(); hold = 0; }
    template <class F> double process(double x, int q, F&& f) {
        if (q == kEco) return f(x);
        double y0, y1; a.up(x, y0, y1);
        if (q == kStudio) { y0 = f(y0); y1 = f(y1); return a.down(y0, y1); }
        auto half = [&](double v) { double p, r; b.up(v, p, r); p = f(p); r = f(r); const double d = b.down(p, r), out = hold; hold = d; return out; };
        y0 = half(y0); y1 = half(y1);
        return a.down(y0, y1);
    }
};

/// Inter-sample peak estimate: 8x windowed-sinc interpolation. Result refers to the span that starts kDelay samples ago.
struct TruePeak {
    static constexpr int P = 8, T = 64, kDelay = T / 2;   // long filter: peaks close to Nyquist are read correctly
    using Table = std::array<std::array<float, T>, P>;          // single precision is ample for a detector and twice as fast
    static const Table& table() {
        static const auto t = [] { std::array<std::array<double, T>, P> h{};
            for (int p = 0; p < P; p++) { double sum = 0;
                for (int k = 0; k < T; k++) { const double x = k - kDelay + (double)p / P, r = x / (T / 2 + 0.0);
                    const double w = std::fabs(r) >= 1 ? 0 : besselI0(4.5 * std::sqrt(1 - r * r)) / besselI0(4.5);
                    h[p][k] = (std::fabs(x) < 1e-12 ? 1 : std::sin(kPi * x) / (kPi * x)) * w; sum += h[p][k]; }
                for (auto& v : h[p]) v /= sum; }
            Table f{}; for (int p = 0; p < P; p++) for (int k = 0; k < T; k++) f[p][k] = (float)h[p][k];
            return f; }();
        return t;
    }
    const Table* h = &table();
    float z[2 * T] = {}; int pos = 0;
    void reset() { std::fill(z, z + 2 * T, 0.f); }
    double tick(double x) {
        pos = pos ? pos - 1 : T - 1; z[pos] = z[pos + T] = (float)x;
        const float* v = z + pos; float m = std::fabs(v[kDelay]);
        for (int p = 1; p < P; p++) m = std::max(m, std::fabs(dot((*h)[p].data(), v, T)));
        return m;
    }
};

/// One processor in the rack. Blocks are at most kSlice frames, double precision, in place.
struct Module {
    virtual ~Module() = default;
    virtual void prepare(double sr) = 0;
    virtual void reset() = 0;
    virtual void update(const double* p, int quality) = 0;      // p = this module's parameters, called once per slice
    virtual void process(double* L, double* R, int n) = 0;
    virtual int latency(int quality) const { (void)quality; return 0; }
    virtual double gainReductionDb() const { return 0; }
};
} // namespace vm
