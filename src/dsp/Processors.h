#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "dsp/Biquad.h"

namespace mbp {

inline double dbToLin(double db) noexcept { return std::pow(10.0, db / 20.0); }
inline double linToDb(double x) noexcept { return 20.0 * std::log10(std::max(x, 1e-9)); }

// Saturação suave: ganho de pequeno sinal = 1, limita os picos em 1/g.
inline double saturate(double x, double drive) noexcept {
    const double g = 1.0 + drive;
    return std::tanh(g * x) / g;
}

// Crossover Linkwitz-Riley 4ª ordem em 3 bandas (um canal).
class LR4Splitter {
public:
    void setup(double fs, double f1, double f2) noexcept {
        const auto lp1 = design::lowpass(fs, f1, kButterworthQ);
        const auto hp1 = design::highpass(fs, f1, kButterworthQ);
        const auto lp2 = design::lowpass(fs, f2, kButterworthQ);
        const auto hp2 = design::highpass(fs, f2, kButterworthQ);
        for (int k = 0; k < 2; ++k) {
            lpA[k].setCoeffs(lp1);
            hpA[k].setCoeffs(hp1);
            lpB[k].setCoeffs(lp2);
            hpB[k].setCoeffs(hp2);
        }
    }
    void reset() noexcept {
        for (int k = 0; k < 2; ++k) { lpA[k].reset(); hpA[k].reset(); lpB[k].reset(); hpB[k].reset(); }
    }
    void process(double x, double& low, double& mid, double& high) noexcept {
        low = lpA[1].process(lpA[0].process(x));
        const double h1 = hpA[1].process(hpA[0].process(x));
        mid = lpB[1].process(lpB[0].process(h1));
        high = hpB[1].process(hpB[0].process(h1));
    }
private:
    Biquad lpA[2], hpA[2], lpB[2], hpB[2];
};

// Compressor de uma banda: detecção de envelope e ganho (ratio, threshold fixos por banda).
class BandCompressor {
public:
    void prepare(double fs) noexcept {
        attackC = std::exp(-1.0 / (0.005 * fs));
        releaseC = std::exp(-1.0 / (0.12 * fs));
        env = 0.0;
    }
    void reset() noexcept { env = 0.0; }
    void setThresholdDb(double t) noexcept { thresholdDb = t; }
    void setRatio(double r) noexcept { ratio = std::max(1.0, r); }
    // Retorna o ganho linear aplicado (<= 1).
    double process(double level) noexcept {
        const double a = level > env ? attackC : releaseC;
        env = a * env + (1.0 - a) * level;
        const double over = linToDb(env) - thresholdDb;
        if (over <= 0.0) return 1.0;
        return dbToLin(-over * (1.0 - 1.0 / ratio));
    }
private:
    double attackC = 0.0, releaseC = 0.0, env = 0.0, thresholdDb = -18.0, ratio = 1.0;
};

// Limiter com lookahead de 1,5 ms e liberação adaptativa. Latência constante,
// mesmo quando desligado. Clamp final garante que a saída não ultrapassa o teto.
class AdaptiveLimiter {
public:
    void prepare(double fs) {
        sr = fs > 0.0 ? fs : 48000.0;
        laSamples = std::max(1, static_cast<int>(std::lround(0.0015 * sr)));
        const int size = laSamples + 1;
        bufL.assign(static_cast<size_t>(size), 0.0);
        bufR.assign(static_cast<size_t>(size), 0.0);
        attackCoef = 1.0 - std::exp(-1.0 / (0.0005 * sr));
        reset();
    }
    void reset() noexcept {
        std::fill(bufL.begin(), bufL.end(), 0.0);
        std::fill(bufR.begin(), bufR.end(), 0.0);
        idx = 0;
        gain = 1.0;
    }
    void process(double& l, double& r, double ceiling, bool active) noexcept {
        const int size = static_cast<int>(bufL.size());
        bufL[static_cast<size_t>(idx)] = l;
        bufR[static_cast<size_t>(idx)] = r;
        const int rd = (idx + size - laSamples) % size;
        const double dl = bufL[static_cast<size_t>(rd)];
        const double dr = bufR[static_cast<size_t>(rd)];

        const double lim = active ? ceiling : 1.0;
        if (active) {
            const double peak = std::max(std::fabs(l), std::fabs(r));
            const double target = peak > lim ? lim / peak : 1.0;
            if (target < gain) {
                gain += (target - gain) * attackCoef;
            } else {
                const double depth = 1.0 - gain;
                const double relMs = 40.0 + 160.0 * depth;
                const double relC = std::exp(-1.0 / (relMs * 0.001 * sr));
                gain = target + (gain - target) * relC;
            }
        } else {
            gain = 1.0;
        }

        l = std::clamp(dl * gain, -lim, lim);
        r = std::clamp(dr * gain, -lim, lim);
        idx = (idx + 1) % size;
    }
    double currentGain() const noexcept { return gain; }
    int latencySamples() const noexcept { return laSamples; }
private:
    double sr = 48000.0, attackCoef = 0.0, gain = 1.0;
    int laSamples = 1, idx = 0;
    std::vector<double> bufL, bufR;
};

// Largura estéreo por M/S com preservação do centro e medição de correlação.
class StereoWidth {
public:
    void prepare(double fs) noexcept {
        coef = std::exp(-1.0 / (0.3 * fs));
        reset();
    }
    void reset() noexcept { sLR = sLL = sRR = 0.0; }
    void process(double& l, double& r, double width) noexcept {
        const double m = 0.5 * (l + r);
        const double s = 0.5 * (l - r) * width;
        l = m + s;
        r = m - s;
        sLR = coef * sLR + (1.0 - coef) * l * r;
        sLL = coef * sLL + (1.0 - coef) * l * l;
        sRR = coef * sRR + (1.0 - coef) * r * r;
    }
    double correlation() const noexcept {
        const double den = std::sqrt(sLL * sRR);
        if (den < 1e-12) return 0.0;
        return std::clamp(sLR / den, -1.0, 1.0);
    }
private:
    double coef = 0.99, sLR = 0.0, sLL = 0.0, sRR = 0.0;
};

} // namespace mbp
