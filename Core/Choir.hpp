// Choir: up to 16 singers rebuilt from one voice, live.
//   1. Pitch tracker finds the fundamental (normalised autocorrelation, about every 5 ms).
//   2. Pulse marker finds each vocal-fold pulse in the recording.
//   3. Every singer re-sings the part by overlapping two-period grains at new pulse times. Pitch comes from the spacing, the vowel from the grain,
//      so a voice moved by a third still sounds like a person, and vocal-tract size (formant) is a separate control.
// Each singer has its own timing, drift, vibrato, tract size, tone, level and position. This is not a chorus effect: nothing is a detuned copy.
#pragma once
#include "Common.hpp"
#include "ReverbCommon.hpp"
namespace vm {
struct ChoirMode { const char* name; float voices, pitchVar, timing, formantVar, vibrato, vibRate, formant; int character, harmony; float intensity, tune, breath, blur, width, send; int layout; };      // layout 0 like the lead, 1 women and men, 2 children and women
//                                               voices cents ms  fmt  vib  rate shift char harm int  tune  brth blur width send layout
inline const ChoirMode kChoirModes[] = {
    {"Choir",           8, 14, 32, 1.4f, .35f, 5.4f, 0,    0, 0, .7f, .15f, .06f, .15f, .9f, .25f, 1},
    {"Gospel",         10, 16, 38, 1.2f, .55f, 5.8f, -.3f, 2, 8, .9f, .25f, .04f, .08f, .9f, .25f, 1},
    {"Classical",      12, 11, 30, 1.8f, .5f, 5.2f, 0,     0, 9, .8f, .3f, .03f, .15f, .95f, .35f, 1},
    {"Cathedral",      14, 13, 48, 1.8f, .4f, 5.0f, 0,     1, 9, .7f, .3f, .1f, .45f, 1, .7f, 1},
    {"Ensemble",        6, 12, 26, 1, .3f, 5.5f, 0,        0, 0, .7f, .1f, .03f, .05f, .8f, .15f, 0},
    {"Double",          2, 9, 22, .5f, .1f, 5.4f, 0,       0, 0, .7f, 0, 0, 0, .8f, .05f, 0},
    {"Octave",          4, 9, 24, .8f, .2f, 5.4f, 0,       0, 6, .9f, .2f, 0, .05f, .7f, .15f, 0},
    {"Harmony",         4, 8, 24, .8f, .2f, 5.4f, 0,       0, 7, 1, .3f, 0, .05f, .7f, .15f, 0},
    {"Whisper",         6, 20, 50, 1.6f, 0, 5, 0,          3, 0, .7f, 0, 1, .2f, 1, .3f, 0},
    {"Air Choir",      10, 13, 44, 1.6f, .3f, 5.0f, .5f,   3, 0, .7f, .2f, .45f, .4f, 1, .45f, 2},
    {"Synthetic Choir", 8, 6, 16, 0, 0, 5, 0,              7, 9, 1, 1, 0, .25f, 1, .3f, 0},
    {"Cinematic Choir",16, 16, 60, 2.2f, .45f, 5.1f, 0,    2, 6, .9f, .3f, .08f, .5f, 1, .6f, 1},
};
constexpr int kChoirModeCount = (int)(sizeof(kChoirModes) / sizeof(kChoirModes[0]));
inline const char* kChoirCharacters = "Natural|Soft|Powerful|Airy|Dark|Bright|Ethereal|Synthetic";
inline const char* kChoirHarmonies = "Unison|Third Up|Third Down|Fifth Up|Octave Up|Octave Down|Octaves|Third and Fifth|Gospel Triad|Four-Part|Custom";
inline const char* kChoirScales = "Chromatic|Major|Minor|Harmonic Minor|Dorian|Phrygian|Lydian|Mixolydian|Locrian|Major Pentatonic|Minor Pentatonic";

/// Scale arithmetic. Notes are MIDI numbers; steps count scale degrees.
struct Scale {
    int n = 12, deg[12] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}, key = 0;
    void set(int scale, int k) { static constexpr int T[11][13] = {{12, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}, {7, 0, 2, 4, 5, 7, 9, 11}, {7, 0, 2, 3, 5, 7, 8, 10}, {7, 0, 2, 3, 5, 7, 8, 11}, {7, 0, 2, 3, 5, 7, 9, 10}, {7, 0, 1, 3, 5, 7, 8, 10}, {7, 0, 2, 4, 6, 7, 9, 11}, {7, 0, 2, 4, 5, 7, 9, 10}, {7, 0, 1, 3, 5, 6, 8, 10}, {5, 0, 2, 4, 7, 9}, {5, 0, 3, 5, 7, 10}}; n = T[scale][0]; for (int i = 0; i < n; i++) deg[i] = T[scale][i + 1]; key = k; }
    int note(int index) const { const int o = (int)std::floor((double)index / n); return key + 12 * o + deg[index - o * n]; }
    int nearest(double midi) const { int best = 0; double bd = 1e9; const int o = (int)std::floor((midi - key) / 12); for (int i = (o - 1) * n; i < (o + 2) * n; i++) { const double d = std::fabs(note(i) - midi); if (d < bd - 1e-9) { bd = d; best = i; } } return best; }
};
/// Interval of each harmony part. First number: scale steps in a seven-note scale; second: semitones when the scale is Chromatic.
struct Part { int steps, semis; };
inline int harmonyParts(int preset, const int* custom, Part* out) {
    static constexpr Part P[10][4] = {{}, {{2, 4}}, {{-2, -3}}, {{4, 7}}, {{7, 12}}, {{-7, -12}}, {{7, 12}, {-7, -12}}, {{2, 4}, {4, 7}}, {{2, 4}, {4, 7}, {-3, -5}}, {{2, 4}, {-3, -5}, {-7, -12}, {4, 7}}}; static constexpr int N[10] = {0, 1, 1, 1, 1, 1, 2, 2, 3, 4};
    if (preset < 10) { for (int i = 0; i < N[preset]; i++) out[i] = P[preset][i]; return N[preset]; }
    int n = 0; for (int i = 0; i < 4; i++) if (custom[i]) out[n++] = {custom[i], custom[i]}; return n; }

