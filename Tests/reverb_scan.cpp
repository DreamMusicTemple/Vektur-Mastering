// Per-algorithm measurements: level, decay time, stereo correlation, CPU. Also prints the trims for Core/ReverbAlgorithms.hpp.
#include "../Core/Reverb.hpp"
#include "../Core/Parameters.hpp"
#include "reverb_util.hpp"
int main(int argc, char** argv) { const int q = argc > 1 ? std::atoi(argv[1]) : 1; const double sr = 48000; printf("%-20s %7s %7s %6s %6s %6s %6s %6s\n", "algorithm", "trim", "level", "set s", "RT 1k", "RT125", "corr", "CPU%");
    for (int a = 0; a < kRvCount; a++) { auto p = rvParams(a); p[Reverb::QualityP] = q; auto s = rvMusic(8, sr); const double e0 = rvRms(s.l, 48000, 384000); const double t = rvNow(); rvRun(s, p, sr); const double cpu = (rvNow() - t) / 8 * 100, e1 = rvRms(s.l, 96000, 384000); double x = 0, y = 0, z = 0; for (size_t i = 96000; i < 384000; i++) { x += s.l[i] * s.r[i]; y += s.l[i] * s.l[i]; z += s.r[i] * s.r[i]; }
        const double rt = rvRt60(a, p, sr, 1000), rl = rvRt60(a, p, sr, 125); printf("%-20s %7.1f %7.1f %6.2f %6.2f %6.2f %6.2f %6.1f\n", kRvAlgos[a].name, kRvAlgos[a].trim - (e1 - e0), e1 - e0, p[Reverb::Decay], rt, rl, x / std::sqrt(y * z + 1e-30), cpu); } }
