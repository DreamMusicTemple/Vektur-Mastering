// The mastering rack: input -> reorderable modules -> output gain -> limiter, with meters, latency-aligned bypass and matched A/B.
#pragma once
#include "Choir.hpp"
#include "Equaliser.hpp"
#include "Output.hpp"
#include "Parameters.hpp"
#include "Reverb.hpp"
#include "Saturation.hpp"
#include "Vocal.hpp"
namespace vm {
struct Telemetry {
    static constexpr int kScope = 512;
    std::atomic<float> inPeak[2]{}, outPeak[2]{}, vu{-60}, correlation{0}, matchDb{0}, gr[kModuleCount]{}, bandGr[4]{}, vocalGr[4]{}, choirHz{0}, modPeak[kModuleCount][2]{}, scope[2][kScope]{}; std::atomic<uint32_t> scopePos{0};
    std::atomic<int> phaseWarning{0}; std::atomic<uint32_t> recoveries{0};
};
class Rack {
public:
    static constexpr int kAddresses = kModuleCount * 100;
    Rack() { for (auto& v : val) v.store(0, std::memory_order_relaxed); for (int& s : slot) s = -1; const auto& t = paramTable(); for (int i = 0; i < (int)t.size(); i++) { slot[t[i].address] = i; val[t[i].address].store(t[i].def, std::memory_order_relaxed); }
        for (int i = 0; i < kMovable; i++) order[i] = kDefaultOrder[i]; orderReq.store(pack(order)); }

    // ---- any thread
    bool setParameter(int a, double v) { if (a < 0 || a >= kAddresses || slot[a] < 0) return false; const ParamDef& d = paramTable()[slot[a]]; if (!std::isfinite(v)) v = d.def; v = clampd(v, d.min, d.max); if (d.labels) v = std::round(v); val[a].store(v, std::memory_order_relaxed); return true; }
    double getParameter(int a) const { return a >= 0 && a < kAddresses ? val[a].load(std::memory_order_relaxed) : 0; }
    /// Order of the twelve movable modules. Rejected unless it is a permutation.
    bool setOrder(const int* o) { int seen = 0; for (int i = 0; i < kMovable; i++) { if (!isMovable(o[i]) || (seen >> o[i] & 1)) return false; seen |= 1 << o[i]; } orderReq.store(pack(o), std::memory_order_relaxed); return true; }
    void getOrder(int* o) const { const uint64_t p = orderReq.load(std::memory_order_relaxed); for (int i = 0; i < kMovable; i++) o[i] = (int)((p >> (4 * i)) & 15); }
    void setHostBypass(bool b) { hostBypass.store(b, std::memory_order_relaxed); }
    /// Frames of delay for a quality. Does not depend on which modules are on, so hosts are only told of a change when Quality changes.
    int latencyFrames(int quality) const { int n = 0; for (int i = 0; i < kModuleCount; i++) if (mods[i]) n += mods[i]->latency(quality); return n; }
    int latencyFrames() const { return latencyFrames((int)getParameter(gQuality)); }
    LoudnessMeter& outputLoudness() { return mOut; } LoudnessMeter& inputLoudness() { return mIn; }
    double eqResponseDb(double hz, int chan) const { return eq.responseDb(hz, chan); }
    /// Seconds the output can keep sounding after the input stops (60 = effectively endless).
    double tailSeconds() const { return 0.25 + (getParameter(onAddress(mChoir)) > 0.5 ? 0.4 : 0) + (getParameter(onAddress(mReverb)) > 0.5 ? Reverb::tail([this](int k) { return getParameter(mReverb * 100 + k); }) : 0); }
    Telemetry telemetry;

