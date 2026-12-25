// Eight-band parametric / dynamic / mid-side equaliser.
#pragma once
#include "Common.hpp"
namespace vm {
class Equaliser : public Module {
public:
    static constexpr int kBands = 8, kPer = 9;
    enum { On, Type, Freq, Gain, Q, Slope, Chan, DynRange, DynThresh };
    enum { Bell, LowShelf, HighShelf, HighPass, LowPass, Notch };
    void prepare(double s) override { sr = s; att = onePole(0.008, sr); rel = onePole(0.12, sr); reset(); }
    void reset() override { for (auto& b : bands) { b = Band{}; } }
    void update(const double* p, int) override {
        for (int i = 0; i < kBands; i++) {
            Band& b = bands[i]; const double* q = p + i * kPer;
            const int type = (int)q[Type], stages = (type == HighPass || type == LowPass) ? (int)clampd(q[Slope], 1, 4) : 1, chan = (int)q[Chan];
            const bool on = q[On] > 0.5;
            if (type != b.type || stages != b.stages || chan != b.chan) {   // topology change: fade out, switch, fade in
                if (b.fade <= 0 || !b.init) { b.type = type; b.stages = stages; b.chan = chan; for (auto& c : b.st) for (auto& s : c) s.reset(); }
                b.fadeT = 0;
            } else b.fadeT = on ? 1 : 0;
            const double lf = std::log2(clampd(q[Freq], 10, sr * 0.49)), k = b.init ? 1 - std::exp(-kSlice / (0.02 * sr)) : 1;
            b.lf += (lf - b.lf) * k; b.g += (q[Gain] - b.g) * k; b.q += (q[Q] - b.q) * k;
            b.range = q[DynRange]; b.thr = q[DynThresh];
            if (!b.init) { b.fade = b.fadeT; b.init = true; }
        }
    }
    void process(double* L, double* R, int n) override {
        const double fs = 1.0 / (0.01 * sr);
        for (auto& b : bands) {
            if (b.fade <= 0 && b.fadeT <= 0) continue;
            const double f = std::exp2(b.lf); double g = b.g;
            const bool gainType = b.type <= HighShelf, dyn = gainType && std::fabs(b.range) > 0.01;
            if (dyn) g += b.range * b.amount;                    // detector state from the previous slice
            b.shownGain = g;
            for (int s = 0; s < b.stages; s++) design(b.c[s], b, s, f, g);
            if (dyn) b.sc.bandpass(f, b.type == Bell ? clampd(b.q, 0.5, 8) : 0.7, sr);
            double over = 0;
            for (int i = 0; i < n; i++) {
                b.fade = clampd(b.fade + (b.fadeT > b.fade ? fs : -fs), std::min(b.fade, b.fadeT), std::max(b.fade, b.fadeT));
                const double l = L[i], r = R[i], m = 0.5 * (l + r), sd = 0.5 * (l - r);
                double x0 = b.chan == 0 ? l : b.chan == 1 ? m : sd, x1 = r;
                if (dyn) { const double d = std::max(std::fabs(b.ss[0].tick(b.sc, x0)), b.chan == 0 ? std::fabs(b.ss[1].tick(b.sc, x1)) : 0.0);
                    b.env += (d - b.env) * (d > b.env ? att : rel); }
                const double i0 = x0, i1 = x1;
                for (int s = 0; s < b.stages; s++) { x0 = b.st[0][s].tick(b.c[s], x0); if (b.chan == 0) x1 = b.st[1][s].tick(b.c[s], x1); }
                x0 = i0 + (x0 - i0) * b.fade; x1 = i1 + (x1 - i1) * b.fade;
                if (b.chan == 0) { L[i] = x0; R[i] = x1; } else if (b.chan == 1) { L[i] = x0 + sd; R[i] = x0 - sd; } else { L[i] = m + x0; R[i] = m - x0; }
            }
            if (dyn) { over = linToDb(b.env) - b.thr; const double a = clampd(over / 12.0, 0, 1); b.amount += (a - b.amount) * 0.35; } else b.amount = 0;
        }
    }
    /// Exact response in dB of the current settings on channel path `chan` (0 L/R, 1 mid, 2 side): drives the EQ display.
    double responseDb(double f, int chan) const {
        double db = 0; const double w = std::tan(kPi * f / sr);
        for (const auto& b : bands) if (b.fade > 0 && (b.chan == 0 || b.chan == chan)) for (int s = 0; s < b.stages; s++) {
            const SvfCoef& c = b.c[s]; const double g = c.a2 / c.a1, k = (1 / c.a1 - 1) / g - g, r = w / g;   // H = m0 + (m1*jr + m2)/(1 - r^2 + j k r)
            const double dr = 1 - r * r, di = k * r, nr = c.m0 * dr + c.m2, ni = c.m0 * di + c.m1 * r;
            db += 10 * std::log10(std::max(1e-20, (nr * nr + ni * ni) / (dr * dr + di * di))); }
        return db;
    }
private:
    struct Band { int type = 0, stages = 1, chan = 0; double lf = 10, g = 0, q = 0.7, fade = 0, fadeT = 0, range = 0, thr = 0, env = 0, amount = 0, shownGain = 0; bool init = false;
        SvfCoef c[4], sc; SvfState st[2][4], ss[2]; };
    void design(SvfCoef& c, const Band& b, int s, double f, double g) const {
        switch (b.type) {
            case Bell: c.bell(f, b.q, g, sr); break;
            case LowShelf: c.lowshelf(f, b.q, g, sr); break;
            case HighShelf: c.highshelf(f, b.q, g, sr); break;
            case Notch: c.notch(f, std::max(b.q, 1.0), sr); break;
            default: {   // Butterworth cascade; the band's Q scales the most resonant stage (0.707 = flat)
                double q = 1 / (2 * std::cos(kPi * (2 * s + 1) / (4.0 * b.stages)));
                if (s == b.stages - 1) q *= b.q / 0.70710678;
                b.type == HighPass ? c.highpass(f, q, sr) : c.lowpass(f, q, sr); }
        }
    }
    double sr = 48000, att = 0, rel = 0; Band bands[kBands];
};
} // namespace vm
