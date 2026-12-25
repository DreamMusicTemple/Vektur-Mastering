// Stereo field, true-peak limiter, loudness meter, correlation meter.
#pragma once
#include "Common.hpp"
namespace vm {
class StereoField : public Module {
public:
    enum { Width, BassMono, Balance };                          // BassMono: Hz, 20 = off
    void prepare(double s) override { sr = s; for (auto* x : {&w, &bl, &br, &bm}) x->prepare(sr); reset(); }
    void reset() override { hp[0].reset(); hp[1].reset(); for (auto* x : {&w, &bl, &br, &bm}) x->reset(); }
    void update(const double* p, int) override { w.set(p[Width]); bl.set(p[Balance] > 0 ? 1 - p[Balance] : 1); br.set(p[Balance] < 0 ? 1 + p[Balance] : 1);
        bm.set(p[BassMono] > 21 ? 1 : 0); c.highpass(std::max(21.0, p[BassMono]), 0.707, sr); }
    void process(double* L, double* R, int n) override {
        for (int i = 0; i < n; i++) { const double m = 0.5 * (L[i] + R[i]); double s = 0.5 * (L[i] - R[i]); const double h = hp[0].tick(c, s); s += (h - s) * bm.next(); s *= w.next(); L[i] = (m + s) * bl.next(); R[i] = (m - s) * br.next(); }
    }
private:
    double sr = 48000; SvfCoef c; SvfState hp[2]; Smooth w, bl, br, bm;
};

/// Look-ahead limiter driven by inter-sample peaks. The gain curve is a sliding minimum smoothed by two box filters whose total length
/// equals the look-ahead, so the full reduction is always reached before the peak arrives: the ceiling holds by construction.
class Limiter : public Module {
public:
    enum { InputGain, Thresh, Ceiling, Release, Lookahead, Link, Output };
    static constexpr int kGuard = 3;
    void prepare(double s) override { sr = s; maxW = (int)std::ceil(0.005 * sr) + 8; size_t cap = 1; while (cap < (size_t)maxW + 64) cap <<= 1;
        for (auto& c : ch) c.prepare(maxW, cap); for (auto* x : {&ig, &og, &cl}) x->prepare(sr); reset(); }
    void reset() override { for (auto& c : ch) c.reset(); for (auto* x : {&ig, &og, &cl}) x->reset(); shown = 0; W = 0; }
    int span(int q) const { return (int)std::lround((q == kEco ? 0.0015 : 0.005) * sr); }
    int latency(int q) const override { return TruePeak::kDelay + span(q) - 1 + kGuard; }
    void update(const double* p, int q) override {
        const int full = span(q), w = std::min(full, std::max(16, (int)std::lround(p[Lookahead] * 0.001 * sr)));
        ig.set(dbToLin(p[InputGain] + p[Ceiling] - p[Thresh])); cl.set(dbToLin(p[Ceiling] - 0.15));   // 0.15 dB margin for detector error close to Nyquist
        og.set(dbToLin(std::min(0.0, p[Output]))); link = p[Link]; relS = p[Release] * 0.001;
        if (w != W || q != lq) { W = w; lq = q; for (auto& c : ch) c.configure(w, full, latency(q)); }
        avg = onePole(0.3, sr);
    }
    void process(double* L, double* R, int n) override {
        double worst = 1;
        for (int i = 0; i < n; i++) {
            const double g = ig.next(), ceil = cl.next(), o = og.next(), x0 = L[i] * g, x1 = R[i] * g;
            double r0 = need(ch[0].tp.tick(x0), ceil), r1 = need(ch[1].tp.tick(x1), ceil); const double m = std::min(r0, r1);
            r0 += (m - r0) * link; r1 += (m - r1) * link;
            const double g0 = gain(ch[0], r0), g1 = gain(ch[1], r1); worst = std::min(worst, std::min(g0, g1));
            L[i] = ch[0].audio.tick(x0) * g0 * o; R[i] = ch[1].audio.tick(x1) * g1 * o;
        }
        shown = -linToDb(worst);
    }
    double gainReductionDb() const override { return shown; }
private:
    static double need(double pk, double c) { return pk > c ? c / pk : 1.0; }
    struct Box { std::vector<int64_t> b; int64_t sum = 0; int n = 1, p = 0;           // integer running sum: no rounding drift
        void set(int len, int64_t v) { n = std::max(1, len); p = 0; std::fill(b.begin(), b.end(), v); sum = v * n; }
        int64_t tick(int64_t x) { sum += x - b[p]; b[p] = x; if (++p >= n) p = 0; return sum / n; } };
    struct Chan {
        TruePeak tp; FixedDelay audio, align; Box a, b; std::vector<double> qv; std::vector<int64_t> qi; size_t mask = 0; uint64_t head = 0, tail = 0; int64_t t = 0; int win = 1; double env = 1, mean = 0;
        void prepare(int maxW, size_t cap) { audio.prepare(maxW + 64); align.prepare(maxW + 8); a.b.assign((size_t)maxW + 8, 0); b.b.assign((size_t)maxW + 8, 0); qv.assign(cap, 1); qi.assign(cap, 0); mask = cap - 1; }
        void reset() { tp.reset(); audio.reset(); configure(a.n + b.n - 1, a.n + b.n - 1, audio.d); }
        void configure(int w, int full, int lat) { const int n1 = (w + 1) / 2, n2 = w + 1 - n1; a.set(n1, 1ll << 40); b.set(n2, 1ll << 40); win = w + 2 * kGuard; audio.setDelay(lat); align.setDelay(full - w); std::fill(align.b.begin(), align.b.end(), 1.0); head = tail = 0; env = 1; mean = 0; }
        double minimum(double v) { while (tail > head && qv[(tail - 1) & mask] >= v) tail--; qv[tail & mask] = v; qi[tail & mask] = t; tail++; while (qi[head & mask] <= t - win) head++; t++; return qv[head & mask]; }
    };
    double gain(Chan& c, double r) {
        const double m = c.minimum(c.align.tick(r));
        if (m < c.env) c.env = m;
        else {   // program-dependent release: isolated peaks recover fast, dense limiting recovers slowly (less pumping)
            const double red = 1 - c.env, burst = red > 1e-6 ? clampd((red - c.mean) / red, 0, 1) : 0, a = relA(burst);
            c.env += (m - c.env) * a;
        }
        c.mean += ((1 - c.env) - c.mean) * avg;
        return (double)c.b.tick(c.a.tick((int64_t)(c.env * 1099511627776.0))) * (1.0 / 1099511627776.0);
    }
    double relA(double burst) const { return std::min(1.0, 1.0 / (std::max(0.001, relS * (1.8 - 1.45 * burst)) * sr)); }
    double sr = 48000, link = 1, relS = 0.1, avg = 0, shown = 0; int maxW = 1, W = 0, lq = -1; Chan ch[2]; Smooth ig, og, cl;
};

/// ITU-R BS.1770 / EBU R128 loudness: momentary, short-term, gated integrated, loudness range, sample and true peak.
class LoudnessMeter {
public:
    void prepare(double s) {
        sr = s; hop = (int)std::lround(0.1 * sr);
        const double f1 = 1681.974450955533, G = 3.999843853973347, Q1 = 0.7071752369554196, K = std::tan(kPi * f1 / sr), Vh = std::pow(10, G / 20), Vb = std::pow(Vh, 0.4996667741545416), a0 = 1 + K / Q1 + K * K;
        c1[0] = (Vh + Vb * K / Q1 + K * K) / a0; c1[1] = 2 * (K * K - Vh) / a0; c1[2] = (Vh - Vb * K / Q1 + K * K) / a0; c1[3] = 2 * (K * K - 1) / a0; c1[4] = (1 - K / Q1 + K * K) / a0;
        const double f2 = 38.13547087602444, Q2 = 0.5003270373238773, J = std::tan(kPi * f2 / sr), b0 = 1 + J / Q2 + J * J; c2[0] = 2 * (J * J - 1) / b0; c2[1] = (1 - J / Q2 + J * J) / b0;
        for (auto& a : z) for (double& v : a) v = 0; tp[0].reset(); tp[1].reset(); fill = 0; clear();
    }
    void requestReset() { req.store(true, std::memory_order_relaxed); }
    void process(const double* L, const double* R, int n) {
        if (req.exchange(false, std::memory_order_relaxed)) clear();
        for (int i = 0; i < n; i++) {
            const double l = L[i], r = R[i]; pk = std::max({pk, std::fabs(l), std::fabs(r)}); if (wantTp) tpk = std::max({tpk, tp[0].tick(l), tp[1].tick(r)});
            hopPk = std::max({hopPk, std::fabs(l), std::fabs(r)}); hopRms += l * l + r * r;
            const double a = kw(0, l), b = kw(1, r); acc += a * a + b * b;
            if (++fill >= hop) { block(acc / hop); acc = 0; fill = 0; }
        }
    }
    bool wantTp = true;
    std::atomic<double> momentary{-INFINITY}, shortTerm{-INFINITY}, integrated{-INFINITY}, range{0}, samplePeakDb{-INFINITY}, truePeakDb{-INFINITY}, crestDb{0};
private:
    static constexpr int kBins = 1600;                          // -70 .. +10 LUFS, 0.05 LU
    static double lufs(double e) { return e > 0 ? -0.691 + 10 * std::log10(e) : -INFINITY; }
    double kw(int c, double x) { double* s = z[c]; const double y = c1[0] * x + s[0]; s[0] = c1[1] * x - c1[3] * y + s[1]; s[1] = c1[2] * x - c1[4] * y; const double w = y + s[2]; s[2] = -2 * y - c2[0] * w + s[3]; s[3] = y - c2[1] * w; return w; }
    void clear() { for (int i = 0; i < kBins; i++) { eSum[i] = 0; eCnt[i] = 0; sSum[i] = 0; sCnt[i] = 0; } for (double& v : ring) v = 0; count = 0; acc = 0; fill = 0; pk = tpk = 0; hopPk = hopRms = 0; crestP = crestR = 0;
        for (auto* a : {&momentary, &shortTerm, &integrated, &samplePeakDb, &truePeakDb}) a->store(-INFINITY); range.store(0); crestDb.store(0); }
    double mean(int k) const { double s = 0; for (int i = 1; i <= k; i++) s += ring[(count - i) % 30]; return s / k; }
    static int bin(double l) { return (int)clampd((l + 70) / 0.05, 0, kBins - 1); }
    static double gateMean(const double* sum, const long* cnt, double rel, int& from) { double s = 0; long c = 0; for (int i = 0; i < kBins; i++) { s += sum[i]; c += cnt[i]; } if (!c) { from = kBins; return 0; } from = bin(lufs(s / c) + rel);
        s = 0; c = 0; for (int i = from; i < kBins; i++) { s += sum[i]; c += cnt[i]; } return c ? s / c : 0; }
    void block(double e) {
        ring[count % 30] = e; count++;
        crestP = std::max(hopPk, crestP * 0.93); const double rm = hopRms / (2 * hop); crestR += (rm - crestR) * (count < 4 ? 1 : 0.1); hopPk = hopRms = 0;
        if (crestR > 1e-9) crestDb.store(linToDb(crestP) - 0.5 * linToDb(crestR));
        if (count >= 4) { const double m = mean(4), l = lufs(m); momentary.store(l); if (l > -70) { const int b = bin(l); eSum[b] += m; eCnt[b]++; } }
        if (count >= 30) { const double m = mean(30), l = lufs(m); shortTerm.store(l); if (l > -70) { const int b = bin(l); sSum[b] += m; sCnt[b]++; } }
        int from; const double g = gateMean(eSum, eCnt, -10, from); integrated.store(lufs(g));
        gateMean(sSum, sCnt, -20, from); long tot = 0; for (int i = from; i < kBins; i++) tot += sCnt[i];
        if (tot > 1) { long c = 0; double lo = 0, hi = 0; bool gl = false; for (int i = from; i < kBins; i++) { c += sCnt[i]; if (!gl && c > 0.10 * (tot - 1)) { lo = i; gl = true; } if (c > 0.95 * (tot - 1)) { hi = i; break; } } range.store((hi - lo) * 0.05); }
        samplePeakDb.store(pk > 0 ? linToDb(pk) : -INFINITY); truePeakDb.store(tpk > 0 ? linToDb(tpk) : -INFINITY);
    }
    double sr = 48000, c1[5] = {}, c2[2] = {}, z[2][4] = {}, acc = 0, pk = 0, tpk = 0, hopPk = 0, hopRms = 0, crestP = 0, crestR = 0, ring[30] = {}, eSum[kBins] = {}, sSum[kBins] = {};
    long eCnt[kBins] = {}, sCnt[kBins] = {}, count = 0; int hop = 4800, fill = 0; TruePeak tp[2]; std::atomic<bool> req{false};
};

struct Correlation { double a = 0, lr = 0, ll = 0, rr = 0; void prepare(double sr) { a = onePole(0.3, sr); lr = ll = rr = 0; }
    void process(const double* L, const double* R, int n) { for (int i = 0; i < n; i++) { lr += (L[i] * R[i] - lr) * a; ll += (L[i] * L[i] - ll) * a; rr += (R[i] * R[i] - rr) * a; } }
    double value() const { const double d = std::sqrt(ll * rr); return d > 1e-10 ? clampd(lr / d, -1, 1) : 0; } };
} // namespace vm
