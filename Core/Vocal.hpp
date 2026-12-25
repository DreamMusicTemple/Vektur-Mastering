// Vocal channel: input -> high-pass / de-plosive -> de-esser -> breath -> EQ and tone -> compressor -> saturation + exciter -> doubler -> stereo.
// Detectors compare the voice with itself, so the settings survive quiet singers, loud singers and different microphones.
#pragma once
#include "Equaliser.hpp"
#include "Saturation.hpp"
namespace vm {
struct VocalMeters { double deEss = 0, plosive = 0, comp = 0, breath = 0; };

/// Peak follower with separate times; returns decibels.
struct Follower { double e = 0, a = 1, r = 1; void prepare(double sr, double att, double rel) { a = onePole(att, sr); r = onePole(rel, sr); e = 0; } double tick(double x) { x = std::fabs(x); e += (x - e) * (x > e ? a : r); return e; } double db() const { return linToDb(e); } };

/// One extra singer: the same take, a little late, with pitch that wanders the way a second performance does.
struct DoubleVoice {
    double base = 0.018, f1 = 0.31, f2 = 0.47, p1 = 0, p2 = 0;
    double delay(double cents, double sr) { p1 += f1 / sr; p2 += f2 / sr; p1 -= std::floor(p1); p2 -= std::floor(p2);
        const double slope = cents * 0.000577790;                // peak pitch change = peak slope of the delay
        return base + 0.6 * slope / (2 * kPi * f1) * std::sin(2 * kPi * p1) + 0.4 * slope / (2 * kPi * f2) * std::sin(2 * kPi * p2); }
};

class Vocal : public Module {
public:
    enum { Input, Hpf, HpfSlope, Plosive, EssMode, EssFreq, EssDetect, EssThresh, EssSens, EssRange, EssAttack, EssRelease, EssListen, Band1, Band2 = Band1 + 5, Band3 = Band2 + 5,
           Warmth = Band3 + 5, Cleanup, Presence, Air, Clarity, Breath, CompThresh, CompRatio, CompAttack, CompRelease, CompMakeup, CompMix, Saturation, Exciter, ExciterFreq, Sparkle, Double, DoubleVoices, DoubleDetune, DoubleTime, DoubleSpread, Stereo, Output, Focus, Send };
    double *sendL = nullptr, *sendR = nullptr;      // reverb send, set by the rack
    void prepare(double s) override {
        sr = s; k1 = onePole(0.05, s); k2 = onePole(3, s); k3 = onePole(0.35, s); k4 = onePole(0.012, s / 4); k5 = onePole(0.04, s / 4); plG = SvfCoef::warp(170, s); eq.prepare(s); comp.prepare(s); for (auto& d : line) d.prepare(Oversampler::latency(kUltra)); size_t n = 1; while ((double)n < 0.09 * s) n <<= 1; dbl.assign(n, 0); apMem.assign((size_t)(0.03 * s) * 4 + 16, 0);
        for (auto* x : {&sendS, &inG, &outG, &satS, &exS, &spS, &dbS, &dtS, &stS, &sprS, &hearS}) x->prepare(s, 0.02); reset(); }
    void reset() override {
        eq.reset(); comp.reset(); for (auto& d : line) d.reset(); for (auto& o : os) o.reset(); for (auto& o : ox) o.reset(); for (auto& o : oy) o.reset(); for (int c = 0; c < 2; c++) { es[c].reset(); pl[c].reset(); xa[c].reset(); xb[c].reset(); xc[c].reset(); } std::fill(dbl.begin(), dbl.end(), 0.0); std::fill(apMem.begin(), apMem.end(), 0.0);
        for (auto* v : {&fSib, &fWide, &fLow, &fMid, &fBrH, &fBrL, &fHi, &fLo}) v->e = 0; fSib.prepare(sr, 0.0003, 0.012); fWide.prepare(sr, 0.0006, 0.018); fLow.prepare(sr, 0.0012, 0.05); fMid.prepare(sr, 0.002, 0.04); fBrH.prepare(sr, 0.006, 0.03); fBrL.prepare(sr, 0.006, 0.03); fHi.prepare(sr, 0.06, 0.18); fLo.prepare(sr, 0.06, 0.18); fExA.prepare(sr, 0.001, 0.03); fExB.prepare(sr, 0.001, 0.03);
        for (auto& s : st) s.reset(); voiced = 0; lowSlow = 0; redS = redP = brG = clar = 0; flatS = flatP = false; dp = 0; for (int& a : apPos) a = 0; for (int c = 0; c < 2; c++) dcx[c] = dcy[c] = 0; for (auto* x : {&sendS, &inG, &outG, &satS, &exS, &spS, &dbS, &dtS, &stS, &sprS, &hearS}) x->reset();
        static constexpr double b[4] = {0.0171, 0.0234, 0.0293, 0.0127}; static constexpr double r[4] = {0.31, 0.37, 0.23, 0.43}; for (int v = 0; v < 4; v++) { dv[v] = {}; dv[v].base = b[v]; dv[v].f1 = r[v]; dv[v].f2 = r[v] * 1.618; dv[v].p1 = 0.21 * v; dv[v].p2 = 0.37 * v; } }
    int latency(int q) const override { return Oversampler::latency(q); }
    void update(const double* p, int quality) override {
        q = quality; for (auto& d : line) d.setDelay(latency(q)); inG.set(dbToLin(p[Input])); outG.set(dbToLin(p[Output])); sendS.set(p[Send]); satS.set(p[Saturation]); exS.set(p[Exciter]); spS.set(p[Sparkle]); dbS.set(p[Double]); dtS.set(p[DoubleDetune]); stS.set(p[Stereo]); sprS.set(p[DoubleSpread]); hearS.set(p[EssListen]);
        plos = p[Plosive]; wideMode = p[EssMode] > 0.5; const double ef = p[EssFreq]; if (p[EssDetect] > 0.5) { cSib.highpass(ef * 0.9, 0.707, sr); } else cSib.bandpass(ef, 1.1, sr);
        essThr = p[EssThresh]; essRel = -3 - 20 * p[EssSens]; essRange = p[EssRange]; aE = onePole(p[EssAttack] * 0.001, sr / 4); rE = onePole(p[EssRelease] * 0.001, sr / 4); shG = SvfCoef::warp(ef * 0.72, sr);
        cWide.highpass(160, 0.707, sr); cLowD.lowpass(125, 0.707, sr); cMid.bandpass(800, 0.35, sr); cBH.highpass(2200, 0.707, sr); cBL.lowpass(700, 0.707, sr); cHi.bandpass(3200, 0.8, sr); cHiPass.highpass(2000, 0.707, sr); cLo.bandpass(450, 0.6, sr); aP = onePole(0.001, sr / 4); rP = onePole(0.07, sr / 4); breath = p[Breath]; clarity = p[Clarity];
        cEx.highpass(p[ExciterFreq], 0.707, sr); cSp.highpass(7500, 0.707, sr); cSide.highpass(220, 0.707, sr); twoV = p[DoubleVoices] < 0.5; dblScale = p[DoubleTime] / 20.0;
        const double voc = linToDb(voiced), foc = p[Focus]; double e[72] = {};
        auto band = [&](int i, int on, int type, double f, double g, double Q, int slope, double dyn, double thr) { double* b = e + i * Equaliser::kPer; b[0] = on; b[1] = type; b[2] = f; b[3] = g; b[4] = Q; b[5] = slope; b[6] = 0; b[7] = dyn; b[8] = thr; };
        band(0, p[Hpf] > 21, Equaliser::HighPass, p[Hpf], 0, 0.70710678, (int)p[HpfSlope], 0, 0);
        band(1, 1, Equaliser::LowShelf, 190, 4 * p[Warmth] - 3.5 * foc, 0.6, 1, 0, 0);
        band(2, 1, Equaliser::Bell, 320, -0.45 * clar, 0.8, 1, -9 * p[Cleanup], voc - 20);      // only pulls down mud while it is there
        for (int k = 0; k < 3; k++) { const double* b = p + Band1 + 5 * k; band(3 + k, 1, Equaliser::Bell, b[0], b[1], b[2], 1, b[3], b[4]); }
        band(6, 1, Equaliser::Bell, 4200, p[Presence] + clar + 2 * foc, 0.7, 1, 0, 0); band(7, 1, Equaliser::HighShelf, 11000, p[Air] + 3 * foc, 0.6, 1, 0, 0); eq.update(e, quality);
        double c[12] = {0, p[CompThresh], p[CompRatio], p[CompAttack], p[CompRelease], 8, p[CompMakeup], 90, 1, p[CompMix], 0, 1}; comp.update(c, quality);
        const double sat = p[Saturation]; drive = dbToLin(20 * sat); bias = 0.35 + 0.4 * p[Warmth]; double s2 = 0, m = 0; if (sat > 0) for (int i = 0; i < 16; i++) { const double y = Heat::shape(1, 0.178 * drive * std::sin(2 * kPi * (i + 0.5) / 16), bias); s2 += y * y; m += y; }
        curve = Heat::Curve(1, bias); satComp = sat > 0 ? 0.1259 / std::sqrt(std::max(1e-9, s2 / 16 - m * m / 256)) : 1; dcA = std::exp(-2 * kPi * 4 / sr); exOn = p[Exciter] > 1e-4 || p[Sparkle] > 1e-4;
    }
    void process(double* L, double* R, int n) override {
        double* ch[2] = {L, R}; double wS = 0, wP = 0, wB = 0, heard[kSlice];
        for (int i = 0; i < n; i++) {
            const double g = inG.next(); L[i] *= g; R[i] *= g; const double m = 0.5 * (L[i] + R[i]);
            const double w = fWide.tick(st[0].tick(cWide, m)); voiced += (w - voiced) * (w > voiced ? k1 : k2);
            const double lo = fLow.tick(st[1].tick(cLowD, st[2].tick(cLowD, m))); lowSlow += (lo - lowSlow) * k3; fMid.tick(st[3].tick(cMid, m));
            const double sb = st[4].tick(cSib, st[5].tick(cSib, m)); fSib.tick(sb); heard[i] = sb;
            if (breath != 0) { fBrH.tick(st[6].tick(cBH, m)); fBrL.tick(st[7].tick(cBL, m)); }
            if (clarity > 0) { fHi.tick(st[8].tick(cHi, st[11].tick(cHiPass, st[13].tick(cHiPass, m)))); fLo.tick(st[9].tick(cLo, st[12].tick(cLo, m))); }
            if ((tick++ & 3) == 0) {      // followers run on every sample; decisions and gains every fourth (0.08 ms)
                const double wd = linToDb(w);
                // de-plosive: a burst of air is almost all below 100 Hz, far above both the voice above it and the usual low end
                double tp = 0; if (plos > 0) { const double ld = linToDb(lo); tp = clampd(4 * std::min({ld - fMid.db() + 4, ld - linToDb(lowSlow) - 5, ld + 48}), 0, 24 * plos); }
                redP += (tp - redP) * (tp > redP ? aP : rP); wP = std::max(wP, redP);
                // de-esser
                const double sd = fSib.db(), te = clampd(0.95 * std::min(sd - essThr, sd - wd - essRel), 0, essRange); redS += (te - redS) * (te > redS ? aE : rE); wS = std::max(wS, redS);
                // breath: quiet, unvoiced, and close enough below the singing level not to be room noise
                double tb = 0; if (breath != 0) { const double below = linToDb(voiced) - wd; tb = clampd((fBrH.db() - fBrL.db() + 2) / 5, 0, 1) * clampd((below - 10) / 6, 0, 1) * clampd((48 - below) / 8, 0, 1) * (w > 3e-4 ? 1 : 0) * (breath > 0 ? 12 : 20) * breath; }
                brG += (tb - brG) * (std::fabs(tb) > std::fabs(brG) ? k4 : k5); wB = std::max(wB, std::fabs(brG));
                if (redS > 1e-4 || !flatS) { shelf(cS, shG, -redS, false); flatS = redS <= 1e-4; } if (redP > 1e-4 || !flatP) { shelf(cP, plG, -redP, true); flatP = redP <= 1e-4; } wide = dbToLin((wideMode ? -redS : 0) + brG); }
            for (int c = 0; c < 2; c++) { double x = ch[c][i]; x = pl[c].tick(cP, x); const double s = es[c].tick(cS, x); if (!wideMode) x = s; ch[c][i] = x * wide; }
        }
        const double dull = voiced > 0.003 ? clampd(1.2 * (-13 - (fHi.db() - fLo.db())), 0, 9) * clarity : 0; clar += (dull - clar) * std::min(1.0, n / (0.08 * sr));      // Clarity lifts only as much as the voice is dull; -13 dB is the median 3 kHz / 450 Hz balance of a clean studio voice
        eq.process(L, R, n); comp.process(L, R, n);
        for (int i = 0; i < n; i++) {
            const double sm = std::min(1.0, satS.next() * 4), ex = exS.next(), sp = spS.next(); double e1 = 1, e2 = 1, a[2], b[2];
            if (exOn) { double pa = 0, pb = 0; for (int c = 0; c < 2; c++) { a[c] = xa[c].tick(cEx, ch[c][i]); b[c] = xb[c].tick(cSp, ch[c][i]); pa = std::max(pa, std::fabs(a[c])); pb = std::max(pb, std::fabs(b[c])); } e1 = fExA.tick(pa) + 1e-5; e2 = fExB.tick(pb) + 1e-5; }
            for (int c = 0; c < 2; c++) { const double x = ch[c][i], d = line[c].tick(x); double y = d;
                if (sm > 0) { const double w = os[c].process(x * drive, q, curve) * satComp, h = w - dcx[c] + dcA * dcy[c]; dcx[c] = w; dcy[c] = h; y = d + (h - d) * sm; }
                if (exOn) {       // normalised by its own level: quiet words get the same sheen as loud ones
                    const double h = (ex > 1e-5 ? ox[c].process(a[c] / e1, q, harm) * ex * e1 : 0) + (sp > 1e-5 ? oy[c].process(b[c] / e2, q, harm) * sp * e2 : 0); y += 0.9 * xc[c].tick(cEx, h); }
                ch[c][i] = y; }
        }
        spatial(L, R, n);
        for (int i = 0; i < n; i++) { const double g = outG.next(), h = hearS.next(); L[i] = (L[i] + (heard[i] - L[i]) * h) * g; R[i] = (R[i] + (heard[i] - R[i]) * h) * g; const double sd = sendS.next(); if (sendL) { sendL[i] = L[i] * sd; sendR[i] = R[i] * sd; } }
        meters.deEss = wS; meters.plosive = wP; meters.comp = comp.gainReductionDb(); meters.breath = wB;
    }
    double gainReductionDb() const override { return meters.comp; }
    double responseDb(double hz) const { return eq.responseDb(hz, 0); }
    VocalMeters meters;
private:
    static double harm(double z) { return 0.55 * z * z / (1 + 0.4 * z * z) + 0.3 * z * z * z / (1 + z * z); }      // second and third harmonic, bounded
    /// Shelf with the pole position scaled so the corner stays put as the gain moves.
    static void shelf(SvfCoef& c, double g, double db, bool low) { const double A = std::exp(db * 0.05756462732485115), rt = std::sqrt(A), k = 1.41421356; if (low) { c.base(g / rt, k); c.m0 = 1; c.m1 = k * (A - 1); c.m2 = A * A - 1; } else { c.base(g * rt, k); c.m0 = A * A; c.m1 = k * (1 - A) * A; c.m2 = 1 - A * A; } }
    double read(double d) const { const size_t M = dbl.size() - 1; const int i = (int)d; const double f = d - i; auto at = [&](int k) { return dbl[(dp - (size_t)k) & M]; }; const double y0 = at(i - 1), y1 = at(i), y2 = at(i + 1), y3 = at(i + 2), c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2); return ((c3 * f + c2) * f + c1) * f + y1; }
    void spatial(double* L, double* R, int n) {
        const size_t M = dbl.size() - 1; static constexpr double pan[4] = {-1, 1, -0.55, 0.55}; const int nv = twoV ? 2 : 4; const double lev = twoV ? 0.62 : 0.46; const int len[4] = {(int)(0.0071 * sr), (int)(0.0113 * sr), (int)(0.0167 * sr), (int)(0.0231 * sr)}; const int stride = (int)apMem.size() / 4;
        for (int i = 0; i < n; i++) {
            const double m = 0.5 * (L[i] + R[i]), a = dbS.next(), ct = dtS.next(), spd = sprS.next(), se = stS.next(); dp = (dp + 1) & M; dbl[dp] = st[10].tick(cSide, m);
            double l = 0, r = 0; for (int v = 0; v < nv; v++) { const double d = clampd(dv[v].delay(ct * (1 + 0.15 * v), sr) * dblScale * sr, 3, (double)M - 4); if (a > 1e-5) { const double y = read(d) * lev, w = pan[v] * spd; l += y * std::sqrt(0.5 * (1 - w)) * 1.41421356; r += y * std::sqrt(0.5 * (1 + w)) * 1.41421356; } }
            // width for a mono voice: a diffused copy goes only to the side channel, so summing to mono returns the original exactly
            double x = dbl[dp]; for (int k = 0; k < 4; k++) { double* z = apMem.data() + k * stride + apPos[k]; if (++apPos[k] >= len[k]) apPos[k] = 0; const double u = x + 0.6 * *z; x = *z - 0.6 * u; *z = u; } const double side = se > 1e-5 ? x * 0.5 * se : 0;
            L[i] += l * a + side; R[i] += r * a - side; }
    }
    double sr = 48000, plos = 0, essThr = -40, essRel = -13, essRange = 8, aE = 0, rE = 0, aP = 0, rP = 0, shG = 0.5, plG = 0.01, breath = 0, clarity = 0, voiced = 0, lowSlow = 0, redS = 0, redP = 0, brG = 0, clar = 0, wide = 1, drive = 1, bias = 0.3, satComp = 1, dcA = 0, dblScale = 1, dcx[2] = {}, dcy[2] = {};
    double k1 = 0.001, k2 = 1e-5, k3 = 1e-4, k4 = 0.002, k5 = 0.0005; int q = 1, apPos[4] = {}; unsigned tick = 0; size_t dp = 0; bool flatS = false, flatP = false, wideMode = false, twoV = true, exOn = false;
    Heat::Curve curve; Equaliser eq; Compressor comp; Follower fSib, fWide, fLow, fMid, fBrH, fBrL, fHi, fLo, fExA, fExB; SvfCoef cSib, cWide, cLowD, cMid, cBH, cBL, cHi, cHiPass, cLo, cEx, cSp, cSide, cS, cP; SvfState st[14], es[2], pl[2], xa[2], xb[2], xc[2]; Oversampler os[2], ox[2], oy[2]; FixedDelay line[2]; std::vector<double> dbl, apMem; DoubleVoice dv[4];
    Smooth sendS, inG, outG, satS, exS, spS, dbS, dtS, stS, sprS, hearS;
};
} // namespace vm
