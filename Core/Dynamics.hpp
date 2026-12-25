// Compressor (clean / bus / glue), variable-mu compressor, multiband compressor, transient shaper.
#pragma once
#include "Common.hpp"
namespace vm {

/// Static curve: decibels of reduction for a level, soft knee.
inline double kneeReduction(double levelDb, double thr, double slope, double knee) {
    const double o = levelDb - thr;
    if (knee > 0 && std::fabs(o) < knee / 2) { const double v = o + knee / 2; return slope * v * v / (2 * knee); }
    return o > 0 ? slope * o : 0;
}

class Compressor : public Module {
public:
    enum { Mode, Thresh, Ratio, Attack, Release, Knee, Makeup, ScHpf, Link, Mix, MidSide, AutoRel };
    enum { Clean, Bus, Glue };
    void prepare(double s) override { sr = s; for (auto* x : {&mk, &mx}) x->prepare(sr); reset(); }
    void reset() override { for (int c = 0; c < 2; c++) { gr[c] = slow[c] = ms[c] = fb[c] = 0; hp[c].reset(); } mk.reset(); mx.reset(); shown = 0; }
    void update(const double* p, int) override {
        mode = (int)p[Mode]; thr = p[Thresh]; ratio = std::max(1.0, p[Ratio]); knee = p[Knee]; link = p[Link]; midSide = p[MidSide] > 0.5; autoRel = p[AutoRel] > 0.5;
        att = onePole(p[Attack] * 0.001, sr); rel = onePole(p[Release] * 0.001, sr);
        relFast = onePole(p[Release] * 0.0004, sr); relSlow = onePole(p[Release] * 0.005, sr); chg = onePole(0.25, sr); rms = onePole(0.008, sr);
        if (mode == Glue) att = std::min(att, 0.5 / std::max(1.0, ratio - 1));   // keeps the feedback loop stable at any ratio
        hpOn = p[ScHpf] > 21; hc.highpass(p[ScHpf], 0.707, sr);
        mk.set(dbToLin(p[Makeup])); mx.set(p[Mix]);
    }
    void process(double* L, double* R, int n) override {
        double peak = 0;
        for (int i = 0; i < n; i++) {
            const double dl = L[i], dr = R[i];
            double x[2] = {dl, dr};
            if (midSide) { x[0] = 0.5 * (dl + dr); x[1] = 0.5 * (dl - dr); }
            double t[2];
            for (int c = 0; c < 2; c++) {
                double s = mode == Glue ? fb[c] : x[c];
                if (hpOn) s = hp[c].tick(hc, s);
                double lv;
                if (mode == Clean) lv = linToDb(std::fabs(s));
                else { ms[c] += (s * s - ms[c]) * rms; lv = 0.5 * linToDb(ms[c]) + 3.0103; }   // sine-calibrated: peak and RMS detectors agree on a sine
                t[c] = kneeReduction(lv, thr, mode == Glue ? ratio - 1 : 1 - 1 / ratio, knee);
            }
            const double mxr = std::max(t[0], t[1]); const double lk = midSide ? 0 : link;
            const double mkup = mk.next(), mix = mx.next();
            for (int c = 0; c < 2; c++) {
                const double tg = t[c] + (mxr - t[c]) * lk;
                if (tg > gr[c]) gr[c] += (tg - gr[c]) * att;
                else if (autoRel) { const double f = std::max(tg, slow[c]); gr[c] += (f - gr[c]) * (f > gr[c] ? att : relFast); }
                else gr[c] += (tg - gr[c]) * rel;
                slow[c] += (0.7 * gr[c] - slow[c]) * (gr[c] * 0.7 > slow[c] ? chg : relSlow);   // sustained reduction recovers slowly, single hits fast
                fb[c] = x[c] * dbToLin(-gr[c]);
                peak = std::max(peak, gr[c]);
                x[c] = x[c] + (fb[c] * mkup - x[c]) * mix;
            }
            if (midSide) { L[i] = x[0] + x[1]; R[i] = x[0] - x[1]; } else { L[i] = x[0]; R[i] = x[1]; }
        }
        shown = peak;
    }
    double gainReductionDb() const override { return shown; }
private:
    double sr = 48000, thr = 0, ratio = 2, knee = 6, link = 1, att = 0, rel = 0, relFast = 0, relSlow = 0, chg = 0, rms = 0, shown = 0;
    double gr[2] = {}, slow[2] = {}, ms[2] = {}, fb[2] = {}; int mode = 0; bool midSide = false, autoRel = false, hpOn = false;
    SvfCoef hc; SvfState hp[2]; Smooth mk, mx;
};

/// Original variable-mu design: feedback detector, ratio that rises with the amount of reduction, two-speed recovery and
/// level-dependent even/odd harmonics. Based only on the general principle; time constants and curves are our own.
class VariMu : public Module {
public:
    enum { Mode, Drive, Thresh, TimeConst, Recovery, Character, Output, Mix };   // Mode: 0 linked, 1 dual L/R, 2 mid/side
    void prepare(double s) override { sr = s; for (auto* x : {&dg, &og, &mx, &ch}) x->prepare(sr); for (auto& d : dry) d.prepare(Oversampler::latency(kUltra)); reset(); }
    void reset() override { for (int c = 0; c < 2; c++) { os[c].reset(); dry[c].reset(); fast[c] = slow[c] = fb[c] = env[c] = dcx[c] = dcy[c] = 0; } for (auto* x : {&dg, &og, &mx, &ch}) x->reset(); shown = 0; }
    int latency(int q) const override { return Oversampler::latency(q); }
    void update(const double* p, int quality) override {
        q = quality; mode = (int)p[Mode]; thr = p[Thresh]; for (auto& d : dry) d.setDelay(latency(q));
        static constexpr double tc[6][3] = {{0.8, 0.22, 0}, {1.5, 0.6, 0}, {3, 1.4, 0}, {6, 3.5, 0}, {1.5, 0.25, 4}, {4, 0.5, 10}};   // attack ms, recovery s, slow recovery s
        const double* t = tc[(int)clampd(p[TimeConst], 0, 5)];
        att = std::min(onePole(t[0] * 0.001, sr), 0.1); rel = onePole(t[1] * p[Recovery], sr); dual = t[2] > 0;
        relS = dual ? onePole(t[2] * p[Recovery], sr) : 1; attS = onePole(0.35, sr); dcA = std::exp(-2 * kPi * 4 / sr);
        dg.set(dbToLin(p[Drive])); og.set(dbToLin(p[Output])); mx.set(p[Mix]); ch.set(p[Character]);
    }
    void process(double* L, double* R, int n) override {
        double pk = 0;
        for (int i = 0; i < n; i++) {
            const double d0 = dry[0].tick(L[i]), d1 = dry[1].tick(R[i]), drv = dg.next(), out = og.next(), mix = mx.next(), chr = ch.next();
            double x[2] = {L[i] * drv, R[i] * drv};
            if (mode == 2) { const double m = 0.5 * (x[0] + x[1]), s = 0.5 * (x[0] - x[1]); x[0] = m; x[1] = s; }
            double t[2];
            for (int c = 0; c < 2; c++) { const double a = std::fabs(fb[c]); env[c] += (a - env[c]) * (a > env[c] ? 1.0 : rel4);
                const double o = clampd(linToDb(env[c]) - thr + 3, 0, 24); t[c] = 0.35 * o + 0.09 * o * o; }   // gentle start, firmer with depth
            if (mode == 0) t[0] = t[1] = std::max(t[0], t[1]);
            for (int c = 0; c < 2; c++) {
                fast[c] += (t[c] - fast[c]) * (t[c] > fast[c] ? att : rel);
                if (dual) slow[c] += (0.8 * fast[c] - slow[c]) * (0.8 * fast[c] > slow[c] ? attS : relS); else slow[c] = 0;
                const double gr = std::max(fast[c], slow[c]); pk = std::max(pk, gr);
                fb[c] = x[c] * dbToLin(-gr);
                const double g = 0.25 + chr * (0.9 + 0.05 * std::min(gr, 12.0)), b = 0.22 * chr, tb = std::tanh(b), nrm = 1 / (g * (1 - tb * tb));
                double y = os[c].process(fb[c], q, [&](double v) { return (std::tanh(g * v + b) - tb) * nrm; });
                const double h = y - dcx[c] + dcA * dcy[c]; dcx[c] = y; dcy[c] = h; x[c] = h * out;
            }
            if (mode == 2) { const double m = x[0], s = x[1]; x[0] = m + s; x[1] = m - s; }
            L[i] = d0 + (x[0] - d0) * mix; R[i] = d1 + (x[1] - d1) * mix;
        }
        shown = pk;
    }
    double gainReductionDb() const override { return shown; }
private:
    double sr = 48000, thr = -18, att = 0, rel = 0, relS = 0, attS = 0, dcA = 0.999, shown = 0; static constexpr double rel4 = 0.01;
    double fast[2] = {}, slow[2] = {}, fb[2] = {}, env[2] = {}, dcx[2] = {}, dcy[2] = {}; int mode = 0, q = 1; bool dual = false;
    Oversampler os[2]; FixedDelay dry[2]; Smooth dg, og, mx, ch;
};

/// Three or four bands, 24 dB/oct Linkwitz-Riley with all-pass alignment: with no compression the bands sum to a flat response.
class Multiband : public Module {
public:
    enum { Bands, X1, X2, X3, Link, Mix, First };          // then per band: threshold, ratio, attack, release, gain
    static constexpr int kPer = 5;
    void prepare(double s) override { sr = s; mx.prepare(sr); for (auto& g : gain) g.prepare(sr); reset(); }
    void reset() override { for (auto& a : lp) for (auto& b : a) for (auto& s : b) s.reset(); for (auto& a : hp) for (auto& b : a) for (auto& s : b) s.reset();
        for (auto& a : ap) for (auto& s : a) s.reset(); for (auto& a : gr) for (double& g : a) g = 0; mx.reset(); for (auto& g : gain) g.reset(); init = false; }
    void update(const double* p, int) override {
        nb = p[Bands] > 3.5 ? 4 : 3; link = p[Link]; mx.set(p[Mix]);
        double f[3] = {p[X1], std::max(p[X2], p[X1] * 1.5), 0}; f[2] = std::max(p[X3], f[1] * 1.5);
        const double k = init ? 1 - std::exp(-kSlice / (0.03 * sr)) : 1; init = true;
        for (int i = 0; i < 3; i++) { lf[i] += (std::log2(f[i]) - lf[i]) * k; const double v = std::exp2(lf[i]);
            cl[i].lowpass(v, 0.70710678, sr); ch[i].highpass(v, 0.70710678, sr); ca[i].allpass(v, 0.70710678, sr); }
        for (int b = 0; b < 4; b++) { const double* q = p + First + b * kPer; thr[b] = q[0]; slope[b] = 1 - 1 / std::max(1.0, q[1]); att[b] = onePole(q[2] * 0.001, sr); rel[b] = onePole(q[3] * 0.001, sr); gain[b].set(dbToLin(q[4])); }
    }
    void process(double* L, double* R, int n) override {
        double pk[4] = {}; const int nx = nb - 1;
        for (int i = 0; i < n; i++) {
            double band[4][2]; const double in[2] = {L[i], R[i]};
            for (int c = 0; c < 2; c++) {
                double rest = in[c];
                for (int x = 0; x < nx; x++) {
                    band[x][c] = lp[x][c][1].tick(cl[x], lp[x][c][0].tick(cl[x], rest));
                    rest = hp[x][c][1].tick(ch[x], hp[x][c][0].tick(ch[x], rest));
                }
                band[nx][c] = rest;
                // lower bands pass the all-pass of every crossover above them, so all bands share one phase response
                if (nx >= 2) band[0][c] = ap[0][c].tick(ca[1], band[0][c]);
                if (nx == 3) { band[0][c] = ap[1][c].tick(ca[2], band[0][c]); band[1][c] = ap[2][c].tick(ca[2], band[1][c]); }
            }
            double wet[2] = {}, flat[2] = {};
            for (int b = 0; b < nb; b++) {
                double t[2]; for (int c = 0; c < 2; c++) t[c] = kneeReduction(linToDb(std::fabs(band[b][c])), thr[b], slope[b], 6);
                const double m = std::max(t[0], t[1]), g = gain[b].next();
                for (int c = 0; c < 2; c++) { const double tg = t[c] + (m - t[c]) * link; gr[b][c] += (tg - gr[b][c]) * (tg > gr[b][c] ? att[b] : rel[b]);
                    pk[b] = std::max(pk[b], gr[b][c]); wet[c] += band[b][c] * dbToLin(-gr[b][c]) * g; flat[c] += band[b][c]; }
            }
            const double mix = mx.next();                        // dry is the phase-matched band sum, so parallel blends never comb
            L[i] = flat[0] + (wet[0] - flat[0]) * mix; R[i] = flat[1] + (wet[1] - flat[1]) * mix;
        }
        for (int b = 0; b < 4; b++) bandGr[b] = pk[b];
    }
    double gainReductionDb() const override { return std::max({bandGr[0], bandGr[1], bandGr[2], bandGr[3]}); }
    double bandReductionDb(int b) const { return bandGr[b]; }
private:
    double sr = 48000, link = 1, lf[3] = {}, thr[4] = {}, slope[4] = {}, att[4] = {}, rel[4] = {}, gr[4][2] = {}, bandGr[4] = {}; int nb = 3; bool init = false;
    SvfCoef cl[3], ch[3], ca[3]; SvfState lp[3][2][2], hp[3][2][2], ap[3][2]; Smooth mx, gain[4];
};

/// Level-independent transient shaper: compares fast and slow envelopes, so it reacts the same to quiet and loud hits.
struct TransientCore {
    double fa = 0, sa = 0, fr = 0, sr_ = 0, g = 0, cFa, cSa, cRel, cAtt, cFr, cSr, cG;
    void prepare(double sr) { cFa = onePole(0.0008, sr); cSa = onePole(0.018, sr); cRel = onePole(0.06, sr); cAtt = onePole(0.0015, sr); cFr = onePole(0.035, sr); cSr = onePole(0.35, sr); cG = onePole(0.0012, sr); reset(); }
    void reset() { fa = sa = fr = sr_ = g = 0; }
    double gain(double peak, double attack, double sustain) {   // amounts -1..+1, returns linear gain
        fa += (peak - fa) * (peak > fa ? cFa : cRel); sa += (peak - sa) * (peak > sa ? cSa : cRel);
        fr += (peak - fr) * (peak > fr ? cAtt : cFr); sr_ += (peak - sr_) * (peak > sr_ ? cAtt : cSr);
        const double floor = 3e-4;                               // about -70 dBFS: leaves noise alone
        const double a = clampd(linToDb((fa + floor) / (sa + floor)), 0, 15), s = clampd(linToDb((sr_ + floor) / (fr + floor)), 0, 15);
        g += (clampd(attack * a + sustain * s, -18, 12) - g) * cG;
        return dbToLin(g);
    }
};
class Transient : public Module {
public:
    enum { Attack, Sustain, Output, Mix };
    void prepare(double s) override { core.prepare(s); for (auto* x : {&a, &su, &o, &m}) x->prepare(s); reset(); }
    void reset() override { core.reset(); for (auto* x : {&a, &su, &o, &m}) x->reset(); }
    void update(const double* p, int) override { a.set(p[Attack]); su.set(p[Sustain]); o.set(dbToLin(p[Output])); m.set(p[Mix]); }
    void process(double* L, double* R, int n) override {
        for (int i = 0; i < n; i++) { const double g = core.gain(std::max(std::fabs(L[i]), std::fabs(R[i])), a.next(), su.next()) * o.next(), k = 1 + (g - 1) * m.next(); L[i] *= k; R[i] *= k; }
    }
private:
    TransientCore core; Smooth a, su, o, m;
};
} // namespace vm
