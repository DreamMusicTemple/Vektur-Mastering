// HEAT (three original saturation characters), CLIP (soft to hard) and SMASH (aggressive parallel drum/bus processor).
#pragma once
#include "Dynamics.hpp"
namespace vm {
class Heat : public Module {
public:
    enum { Model, Drive, Tone, Balance, Warmth, Output, Mix };   // Model: 0 tape-inspired, 1 valve-inspired, 2 transistor-inspired
    void prepare(double s) override { sr = s; dcA = std::exp(-2 * kPi * 4 / sr); for (auto* x : {&dr, &bal, &out, &mx, &tn, &wm, &cmp}) x->prepare(sr, 0.03); for (auto& d : dry) d.prepare(Oversampler::latency(kUltra)); reset(); }
    void reset() override { for (int c = 0; c < 2; c++) { os[c].reset(); dry[c].reset(); pre[c].reset(); post[c].reset(); low[c].reset(); lowp[c].reset(); tilt[c].reset(); dcx[c] = dcy[c] = 0; }
        for (auto* x : {&dr, &bal, &out, &mx, &tn, &wm, &cmp}) x->reset(); fade = 1; pend = -1; first = true; }
    int latency(int q) const override { return Oversampler::latency(q); }
    /// A saturation curve with unity slope at zero. Bias 0..1 adds even harmonics.
    struct Curve { int model = 0; double o = 0, k = 0, s = 1;
        Curve() = default;
        Curve(int m, double b) : model(m), o(0.45 * b) { const double q = o * o; if (m == 0) { k = std::tanh(o); s = 1 / (1 - k * k); } else if (m == 1) { k = o / std::sqrt(1 + q); s = (1 + q) * std::sqrt(1 + q); } else { const double r = std::sqrt(std::sqrt(1 + q * q)); k = o / r; s = (1 + q * q) * r; } }
        double operator()(double x) const { const double v = x + o, a = v * v; return model == 0 ? (std::tanh(v) - k) * s      // tape-inspired
            : model == 1 ? (v / std::sqrt(1 + a) - k) * s                                                                  // valve-inspired: softer knee, long approach
            : (v / std::sqrt(std::sqrt(1 + a * a)) - k) * s; } };                                                          // transistor-inspired: linear longer, then hard
    static double shape(int model, double x, double b) { return Curve(model, b)(x); }
    void update(const double* p, int quality) override {
        q = quality; for (auto& d : dry) d.setDelay(latency(q));
        const int m = (int)p[Model]; if (first) { model = m; first = false; } else if (m != model) pend = m;
        const double g = dbToLin(p[Drive]); dr.set(g); bal.set(p[Balance]); out.set(dbToLin(p[Output])); mx.set(p[Mix]);
        // level compensation: matches the RMS of a -18 dBFS sine through the shaper, so Drive changes colour more than loudness
        double e = 0, mean = 0; for (int i = 0; i < 16; i++) { const double y = shape(model, 0.1259 * 1.41421 * g * std::sin(2 * kPi * (i + 0.5) / 16), p[Balance]); e += y * y; mean += y; }
        cmp.set(0.1259 / std::sqrt(std::max(1e-9, e / 16 - mean * mean / 256)));
        tn.set(p[Tone]); wm.set(p[Warmth] * 6);
        const double tv = tn.skip(kSlice), wv = wm.skip(kSlice);
        cPre.highshelf(4000, 0.6, model == 0 ? 5 : 0, sr); cPost.highshelf(4000, 0.6, model == 0 ? -5 : 0, sr);   // tape: highs saturate first
        cLow.lowshelf(180, 0.6, wv, sr); cLowP.lowshelf(180, 0.6, -0.5 * wv, sr); cTilt.highshelf(1500, 0.5, tv, sr);
    }
    void process(double* L, double* R, int n) override {
        double* ch[2] = {L, R}; const double fs = 1 / (0.008 * sr);
        for (int i = 0; i < n; i++) {
            const double g = dr.next(), b = bal.next(), o = out.next() * cmp.next(), m = mx.next();
            if (pend >= 0) { fade -= fs; if (fade <= 0) { fade = 0; model = pend; pend = -1; } } else if (fade < 1) fade = std::min(1.0, fade + fs);
            if (b != lastB || model != cv.model) { cv = Curve(model, b); lastB = b; }
            for (int c = 0; c < 2; c++) {
                const double d = dry[c].tick(ch[c][i]);
                double x = low[c].tick(cLow, pre[c].tick(cPre, ch[c][i])) * g;
                x = os[c].process(x, q, cv);
                const double h = x - dcx[c] + dcA * dcy[c]; dcx[c] = x; dcy[c] = h;
                x = tilt[c].tick(cTilt, lowp[c].tick(cLowP, post[c].tick(cPost, h))) * o;
                ch[c][i] = d + (x - d) * m * fade;
            }
        }
    }
private:
    double sr = 48000, dcA = 0, dcx[2] = {}, dcy[2] = {}, fade = 1; int model = 0, pend = -1, q = 1; bool first = true; Curve cv; double lastB = -1;
    Oversampler os[2]; FixedDelay dry[2]; SvfCoef cPre, cPost, cLow, cLowP, cTilt; SvfState pre[2], post[2], low[2], lowp[2], tilt[2]; Smooth dr, bal, out, mx, tn, wm, cmp;
};

/// Clip curve with ceiling 1. h = 0 bends from half level, h = 1 is a hard corner.
inline double clipCurve(double x, double h) {
    const double k = 0.5 + 0.5 * h, a = std::fabs(x);
    if (a <= k) return x;
    if (k > 0.999) return x < 0 ? -1.0 : 1.0;
    const double y = k + (1 - k) * std::tanh((a - k) / (1 - k));
    return x < 0 ? -y : y;
}
class Clipper : public Module {
public:
    enum { Drive, Thresh, Hardness, Even, Output, Mix };
    void prepare(double s) override { sr = s; dcA = std::exp(-2 * kPi * 4 / sr); for (auto* x : {&dr, &th, &hd, &ev, &out, &mx}) x->prepare(sr); for (auto& d : dry) d.prepare(Oversampler::latency(kUltra)); reset(); }
    void reset() override { for (int c = 0; c < 2; c++) { os[c].reset(); dry[c].reset(); dcx[c] = dcy[c] = 0; } for (auto* x : {&dr, &th, &hd, &ev, &out, &mx}) x->reset(); shown = 0; }
    int latency(int q) const override { return Oversampler::latency(q); }
    void update(const double* p, int quality) override { q = quality; for (auto& d : dry) d.setDelay(latency(q));
        dr.set(dbToLin(p[Drive])); th.set(dbToLin(p[Thresh])); hd.set(p[Hardness]); ev.set(p[Even] * 0.3); out.set(dbToLin(p[Output])); mx.set(p[Mix]); }
    void process(double* L, double* R, int n) override {
        double* ch[2] = {L, R}; double worst = 0;
        for (int i = 0; i < n; i++) {
            const double g = dr.next(), t = th.next(), h = hd.next(), e = ev.next(), o = out.next(), m = mx.next();
            for (int c = 0; c < 2; c++) {
                const double d = dry[c].tick(ch[c][i]), x = ch[c][i] * g / t; worst = std::max(worst, std::fabs(x));
                double y = os[c].process(x, q, [&](double v) { return clipCurve(v + (e > 0 ? e * v * v / (1 + v * v) : 0), h); }) * t;
                const double z = y - dcx[c] + dcA * dcy[c]; dcx[c] = y; dcy[c] = z; if (e > 0) y = z;
                ch[c][i] = d + (y * o - d) * m;
            }
        }
        shown = std::max(0.0, linToDb(worst));
    }
    double gainReductionDb() const override { return shown; }    // dB shaved off the highest peak
private:
    double sr = 48000, dcA = 0, dcx[2] = {}, dcy[2] = {}, shown = 0; int q = 1; Oversampler os[2]; FixedDelay dry[2]; Smooth dr, th, hd, ev, out, mx;
};

/// Transient lift -> fast, deep compression with automatic make-up -> clip, blended in parallel. One Amount macro.
class Smash : public Module {
public:
    enum { Amount, Punch, Speed, Grit, Output, Mix };
    void prepare(double s) override { sr = s; tc.prepare(sr); for (auto* x : {&am, &pu, &gt, &out, &mx}) x->prepare(sr); for (auto& d : dry) d.prepare(Oversampler::latency(kUltra)); reset(); }
    void reset() override { tc.reset(); gr = 0; for (int c = 0; c < 2; c++) { os[c].reset(); dry[c].reset(); hp[c].reset(); } for (auto* x : {&am, &pu, &gt, &out, &mx}) x->reset(); shown = 0; }
    int latency(int q) const override { return Oversampler::latency(q); }
    void update(const double* p, int quality) override { q = quality; for (auto& d : dry) d.setDelay(latency(q)); am.set(p[Amount]); pu.set(p[Punch]); gt.set(p[Grit]); out.set(dbToLin(p[Output])); mx.set(p[Mix]);
        att = onePole(0.004 - 0.0035 * p[Speed], sr); rel = onePole(0.25 - 0.21 * p[Speed], sr); hc.highpass(70, 0.7, sr); }
    void process(double* L, double* R, int n) override {
        double pk = 0;
        for (int i = 0; i < n; i++) {
            const double a = am.next(), p = pu.next(), g = gt.next(), o = out.next(), m = mx.next();
            const double d0 = dry[0].tick(L[i]), d1 = dry[1].tick(R[i]), t = tc.gain(std::max(std::fabs(L[i]), std::fabs(R[i])), p, 0);
            const double s = std::max(std::fabs(hp[0].tick(hc, L[i])), std::fabs(hp[1].tick(hc, R[i])));   // kick fundamentals do not pump the detector
            const double thr = -12 - 24 * a, tg = kneeReduction(linToDb(s), thr, 0.9, 8);
            gr += (tg - gr) * (tg > gr ? att : rel); pk = std::max(pk, gr);
            const double k = dbToLin(-gr + 0.45 * 24 * a) * t, drive = 1 + 3 * g, nr = 1 / std::sqrt(drive), hard = 0.2 + 0.6 * g;
            auto f = [&](double v) { return clipCurve(v * drive, hard) * nr; };
            const double y0 = os[0].process(L[i] * k, q, f) * o, y1 = os[1].process(R[i] * k, q, f) * o;
            L[i] = d0 + (y0 - d0) * m; R[i] = d1 + (y1 - d1) * m;
        }
        shown = pk;
    }
    double gainReductionDb() const override { return shown; }
private:
    double sr = 48000, gr = 0, att = 0, rel = 0, shown = 0; int q = 1; TransientCore tc; Oversampler os[2]; FixedDelay dry[2]; SvfCoef hc; SvfState hp[2]; Smooth am, pu, gt, out, mx;
};
} // namespace vm