class PitchTracker {
public:
    double hz = 0, clarity = 0, level = 0; bool voiced = false;
    void prepare(double s) { sr = s; D = std::max(1, (int)std::lround(s / 12000)); rate = s / D; lp.lowpass(1900, 0.5412, s); lp2.lowpass(1900, 1.3066, s); minLag = (int)(rate / 1100); maxLag = (int)(rate / 62); win = (int)(rate * 0.028); hop = std::max(1, (int)(rate * 0.005)); buf.assign(4096, 0); reset(); }
    void reset() { std::fill(buf.begin(), buf.end(), 0.f); w = 0; c = 0; h = 0; hz = clarity = level = 0; voiced = false; a.reset(); b.reset(); miss = 0; last = 0; }
    /// Returns the low-passed signal, which the pulse marker also uses.
    double tick(double x) { const double y = b.tick(lp2, a.tick(lp, x)); if (++c >= D) { c = 0; buf[(size_t)(w++ & 4095)] = (float)y; if (++h >= hop) { h = 0; analyse(); } } return y; }
private:
    void analyse() {
        const int n = win + maxLag + 2; float x[1024]; for (int i = 0; i < n; i++) x[i] = buf[(size_t)((w - n + i) & 4095)]; float e = 1e-12f; for (int i = 0; i < n; i++) e += x[i] * x[i]; level = 10 * std::log10(e / (float)n);
        if (level < -58) { drop(); return; }
        // window ends at the newest sample; normalised difference keeps the peak near 1 whatever the loudness does
        const float* p = x + maxLag + 2; float m0 = 0; for (int i = 0; i < win; i++) m0 += p[i] * p[i]; float ml = 0; const int l0 = minLag - 4; for (int i = 0; i < win; i++) { const float v = p[i - l0]; ml += v * v; }
        float r[260]; for (int l = l0; l <= maxLag; l++) { if (l > l0) ml += p[-l] * p[-l] - p[win - l] * p[win - l]; r[l] = 2 * dot(p, p - l, win) / (m0 + ml + 1e-9f); }
        // Peak height between samples: at 800 Hz a period is only 15 samples, and the sampled peak alone would look too low.
        auto peak = [&](int l, double* at) { const double u = r[l - 1], v = r[l], z = r[l + 1], den = u - 2 * v + z, fr = std::fabs(den) > 1e-9 ? clampd(0.5 * (u - z) / den, -0.5, 0.5) : 0; if (at) *at = l + fr; if (l + 3 > maxLag) return (float)(v - 0.25 * (u - z) * fr); const int b = fr < 0 ? l - 1 : l; const float x = (float)(fr < 0 ? fr + 1 : fr), m2 = x + 2, m1 = x + 1, p1 = x - 1, p2 = x - 2, p3 = x - 3;
            return -m1 * x * p1 * p2 * p3 / 120.f * r[b - 2] + m2 * x * p1 * p2 * p3 / 24.f * r[b - 1] - m2 * m1 * p1 * p2 * p3 / 12.f * r[b] + m2 * m1 * x * p2 * p3 / 12.f * r[b + 1] - m2 * m1 * x * p1 * p3 / 24.f * r[b + 2] + m2 * m1 * x * p1 * p2 / 120.f * r[b + 3]; };
        float top = 0, ht[260]; for (int l = minLag; l < maxLag; l++) { ht[l] = 0; if (r[l] > r[l - 1] && r[l] >= r[l + 1]) { ht[l] = peak(l, nullptr); top = std::max(top, ht[l]); } } int best = 0;
        for (int l = minLag; l < maxLag; l++) if (ht[l] > 0.96f * top) { best = l; break; }      // the shortest period that explains everything; a strong second harmonic alone does not
        if (voiced && last > 0) for (int l = std::max(minLag, (int)(rate / last * 0.92)); l <= std::min(maxLag - 1, (int)(rate / last * 1.08) + 1); l++) if (ht[l] > 0.93f * top && (!best || l < best * 1.4f)) { best = l; break; }      // stay on the current note if it still fits
        clarity = top; if (!best || top < (voiced ? 0.62f : 0.8f)) { drop(); return; }
        double lag = 0; peak(best, &lag);
        // the peak several periods out divides the interpolation error
        const int k = (int)(maxLag * 0.95 / lag); if (k >= 2) { const int g = (int)std::lround(lag * k); int q = g; for (int l = std::max(minLag, g - 2 - k / 4); l <= std::min(maxLag - 1, g + 2 + k / 4); l++) if (r[l] > r[q]) q = l; if (q > minLag && q < maxLag && r[q] > 0.8f * top && r[q] >= r[q - 1] && r[q] >= r[q + 1]) { const double u2 = r[q - 1], v2 = r[q], z2 = r[q + 1], d2 = u2 - 2 * v2 + z2; lag = (q + (std::fabs(d2) > 1e-9 ? 0.5 * (u2 - z2) / d2 : 0)) / k; } }
        const double f = rate / lag; if (voiced && last > 0 && std::fabs(std::log2(f / last)) > 0.4 && miss < 3) { miss++; return; }      // one stray octave jump is ignored; a repeated one is believed
        miss = 0; hz = last = f; voiced = true; }
    void drop() { if (voiced && ++miss < 3) return; voiced = false; miss = 0; }
    double sr = 48000, rate = 12000, last = 0; int D = 4, minLag = 11, maxLag = 193, win = 336, hop = 60, w = 0, c = 0, h = 0, miss = 0; std::vector<float> buf; SvfCoef lp, lp2; SvfState a, b;
};

