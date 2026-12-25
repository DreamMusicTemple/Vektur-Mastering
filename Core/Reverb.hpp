// The reverb module: input -> pre-delay -> diffusion -> engine, plus early reflections, shimmer / frequency-shift loop and feedback loop.
#pragma once
#include "ReverbEngines.hpp"
#include "Saturation.hpp"
namespace vm {
class Reverb : public Module {
public:
    enum { Algorithm, QualityP, Routing, Mix, PreDelay, Decay, Size, Diffusion, Density, Damping, DampFreq, Early, Late, Balance, ModDepth, ModRate, Width, Low, High, Feedback, Freeze, Pitch, ShimmerAmt, ShiftHz, LowCut, Source };
    const double *extL = nullptr, *extR = nullptr;      // vocal and choir sends, supplied by the rack
    void prepare(double s) override {
        sr = (float)s; arena.prepare((size_t)(s * 17) + 90000); spectral.prepare(sr); inter.prepare(s); for (auto* x : {&srcS, &mixS, &dryS, &eG, &lG, &wS}) x->prepare(s, 0.02); algo = quality = -1; state = Clear; clearPos = 0; gate = 0; fresh = true; }
    void reset() override { state = Clear; clearPos = 0; gate = 0; fresh = true; }      // buffers are cleared a little per slice, so a reset never spikes the CPU
    template <class F> static double tail(F&& v) { const int a = (int)v(Algorithm); const RvAlgo& al = kRvAlgos[(int)clampd(a, 0, kRvCount - 1)]; if (v(Freeze) > 0.5 || al.mode == rmInfinite || al.mode == rmHold || al.mode == rgFreeze || al.mode == rsFreeze || al.engine == eInterstellar) return 60;
        return std::min(60.0, v(PreDelay) * 0.001 + v(Decay) * std::max(1.0, std::max(v(Low), v(High))) * (1 + 4 * v(Feedback) + 2 * v(ShimmerAmt)) + 0.5); }
    void update(const double* p, int) override {
        wantAlgo = (int)clampd(p[Algorithm], 0, kRvCount - 1); wantQ = (int)clampd(p[QualityP], 0, 3); send = p[Routing] > 0.5;
        const float k = fresh ? 1.f : 1 - std::exp(-(float)kSlice / (0.05f * sr)); auto to = [&](float& v, double t) { v += ((float)t - v) * k; if (std::fabs((float)t - v) < 1e-5f * std::max(1.f, std::fabs((float)t))) v = (float)t; };
        to(lnDecay, std::log(p[Decay])); c.decay = std::exp(lnDecay); to(c.size, p[Size]); to(c.diffusion, p[Diffusion]); to(c.density, p[Density]); to(c.damping, p[Damping]); to(c.dampHz, p[DampFreq]); to(c.low, p[Low]); to(c.high, p[High]); to(c.modDepth, p[ModDepth]); to(c.modRate, p[ModRate]); to(c.feedback, p[Feedback]); to(c.shimmer, p[ShimmerAmt]);
        c.pitch = (float)p[Pitch]; c.freeze = p[Freeze] > 0.5; c.width = (float)p[Width]; shiftHz = (float)p[ShiftHz]; pre = (float)p[PreDelay]; lowCut.highpass(p[LowCut], 0.707, sr); fresh = false;
        const double b = p[Balance]; mixS.set(p[Mix]); srcS.set(p[Source] > 0.5 ? 0 : 1); dryS.set(send || p[Source] > 0.5 ? 1 : 1 - p[Mix]); eG.set(p[Early] * std::min(1.0, 1 - b)); lG.set(p[Late] * std::min(1.0, 1 + b)); wS.set(p[Width]);
    }
    void process(double* L, double* R, int n) override {
        float in[2][kSlice], wet[2][kSlice] = {}; c.inPeak = std::max(c.inPeak * std::exp(-(float)n / (0.05f * sr)), 0.f);
        for (int i = 0; i < n; i++) { const double a = srcS.next(); in[0][i] = (float)cut[0].tick(lowCut, L[i] * a + (extL ? extL[i] : 0)); in[1][i] = (float)cut[1].tick(lowCut, R[i] * a + (extR ? extR[i] : 0)); c.inPeak = std::max({c.inPeak, std::fabs(in[0][i]), std::fabs(in[1][i])}); }
        // changing algorithm or quality: fade the tail out, clear memory over several slices, start the new engine, fade in
        if (state == Run && (wantAlgo != algo || wantQ != quality)) { gateT = 0; if (gate <= 0) { state = Clear; clearPos = 0; } } else if (state == Run) gateT = 1;
        if (state == Clear) { const size_t end = std::min(arena.mem.size(), clearPos + 16384), used = algo < 0 ? arena.mem.size() : std::min(arena.mem.size(), arena.high + 8); std::fill(arena.mem.begin() + (long)clearPos, arena.mem.begin() + (long)end, 0.f); clearPos = end; if (clearPos >= used) start(); }
        else wetPath(in, wet, n);
        const float gs = 1 / (0.02f * sr); for (int i = 0; i < n; i++) { gate = clampd(gate + (gateT > gate ? gs : -gs), std::min(gate, gateT), std::max(gate, gateT)); const double g = gate * trim * mixS.next(), d = dryS.next(); L[i] = L[i] * d + wet[0][i] * g; R[i] = R[i] * d + wet[1][i] * g; }
    }
    double gainReductionDb() const override { return state == Run && eng ? std::max(0.0, -linToDb(eng->guard())) : 0; }   // how hard the build-up guard is working
    size_t memoryUsed() const { return arena.high; } bool memoryOverflow() const { return overflowed; }
private:
    enum State { Clear, Run };
    void start() {
        algo = wantAlgo; quality = wantQ; const RvAlgo& a = kRvAlgos[algo]; al = &a; arena.begin(); arena.high = 0;
        for (int s = 0; s < 2; s++) { preR[s].init(arena, (int)(0.52f * sr) + 80); erR[s].init(arena, (int)(0.46f * sr) + 80); fbR[s].init(arena, (int)(0.9f * sr) + 80); post[s].init(arena, (int)(0.03f * sr) + 80);
            static constexpr float t[4] = {2.3f, 3.9f, 6.1f, 9.7f}; for (int k = 0; k < 4; k++) dif[s][k].init(arena, (int)(t[k] * (s ? 1.087f : 1.f) * 0.001f * sr));
            const int ip = quality == 0 ? 0 : quality == 3 ? 2 : 1, heads = quality >= 2 ? 4 : 2; const bool rev = a.shift == shReverse;
            const float ms = rev ? 260 : quality >= 2 ? 120 : 90; sh[s][0].init(arena, sr, s ? ms * 1.07f : ms, heads, rev, ip); if (a.shift == shDual || a.shift == shOctave) sh[s][1].init(arena, sr, s ? 79 : 71, heads, false, ip);
            fs[s].reset(); os[s].reset(); erLp[s] = erLp2[s] = 0; fbHp[s].reset(); drift[s].reset(); cut[s].reset(); }
        eng = a.engine == eRoom ? (RvEngine*)&room : a.engine == ePlate ? (RvEngine*)&ring : a.engine == eSpring ? (RvEngine*)&spring : a.engine == eBurst ? (RvEngine*)&burst : a.engine == eGrain ? (RvEngine*)&grain : a.engine == eSpectral ? (RvEngine*)&spectral : (RvEngine*)&inter;
        eng->init(arena, sr, a, quality); overflowed = overflowed || arena.overflow; preCur = std::max(kSlice + 4.f, std::round(pre * 0.001f * sr)); preFade = 1; erSize = -1; erFade = 1; erBank = 0; trim = dbToLin(a.trim); fbc.highpass(140, 0.7, sr); postPh = 0; state = Run; gate = 0; gateT = 1; inGate = 0;
    }
    /// Early reflections from the image-source model of a box room: arrival time, level, wall loss and direction for each echo.
    void drawRoom(int bank, float size) {
        const float dim[3] = {al->w * size, al->l * size, al->h * size}, src[3] = {dim[0] * 0.41f, dim[1] * 0.32f, dim[2] * 0.45f}, ear[3] = {dim[0] * 0.55f, dim[1] * 0.67f, dim[2] * 0.42f}; T all[343]; int m = 0; const float direct = std::sqrt((src[0] - ear[0]) * (src[0] - ear[0]) + (src[1] - ear[1]) * (src[1] - ear[1]) + (src[2] - ear[2]) * (src[2] - ear[2]));
        for (int x = -3; x <= 3; x++) for (int y = -3; y <= 3; y++) for (int z = -3; z <= 3; z++) { const int o = std::abs(x) + std::abs(y) + std::abs(z); if (!o || o > 4) continue; const int q[3] = {x, y, z}; float v[3], d2 = 0; for (int a = 0; a < 3; a++) { const float im = q[a] & 1 ? (float)(q[a] + 1) * dim[a] - src[a] : (float)q[a] * dim[a] + src[a]; v[a] = im - ear[a]; d2 += v[a] * v[a]; }
            const float d = std::sqrt(d2), t = (d - direct) / 343.f, sp = std::min(0.45f, 0.09f * dim[0]) * v[0] / d / 343.f; if (t > 0.44f || t < 0.0016f) continue; const float g = std::pow(al->wall, (float)o) * direct / d, pan = 0.5f + 0.5f * v[0] / std::max(0.1f, std::sqrt(v[0] * v[0] + v[1] * v[1])); all[m++] = {(int)((t + sp) * sr) + kSlice + 1, (int)((t - sp) * sr) + kSlice + 1, g * std::sqrt(1 - pan), g * std::sqrt(pan), o > 2, (x + y + z) & 1}; }
        const int keep = std::min(m, quality == 0 ? 14 : quality == 1 ? 26 : kTaps); std::partial_sort(all, all + keep, all + m, [](const T& a, const T& b) { return a.d < b.d; }); float e = 1e-9f; for (int i = 0; i < keep; i++) e += all[i].l * all[i].l + all[i].r * all[i].r; const float nr = 1.f / std::sqrt(e * 0.5f); for (int i = 0; i < keep; i++) { erT[bank][i] = all[i]; erT[bank][i].l *= nr * (all[i].odd ? -1.f : 1.f); erT[bank][i].r *= nr * (all[i].odd ? -1.f : 1.f); } erN[bank] = keep; }
    void early(int bank, float o[2][2][kSlice], int n) const { for (int k = 0; k < erN[bank]; k++) { const T& t = erT[bank][k]; float a[kSlice], b[kSlice]; at(erR[0], t.d, a, n); at(erR[1], t.d2, b, n); const int g = t.dark; for (int i = 0; i < n; i++) { o[g][0][i] += t.l * a[i]; o[g][1][i] += t.r * b[i]; } } }
    static void at(const Ring& r, int d, float* o, int n) { int p = r.w - n - d + kSlice + 1; if (p < 0) p += r.len; const int k = std::min(n, r.len - p); std::memcpy(o, r.b + p, sizeof(float) * (size_t)k); if (n > k) std::memcpy(o + k, r.b, sizeof(float) * (size_t)(n - k)); }
    void wetPath(float in[2][kSlice], float wet[2][kSlice], int n) {
        // loop returns (feedback and shimmer), a fixed distance back so the sound does not depend on the host's buffer size
        const float fbD = clampd(al->fbMs * 0.001f * (0.5f + 0.5f * c.size) * sr, kSlice + 6, fbR[0].len - 8); float x[2][kSlice], pd[2][kSlice], late[2][kSlice]; const float ig = 1 / (0.025f * sr);      // input fades in after a switch: no step into empty delays
        for (int s = 0; s < 2; s++) { fbCur[s] = fbCur[s] > kSlice ? fbCur[s] + (fbD - fbCur[s]) * 0.01f : fbD; float t[kSlice]; fbR[s].read(t, n, std::round(fbCur[s]), std::round(fbCur[s]), 0); const float* self = in[s]; for (int i = 0; i < n; i++) x[s][i] = self[i] * std::min(1.f, inGate + ig * (float)i) + t[i]; preR[s].write(x[s], n); }
        inGate = std::min(1.f, inGate + ig * (float)n);
        const float want = std::max((float)kSlice + 4, std::round(pre * 0.001f * sr) + kSlice + 4); if (preFade >= 1 && want != preCur) { preNext = want; preFade = 0; }
        const float fs0 = preFade, df = (float)n / (0.03f * sr); for (int s = 0; s < 2; s++) { at(preR[s], (int)preCur - kSlice - 4 + kSlice + 1, pd[s], n); if (preFade < 1) { float t[kSlice]; at(preR[s], (int)preNext - kSlice - 4 + kSlice + 1, t, n); for (int i = 0; i < n; i++) { const float w = std::min(1.f, fs0 + df * (float)i / (float)n); pd[s][i] += (t[i] - pd[s][i]) * w; } } }
        if (preFade < 1) { preFade += df; if (preFade >= 1) { preFade = 1; preCur = preNext; } }
        float e[2][2][kSlice] = {}; const bool runEarly = eG.y > 1e-5 || eG.t > 1e-5; for (int s = 0; s < 2; s++) erR[s].write(pd[s], n);
        if (runEarly) { if (std::fabs(c.size - erSize) > 0.002f * c.size && erFade >= 1) { const bool jump = erSize < 0; erBank ^= 1; drawRoom(erBank, c.size); erSize = c.size; erFade = jump ? 1 : 0; }
            early(erBank, e, n); if (erFade < 1) { float o[2][2][kSlice] = {}; early(erBank ^ 1, o, n); const float d2 = (float)n / (0.04f * sr); for (int g = 0; g < 2; g++) for (int s = 0; s < 2; s++) for (int i = 0; i < n; i++) { const float w = std::min(1.f, erFade + d2 * (float)i / (float)n); e[g][s][i] = e[g][s][i] * w + o[g][s][i] * (1 - w); } erFade = std::min(1.f, erFade + d2); } }
        for (int s = 0; s < 2; s++) for (int k = 0; k < 4; k++) dif[s][k].process(pd[s], n, (k < 2 ? 0.72f : 0.6f) * c.diffusion);
        eng->process(c, pd[0], pd[1], late[0], late[1], n);
        // shimmer / frequency shift, then feedback; one hertz of drift in the loop keeps single notes from ringing on
        const int oq = quality <= 1 ? kEco : quality == 2 ? kStudio : kUltra; const bool own = al->mode == rsHarmonic || al->engine == eInterstellar, loops = c.feedback > 1e-4f || (c.shimmer > 1e-4f && !own); idle = loops ? 0 : idle + n;
        if (idle < (int)sr) for (int s = 0; s < 2; s++) { float up[kSlice] = {}, t[kSlice]; if (c.shimmer > 1e-4f && !own) { switch (al->shift) {
                case shFreq: for (int i = 0; i < n; i++) up[i] = fs[s].tick(late[s][i], s ? shiftHz * 1.01 : shiftHz, sr); break;
                case shDual: sh[s][0].process(late[s], up, n, 12); sh[s][1].process(late[s], t, n, c.pitch); for (int i = 0; i < n; i++) up[i] = 0.75f * (up[i] + t[i]); break;
                case shOctave: sh[s][0].process(late[s], up, n, 12); sh[s][1].process(late[s], t, n, -12); for (int i = 0; i < n; i++) up[i] = up[i] + 0.35f * t[i]; break;
                case shFifth: sh[s][0].process(late[s], up, n, 7); break;
                default: sh[s][0].process(late[s], up, n, c.pitch); } }
            const float fg = (al->mode == rsFeedback ? 0 : al->engine == eSpring ? 0.24f : 0.62f) * c.feedback, sg = 0.85f * c.shimmer; float o[kSlice];
            for (int i = 0; i < n; i++) { const float y = drift[s].tick(late[s][i], s ? 1.3 : -1.1, sr) * fg + up[i] * sg; o[i] = c.freeze ? 0 : (float)os[s].process(fbHp[s].tick(fbc, y), oq, [](double v) { return v / std::sqrt(1 + 0.3 * v * v); }); } fbR[s].write(o, n); }
        else for (int s = 0; s < 2; s++) { float z[kSlice] = {}; fbR[s].write(z, n); }
        if (al->engine == eBurst && c.modDepth > 0.001f) { postPh += (0.05f + c.modRate) * (float)n / sr; postPh -= std::floor(postPh); for (int s = 0; s < 2; s++) { const float d = 40 + c.modDepth * 0.004f * sr * (1 + std::sin(6.2831853f * (postPh + 0.25f * (float)s))); if (postCur[s] < 1) postCur[s] = d; float t[kSlice]; post[s].read(t, n, postCur[s], d, 1); post[s].write(late[s], n); postCur[s] = d; std::copy(t, t + n, late[s]); } }
        const float a1 = (float)onePole(1 / (2 * kPi * 9000), sr), a2 = (float)onePole(1 / (2 * kPi * 4500), sr);
        for (int i = 0; i < n; i++) { const float g = (float)eG.next(), h = (float)lG.next(), w = (float)wS.next(); float y[2]; for (int s = 0; s < 2; s++) { erLp[s] += a1 * (e[0][s][i] - erLp[s]); erLp2[s] += a2 * (e[1][s][i] - erLp2[s]); y[s] = (erLp[s] + erLp2[s]) * g + late[s][i] * h; } const float m = 0.5f * (y[0] + y[1]), d = 0.5f * (y[0] - y[1]) * w; wet[0][i] = m + d; wet[1][i] = m - d; }
    }
    static constexpr int kTaps = 40; struct T { int d, d2; float l, r; int dark, odd; };      // separate arrival times for the left and right microphone
    float sr = 48000, inGate = 0, lnDecay = 0, pre = 0, shiftHz = 0, preCur = 40, preNext = 40, preFade = 1, erSize = -1, erFade = 1, erLp[2], erLp2[2], fbCur[2] = {}, postPh = 0, postCur[2] = {}; double gate = 0, gateT = 1, trim = 1;
    int algo = -1, quality = -1, wantAlgo = 5, wantQ = 1, erBank = 0, erN[2] = {}, idle = 1 << 30; T erT[2][kTaps]; bool send = false, fresh = true, overflowed = false; State state = Clear; size_t clearPos = 0; const RvAlgo* al = &kRvAlgos[5];
    Arena arena; RvControls c; RvEngine* eng = nullptr; RoomEngine room; RingEngine ring; SpringEngine spring; BurstEngine burst; GrainEngine grain; SpectralEngine spectral; InterstellarReverb inter;
    Ring preR[2], erR[2], fbR[2], post[2]; Diffuser dif[2][4]; GrainShifter sh[2][2]; FreqShifter fs[2], drift[2]; Oversampler os[2]; SvfCoef lowCut, fbc; SvfState cut[2], fbHp[2]; Smooth srcS, mixS, dryS, eG, lG, wS;
};
} // namespace vm