    // ---- not real-time
    void prepare(double sampleRate) {
        sr = sampleRate; int maxLat = 0;
        for (int i = 0; i < kModuleCount; i++) if (mods[i]) { mods[i]->prepare(sr); const int l = std::max({mods[i]->latency(0), mods[i]->latency(1), mods[i]->latency(2)}); maxLat += l; for (auto& d : wrap[i].dry) d.prepare(l); }
        for (auto& d : dry) d.prepare(maxLat);
        for (auto* s : {&inG, &outG, &mono, &bl, &br}) s->prepare(sr);
        mIn.wantTp = false; mIn.prepare(sr); mOut.prepare(sr); corr.prepare(sr); cmpG.prepare(sr, 0.05); dcA = std::exp(-2 * kPi * 3 / sr);
        quality = (int)getParameter(gQuality); look = getParameter(mLimiter * 100 + Limiter::Lookahead); unpack(orderReq.load(), order); applyStructure(); master = 1; hb = hostBypass.load() ? 1 : 0; ready = true;
    }
    // ---- render thread. In-place safe. inR may be null (mono in); outR may be null (mono out).
    void process(const float* inL, const float* inR, float* outL, float* outR, int frames) {
        if (!ready) return; FlushDenormals fz; float pi[2] = {}, po[2] = {};
        for (int d = 0; d < frames; d += kSlice) slice(inL + d, inR ? inR + d : nullptr, outL + d, outR ? outR + d : nullptr, std::min(kSlice, frames - d), pi, po);
        for (int c = 0; c < 2; c++) { telemetry.inPeak[c].store(pi[c], std::memory_order_relaxed); telemetry.outPeak[c].store(po[c], std::memory_order_relaxed); }
        for (int i = 0; i < kModuleCount; i++) if (mods[i]) telemetry.gr[i].store(wrap[i].mix > 0 ? (float)mods[i]->gainReductionDb() : 0.f, std::memory_order_relaxed);
        for (int b = 0; b < 4; b++) telemetry.bandGr[b].store(wrap[mMultiband].mix > 0 ? (float)mb.bandReductionDb(b) : 0.f, std::memory_order_relaxed);
        { const bool on = wrap[mVocal].mix > 0; const VocalMeters& v = voc.meters; const double m[4] = {v.deEss, v.plosive, v.comp, v.breath}; for (int k = 0; k < 4; k++) telemetry.vocalGr[k].store(on ? (float)m[k] : 0.f, std::memory_order_relaxed); }
        telemetry.choirHz.store(wrap[mChoir].mix > 0 ? (float)cho.trackedHz() : 0.f, std::memory_order_relaxed); telemetry.vu.store((float)(0.5 * linToDb(vu) + 3.0103), std::memory_order_relaxed); const double c = corr.value(); telemetry.correlation.store((float)c, std::memory_order_relaxed);
        negTime = c < -0.1 ? std::min(negTime + frames / sr, 5.0) : std::max(0.0, negTime - 2 * frames / sr); telemetry.phaseWarning.store(negTime > 1 ? 1 : 0, std::memory_order_relaxed);
        telemetry.matchDb.store((float)match, std::memory_order_relaxed);
    }
private:
    struct Wrap { FixedDelay dry[2]; double mix = 0; int warm = 0; bool running = false; };
    static uint64_t pack(const int* o) { uint64_t p = 0; for (int i = 0; i < kMovable; i++) p |= (uint64_t)o[i] << (4 * i); return p; }
    static void unpack(uint64_t p, int* o) { for (int i = 0; i < kMovable; i++) o[i] = (int)((p >> (4 * i)) & 15); }
    void applyStructure() {
        for (int i = 0; i < kModuleCount; i++) if (mods[i]) { const int l = mods[i]->latency(quality); mods[i]->reset(); for (auto& d : wrap[i].dry) { d.reset(); d.setDelay(l); } const bool on = getParameter(onAddress(i)) > 0.5; wrap[i].mix = on; wrap[i].running = on; wrap[i].warm = 0; }
        const int lat = latencyFrames(quality); for (auto& d : dry) { d.reset(); d.setDelay(lat); } settle = lat;
        for (auto* s : {&inG, &outG, &mono, &bl, &br}) s->reset(); for (int c = 0; c < 2; c++) dx[c] = dy[c] = 0; for (auto& a : sendRing) for (double& v : a) v = 0;
    }
    void runModule(int id, double* L, double* R, int n) {
        Wrap& w = wrap[id]; const bool on = val[onAddress(id)].load(std::memory_order_relaxed) > 0.5; const int lat = mods[id]->latency(quality);
        if (on && !w.running) { mods[id]->reset(); w.running = true; w.warm = 2 * lat + 1; }
        double dl[kSlice], dr[kSlice]; for (int i = 0; i < n; i++) { dl[i] = w.dry[0].tick(L[i]); dr[i] = w.dry[1].tick(R[i]); }
        if (w.running) {
            double p[80]; for (int k = 0; k < 80; k++) p[k] = val[id * 100 + k].load(std::memory_order_relaxed);
            if (id == mLimiter) p[Limiter::Lookahead] = look;
            mods[id]->update(p, quality); mods[id]->process(L, R, n);
        }
        if (w.running && w.mix >= 1 && on) return;
        if (!w.running) { std::copy(dl, dl + n, L); std::copy(dr, dr + n, R); return; }          // bypassed: bit-exact, correctly delayed, no CPU
        const double st = 1 / (0.01 * sr);
        for (int i = 0; i < n; i++) { if (w.warm > 0) w.warm--; else w.mix = clampd(w.mix + (on ? st : -st), 0, 1); L[i] = dl[i] + (L[i] - dl[i]) * w.mix; R[i] = dr[i] + (R[i] - dr[i]) * w.mix; }
        if (!on && w.mix <= 0) w.running = false;
    }
    void peakOf(int id, const double* L, const double* R, int n) { const float k = (float)std::exp(-n / (0.25 * sr)); float a = telemetry.modPeak[id][0].load(std::memory_order_relaxed) * k, b = telemetry.modPeak[id][1].load(std::memory_order_relaxed) * k; if (wrap[id].mix > 0) for (int i = 0; i < n; i++) { a = std::max(a, (float)std::fabs(L[i])); b = std::max(b, (float)std::fabs(R[i])); } telemetry.modPeak[id][0].store(a, std::memory_order_relaxed); telemetry.modPeak[id][1].store(b, std::memory_order_relaxed); }
    void slice(const float* il, const float* ir, float* ol, float* orr, int n, float* pi, float* po) {
        // structural changes (order, quality, look-ahead) happen inside a short fade
        const uint64_t oq = orderReq.load(std::memory_order_relaxed); const int q = (int)getParameter(gQuality); const double lk = getParameter(mLimiter * 100 + Limiter::Lookahead);
        const bool change = oq != pack(order) || q != quality || lk != look;
        if (change && master <= 0) { unpack(oq, order); quality = q; look = lk; applyStructure(); }
        double L[kSlice], R[kSlice], dl[kSlice], dr[kSlice];
        const double* P = nullptr; (void)P; auto v = [&](int a) { return val[a].load(std::memory_order_relaxed); };
        inG.set(dbToLin(v(0))); const double b = v(1); bl.set(b > 0 ? 1 - b : 1); br.set(b < 0 ? 1 + b : 1); const bool dc = v(2) > 0.5; mono.set(v(3)); outG.set(dbToLin(v(gOutput)));
        for (int i = 0; i < n; i++) { double l = il[i], r = ir ? ir[i] : l; if (!std::isfinite(l)) l = 0; if (!std::isfinite(r)) r = 0; l = clampd(l, -64, 64); r = clampd(r, -64, 64);
            pi[0] = std::max(pi[0], (float)std::fabs(l)); pi[1] = std::max(pi[1], (float)std::fabs(r)); L[i] = l; R[i] = r; dl[i] = dry[0].tick(l); dr[i] = dry[1].tick(r); }
        mIn.process(L, R, n);
        const bool hbT = hostBypass.load(std::memory_order_relaxed), cmp = v(gCompare) > 0.5;
        for (int i = 0; i < n; i++) { double l = L[i], r = R[i]; if (dc) { const double a = l - dx[0] + dcA * dy[0], c = r - dx[1] + dcA * dy[1]; dx[0] = l; dx[1] = r; dy[0] = a; dy[1] = c; l = a; r = c; } else { dx[0] = l; dx[1] = r; dy[0] = l; dy[1] = r; }
            const double g = inG.next(), m = mono.next(), mid = 0.5 * (l + r); l += (mid - l) * m; r += (mid - r) * m; L[i] = l * g * bl.next(); R[i] = r * g * br.next(); }
        // Sends reach the reverb 32 frames late wherever it sits in the order, so moving modules never changes the timing.
        double sv[2][kSlice] = {}, sc[2][kSlice] = {}, ex[2][kSlice]; for (int c = 0; c < 2; c++) for (int i = 0; i < n; i++) ex[c][i] = sendRing[c][(sendPos + i) & (2 * kSlice - 1)]; voc.sendL = sv[0]; voc.sendR = sv[1]; cho.sendL = sc[0]; cho.sendR = sc[1]; rev.extL = ex[0]; rev.extR = ex[1];
        for (int i = 0; i < kMovable; i++) { runModule(order[i], L, R, n); peakOf(order[i], L, R, n); }
        for (int c = 0; c < 2; c++) for (int i = 0; i < n; i++) sendRing[c][(sendPos + i + kSlice) & (2 * kSlice - 1)] = sv[c][i] * wrap[mVocal].mix + sc[c][i] * wrap[mChoir].mix; sendPos = (sendPos + n) & (2 * kSlice - 1);
        for (int i = 0; i < n; i++) { const double g = outG.next(); L[i] *= g; R[i] *= g; }
        runModule(mLimiter, L, R, n); peakOf(mLimiter, L, R, n);
        bool bad = false; for (int i = 0; i < n; i++) if (!std::isfinite(L[i] + R[i])) bad = true;
        if (bad) { applyStructure(); telemetry.recoveries.fetch_add(1, std::memory_order_relaxed); std::fill(L, L + n, 0.0); std::fill(R, R + n, 0.0); }
        mOut.process(L, R, n); corr.process(L, R, n);
        // matched A/B: the untouched input, delayed by the rack latency, raised or lowered to the processed loudness
        if (!cmp) { const double a = mIn.shortTerm.load(std::memory_order_relaxed), c = mOut.shortTerm.load(std::memory_order_relaxed); if (std::isfinite(a) && std::isfinite(c)) match = clampd(c - a, -24, 24); }
        cmpG.set(dbToLin(match)); const double fs = 1 / (0.008 * sr), av = onePole(0.3, sr);
        for (int i = 0; i < n; i++) {
            if (settle > 0) settle--; else master = clampd(master + (change ? -fs : fs), 0, 1); if (change && settle > 0) master = 0;
            cm = clampd(cm + (cmp ? fs : -fs), 0, 1); hb = clampd(hb + (hbT ? fs : -fs), 0, 1); const double mg = cmpG.next();
            double l = L[i] + (dl[i] * mg - L[i]) * cm, r = R[i] + (dr[i] * mg - R[i]) * cm;
            if (hb >= 1) { l = dl[i]; r = dr[i]; } else { l += (dl[i] - l) * hb; r += (dr[i] - r) * hb; }   // full bypass is the input itself, no arithmetic
            l *= master; r *= master;
            vu += (0.5 * (l * l + r * r) - vu) * av;
            if ((++scopeSkip & 7) == 0) { const uint32_t k = telemetry.scopePos.load(std::memory_order_relaxed); telemetry.scope[0][k & (Telemetry::kScope - 1)].store((float)l, std::memory_order_relaxed); telemetry.scope[1][k & (Telemetry::kScope - 1)].store((float)r, std::memory_order_relaxed); telemetry.scopePos.store(k + 1, std::memory_order_relaxed); }
            if (orr) { ol[i] = (float)l; orr[i] = (float)r; } else ol[i] = (float)(0.5 * (l + r));
            po[0] = std::max(po[0], (float)std::fabs(l)); po[1] = std::max(po[1], (float)std::fabs(r));
        }
    }
    double sr = 48000, dcA = 0, dx[2] = {}, dy[2] = {}, master = 1, cm = 0, hb = 0, match = 0, vu = 0, look = 3, negTime = 0, sendRing[2][2 * kSlice] = {}; int sendPos = 0, scopeSkip = 0, quality = 1, settle = 0, order[kMovable], slot[kAddresses]; bool ready = false;
    std::atomic<double> val[kAddresses]; std::atomic<uint64_t> orderReq{0}; std::atomic<bool> hostBypass{false};
    Equaliser eq; Compressor comp; VariMu vmu; Multiband mb; Heat heat; Transient trans; Smash smash; Clipper clip; StereoField st; Limiter lim; Reverb rev; Vocal voc; Choir cho;
    Module* mods[kModuleCount] = {nullptr, &eq, &comp, &vmu, &mb, &heat, &trans, &smash, &clip, &st, &lim, nullptr, &rev, &voc, &cho};
    Wrap wrap[kModuleCount]; FixedDelay dry[2]; LoudnessMeter mIn, mOut; Correlation corr; Smooth inG, outG, mono, bl, br, cmpG;
};
} // namespace vm