class Choir : public Module {
public:
    static constexpr int kVoices = 16, kGrains = 10;
    enum { ModeP, Voices, PitchVar, Timing, FormantVar, Vibrato, VibRate, Formant, Character, CharAmount, Harmony, Custom1, ScaleP = Custom1 + 4, Key, Intensity, Tune, Breath, Blur, Width, Lead, Level, Send, QualityP, LowCut, VoiceLevel, VoicePan = VoiceLevel + kVoices, Count = VoicePan + kVoices };
    void prepare(double s) override { sr = s; tracker.prepare(s); size_t n = 1; while ((double)n < 0.4 * s) n <<= 1; ring.assign(n, 0.f); low.assign(n, 0.f); mask = (int64_t)n - 1; blurMem.assign((size_t)(0.09 * s) * 2 + 64, 0.f); for (auto* x : {&leadS, &levS, &sendS}) x->prepare(s, 0.03); reset(); }
    void reset() override {
        tracker.reset(); std::fill(ring.begin(), ring.end(), 0.f); std::fill(low.begin(), low.end(), 0.f); std::fill(blurMem.begin(), blurMem.end(), 0.f); now = 0; markN = 0; lastMark = 0; lastVoiced = false; noteIndex = 0; haveNote = false; voicedFor = 0; Rng32 r; r.s = 20261225; first = true; for (auto* x : {&leadS, &levS, &sendS}) x->reset(); for (auto& f : tone) for (auto& t : f) t.reset(); for (int& p : bp) p = 0; for (auto& c : cut) c.reset(); envB = 0;
        for (int i = 0; i < kVoices; i++) { Voice& v = voice[i]; v = Voice{}; v.rng.s = r.next() | 1; v.time = halton(i + 1, 2); v.formant = 2 * halton(i + 1, 3) - 1; v.rate = 0.88f + 0.24f * halton(i + 1, 5); v.phase = halton(i + 1, 7); v.offset = 2 * halton(i + 2, 5) - 1; v.toneC = halton(i + 3, 3); v.gain = i ? 0.8f + 0.35f * halton(i + 1, 11) : 1; }
    }
    void update(const double* p, int) override {
        std::copy(p, p + Count, P.begin()); nv = (int)clampd(p[Voices], 1, kVoices); mode = (int)clampd(p[ModeP], 0, kChoirModeCount - 1); scale.set((int)p[ScaleP], (int)p[Key]); int cu[4]; for (int i = 0; i < 4; i++) cu[i] = (int)p[Custom1 + i]; nParts = harmonyParts((int)p[Harmony], cu, parts);
        leadS.set(p[Lead] <= -59.5 ? 0 : dbToLin(p[Lead])); levS.set(dbToLin(p[Level])); sendS.set(p[Send]); lc.highpass(p[LowCut], 0.707, sr);
        //                       formant  low  mid  high breath time vib
        static constexpr float C[8][7] = {{0, 0, 0, 0, 0, 1, 1}, {.2f, 0, -2, -7, .12f, 1.1f, .7f}, {-.6f, 2, 5, 1.5f, 0, .85f, 1.25f}, {.3f, -4, -1, 7, .4f, 1.1f, .8f}, {-1.8f, 2.5f, -2, -10, 0, 1, .9f}, {1, -1.5f, 4, 5, 0, .95f, 1}, {.6f, -7, 0, 5, .3f, 1.5f, .6f}, {0, 0, 2, 3, 0, .5f, 0}}; const float* c = C[(int)p[Character]]; const float a = (float)p[CharAmount];
        chFormant = c[0] * a; chBreath = c[4] * a; chTime = 1 + (c[5] - 1) * a; chVib = 1 + (c[6] - 1) * a; synth = p[Character] > 6.5 ? a : 0; tc[0].lowshelf(260, 0.6, c[1] * a, sr); tc[1].bell(2700, 0.7, c[2] * a, sr); tc[2].highshelf(5200, 0.6, c[3] * a, sr); }
    void process(double* L, double* R, int n) override {
        if (sendL) { std::fill(sendL, sendL + n, 0.0); std::fill(sendR, sendR + n, 0.0); }
        for (int i = 0; i < n; i++) { const double m = cut[0].tick(lc, 0.5 * (L[i] + R[i])); const int64_t k = (now + i) & mask; ring[(size_t)k] = (float)m; low[(size_t)k] = (float)tracker.tick(m); }
        markPulses(now + n); const double dt = n / sr; float bus[2][kSlice] = {}; plan(dt); for (int v = 0; v < kVoices; v++) sing(voice[v], v, bus, n, dt); now += n;
        const float norm = 0.95f / std::sqrt((float)nv); for (int s = 0; s < 2; s++) for (int i = 0; i < n; i++) { double x = bus[s][i] * norm; for (int k = 0; k < 3; k++) x = tone[s][k].tick(tc[k], x); bus[s][i] = (float)x; }
        blur(bus, n);
        for (int i = 0; i < n; i++) { const double g = levS.next(), d = leadS.next(), sd = sendS.next(), l = bus[0][i] * g, r = bus[1][i] * g; L[i] = L[i] * d + l; R[i] = R[i] * d + r; if (sendL) { sendL[i] = l * sd; sendR[i] = r * sd; } }
    }
    double *sendL = nullptr, *sendR = nullptr;      // reverb send, set by the rack
    double trackedHz() const { return tracker.voiced ? tracker.hz : 0; }
    double singerShift(int v) const { return voice[v].shift; }
private:
    struct Mark { double pos; float period; bool voiced; };
    struct Grain { bool on = false; double pos = 0; float inc = 1, gain = 1, c = 1, s = 0, dc = 1, ds = 0; int left = 0, wait = 0; };
    struct Voice { Grain g[kGrains]; double next = 0, shift = 0, ou = 0, wander = 0; float time = 0, formant = 0, rate = 1, phase = 0, offset = 0, toneC = 0, gain = 1, lev = 0, panL = 0, panR = 0, lp = 0, dly = 0; Rng32 rng; };
    static float halton(int i, int b) { float f = 1, r = 0; while (i > 0) { f /= (float)b; r += f * (float)(i % b); i /= b; } return r; }      // evenly spread, never two singers alike
    double lowAt(int64_t p) const { return low[(size_t)(p & mask)]; }
    void addMark(double pos, double per, bool v) { marks[(size_t)(markN++ & 255)] = {pos, (float)per, v}; lastMark = pos; lastVoiced = v; }
    void markPulses(int64_t end) {
        for (int guard = 0; guard < 64; guard++) {
            if (tracker.voiced) {
                const double T = sr / tracker.hz; if (lastMark < (double)end - 6 * T) { lastMark = (double)end - 2.5 * T; lastVoiced = false; } const double lo = lastVoiced ? 0.72 * T : 0.2 * T, hi = lastVoiced ? 1.28 * T : 1.2 * T; if (lastMark + hi + 3 > (double)end) return;
                const int64_t a = (int64_t)(lastMark + lo), b = (int64_t)(lastMark + hi); int64_t best = a; double bv = -1e9; for (int64_t i = a; i <= b; i++) { const double d = lastVoiced ? std::fabs((double)i - lastMark - T) / T : 0, v = lowAt(i); const double q = v > 0 ? v * (1 - 1.1 * d) : v; if (q > bv) { bv = q; best = i; } }
                const double u = lowAt(best - 1), v = lowAt(best), w = lowAt(best + 1), den = u - 2 * v + w; double pos = (double)best + (den < -1e-9 ? clampd(0.5 * (u - w) / den, -0.5, 0.5) : 0); if (lastVoiced) { const double want = lastMark + T; pos = want + 0.7 * (pos - want); }      // lightly steadied: jitter would sound rough
                addMark(pos, T, true);
            } else { const double T = 0.007 * sr; if (lastMark < (double)end - 8 * T) lastMark = (double)end - 3 * T; if (lastMark + T > (double)end) return; addMark(lastMark + T, T, false); } } }
    void plan(double dt) {
        if (tracker.voiced) { voicedFor += dt; const double m = 69 + 12 * std::log2(tracker.hz / 440); if (!haveNote || std::fabs(m - scale.note(noteIndex)) > 0.62 || lastScaleN != scale.n || lastKey != scale.key || std::memcmp(lastDeg, scale.deg, sizeof(int) * (size_t)scale.n)) { const int k = scale.nearest(m); if (k != noteIndex || !haveNote) { noteIndex = k; } haveNote = true; lastScaleN = scale.n; lastKey = scale.key; std::memcpy(lastDeg, scale.deg, sizeof(int) * (size_t)scale.n); }
            tuneOff = scale.note(noteIndex) - m; } else { voicedFor = std::max(0.0, voicedFor - 4 * dt); } }
    double partShift(int part) const { if (part < 0) return 0; if (scale.n == 12) return parts[part].semis; const Part& q = parts[part]; int st = q.steps; if (scale.n == 5 && P[Harmony] < 9.5) { static constexpr int five[15] = {-5, -4, -4, -3, -2, -1, -1, 0, 1, 1, 2, 3, 4, 4, 5}; st = five[std::min(14, std::max(0, st + 7))]; } return scale.note(noteIndex + st) - scale.note(noteIndex); }
    void sing(Voice& v, int idx, float bus[2][kSlice], int n, double dt) {
        const ChoirMode& md = kChoirModes[mode]; const bool active = idx < nv; const int part = nParts ? (idx % (nParts + 1)) - 1 : -1;      // singers are shared out: melody, then each harmony part
        float want = 0; if (active) { want = v.gain * (float)dbToLin(P[(size_t)(VoiceLevel + idx)]); if (P[(size_t)(VoiceLevel + idx)] <= -39.5) want = 0; if (nParts) want *= part < 0 ? (float)std::min(1.0, 2 - 1.4 * P[Intensity]) : (float)std::min(1.0, 1.6 * P[Intensity]); } const float k = 1 - std::exp(-(float)(dt / 0.03)); v.lev += (want - v.lev) * (first ? 1 : k);
        // position: alternate sides, outward; the manual pan moves a singer from there
        const float spot = nv < 2 ? 0 : (idx & 1 ? 1.f : -1.f) * (0.4f + 0.6f * (float)(idx / 2 + 1) / (float)std::max(1, (nv + 1) / 2)); const float pan = (float)clampd(spot * P[Width] + P[(size_t)(VoicePan + idx)], -1, 1), pl = std::sqrt(0.5f * (1 - pan)), pr = std::sqrt(0.5f * (1 + pan)); v.panL += (pl - v.panL) * (first ? 1 : k); v.panR += (pr - v.panR) * (first ? 1 : k); if (idx == kVoices - 1) first = false;
        bool alive = false; for (auto& g : v.g) alive |= g.on; if (v.lev < 1e-4f && want <= 0 && !alive) { v.next = (double)now; return; }
        // pitch: harmony + tuning + slow drift + vibrato that arrives after the note starts
        v.ou += -v.ou * dt / 0.45 + v.rng.bi() * std::sqrt(dt / 0.45) * 1.7; v.wander += -v.wander * dt / 1.6 + v.rng.bi() * std::sqrt(dt / 1.6) * 1.7; v.phase += (float)(P[VibRate] * v.rate * dt); v.phase -= std::floor(v.phase);
        const double human = 1 - synth, cents = human * (P[PitchVar] * (0.65 * v.offset + 0.45 * clampd(v.ou, -2, 2)) + P[Vibrato] * chVib * 55 * std::sin(6.283185 * v.phase) * clampd((voicedFor - 0.12) / 0.35, 0, 1)); const double tune = std::max(P[Tune], (double)synth), target = partShift(part) + tuneOff * tune; const double glide = 0.012 + 0.03 * v.time * human; v.shift += (target - v.shift) * (1 - std::exp(-dt / glide));
        const double semis = v.shift + cents / 100; const float ratio = (float)std::exp2(clampd(semis, -30, 30) / 12);
        // tract size: men and women, or children, by layout; each singer a little different
        const float sect = md.layout == 1 ? ((idx / std::max(1, nParts + 1)) % 2 ? -1.1f : 0.9f) : md.layout == 2 ? ((idx / std::max(1, nParts + 1)) % 2 ? 2.2f : 1.0f) : 0; const float follow = (float)clampd(0.09 * v.shift, -1.3, 1.3);      // higher singers have smaller throats
        const float beta = std::exp2((float)clampd(P[Formant] + chFormant + (sect * 0.5f + v.formant) * P[FormantVar] * human + follow, -9, 9) / 12.f);
        const double timing = 0.024 * sr + P[Timing] * 0.001 * chTime * sr * (0.15 + 0.85 * v.time + 0.12 * clampd(v.wander, -2, 2) * human); const float air = (float)clampd(P[Breath] + chBreath, 0, 1); const float bright = 0.35f + 0.65f * v.toneC;
        if (v.next < (double)now - 0.05 * sr) v.next = (double)now;
        while (true) {   // v.next is the centre of the next pulse this singer makes
            const Mark* m = pick(v.next - timing); if (!m) { v.next = (double)(now + n); break; }
            float half = m->period / beta, spacing, gain = 1; const bool noise = m->voiced && air > 0 && v.rng.uni() < air;
            if (noise) { half = std::min(half, (float)(0.0055 * sr)); } const double start = v.next - half; if (start >= (double)(now + n)) break;
            if (!m->voiced) { spacing = m->period * (0.7f + 0.6f * v.rng.uni()); gain = 0.8f; } else if (noise) { spacing = (float)(0.0028 * sr) * (0.3f + 1.4f * v.rng.uni()); gain = (v.rng.next() & 1 ? 0.6f : -0.6f); } else { spacing = m->period / ratio; gain = 1 / std::sqrt(ratio); }
            Grain* g = nullptr; for (auto& x : v.g) if (!x.on) { g = &x; break; }
            if (g) { const int wait = std::max(0, (int)std::ceil(start - (double)now)); const int len = std::max(8, (int)(2 * half)); *g = Grain{}; g->on = true; g->wait = wait; g->left = len; g->inc = beta; const double fr = (double)now + wait - start; g->pos = m->pos - half * beta + fr * beta; g->gain = gain; const float w = 6.2831853f / (2 * half); g->dc = std::cos(w); g->ds = std::sin(w); g->c = std::cos(w * (float)fr); g->s = std::sin(w * (float)fr); }
            v.next += std::max(8.f, spacing); }
        float o[kSlice] = {}; const bool eco = P[QualityP] < 0.5, ultra = P[QualityP] > 1.5; const float* rb = ring.data(); const int64_t newest = now + n - 3;
        for (auto& g : v.g) { if (!g.on) continue; int i = std::min(n, g.wait); g.wait -= i; double pos = g.pos; float c = g.c, s = g.s; for (; i < n && g.left > 0; i++, g.left--) { const float w = 0.5f - 0.5f * c, nc = c * g.dc - s * g.ds; s = s * g.dc + c * g.ds; c = nc; int64_t q = (int64_t)pos; if (q > newest) q = newest; const float f = (float)(pos - (double)q); float y; auto at = [&](int d) { return rb[(size_t)((q + d) & mask)]; };
                if (eco) { const float a = at(0); y = a + (at(1) - a) * std::min(f, 1.f); } else { const float fc = std::min(f, 1.f), y0 = at(-1), y1 = at(0), y2 = at(1), y3 = at(2); if (ultra) { const float ym = at(-2), y4 = at(3), z = fc - 0.5f, e1 = y2 + y1, o1 = y2 - y1, e2 = y3 + y0, o2 = y3 - y0, e3 = y4 + ym, o3 = y4 - ym;      // six-point, fifth-order optimal
                        const float c0 = e1 * 0.40513396007145713f + e2 * 0.09251794438424393f + e3 * 0.00234806603570670f, c1 = o1 * 0.28342806338906690f + o2 * 0.21703277024054901f + o3 * 0.01309294748731515f, c2 = e1 * -0.19133743254083260f + e2 * 0.16187844487943592f + e3 * 0.02946017143111912f, c3 = o1 * -0.16471626190554542f + o2 * -0.00154547203542499f + o3 * 0.03399271444851909f, c4 = e1 * 0.03845798729588149f + e2 * -0.05712936104242644f + e3 * 0.01866750929921070f, c5 = o1 * 0.04317950185225609f + o2 * -0.01802814255926417f + o3 * 0.00152170021558204f; y = ((((c5 * z + c4) * z + c3) * z + c2) * z + c1) * z + c0; }
                    else { const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2 * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2); y = ((c3 * fc + c2) * fc + c1) * fc + y1; } }
                o[i] += y * w * g.gain; pos += g.inc; } g.pos = pos; g.c = c; g.s = s; if (g.left <= 0) g.on = false; }
        for (int i = 0; i < n; i++) { v.lp += bright * (o[i] - v.lp); const float y = v.lp * v.lev; bus[0][i] += y * v.panL; bus[1][i] += y * v.panR; }
    }
    const Mark* pick(double t) const { const Mark* best = nullptr; double bd = 1e18; for (int i = 0; i < 40 && i < markN; i++) { const Mark& m = marks[(size_t)((markN - 1 - i) & 255)]; const double d = std::fabs(m.pos - t); if (d < bd) { bd = d; best = &m; } else break; } return best && best->pos > (double)now - 0.35 * sr ? best : nullptr; }
    /// All-pass chain that softens consonants, so sixteen singers do not all spit at once.
    void blur(float bus[2][kSlice], int n) { const float g = 0.68f * std::min(1.f, (float)P[Blur] * 1.6f), mix = std::min(1.f, (float)P[Blur] * 2.5f); envB += (mix - envB) * 0.02f; if (envB < 1e-4f) return; static constexpr float ms[2][4] = {{7.1f, 13.7f, 23.9f, 38.3f}, {8.3f, 12.1f, 25.7f, 36.1f}}; const size_t half = blurMem.size() / 2;
        for (int s = 0; s < 2; s++) { float* mem = blurMem.data() + (size_t)s * half; for (int i = 0; i < n; i++) { float x = bus[s][i]; const float in = x; size_t off = 0; for (int k = 0; k < 4; k++) { const int len = (int)(ms[s][k] * 0.001f * (float)sr); int& p = bp[s * 4 + k]; if (p >= len) p = 0; float& z = mem[off + (size_t)p]; const float u = x + g * z, y = z - g * u; z = u; x = y; p++; off += (size_t)len; } bus[s][i] = in + (x - in) * envB; } } }
    double sr = 48000, lastMark = 0, tuneOff = 0, voicedFor = 0; int64_t now = 0, mask = 0; int markN = 0, nv = 8, mode = 0, nParts = 0, noteIndex = 0, lastScaleN = 0, lastKey = -1, lastDeg[12] = {}, bp[8] = {}; bool lastVoiced = false, haveNote = false, first = true; float chFormant = 0, chBreath = 0, chTime = 1, chVib = 1, synth = 0, envB = 0;
    PitchTracker tracker; std::vector<float> ring, low, blurMem; std::array<Mark, 256> marks; std::array<double, Count> P{}; Scale scale; Part parts[4]; Voice voice[kVoices]; SvfCoef tc[3], lc; SvfState tone[2][3], cut[1]; Smooth leadS, levS, sendS;
};
} // namespace vm
