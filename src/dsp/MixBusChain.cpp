#include "dsp/MixBusChain.h"
#include <algorithm>
#include <cmath>

namespace mbp {

void MixBusChain::prepare(double sampleRate) {
    fs = sampleRate > 0.0 ? sampleRate : 48000.0;
    for (auto& s : mainSplit) s.setup(fs, kCrossoverLow, kCrossoverHigh);
    scSplit.setup(fs, kCrossoverLow, kCrossoverHigh);
    for (int b = 0; b < 3; ++b) {
        comp[b].prepare(fs);
        comp[b].setThresholdDb(kThresholdDb[b]);
    }
    const auto hp = design::highpass(fs, 3000.0, kButterworthQ);
    for (auto& e : excHp) e.setCoeffs(hp);
    limiter.prepare(fs);
    stereo.prepare(fs);
    inMeter.prepare(fs);
    outMeter.prepare(fs);
    smoothCoef = 1.0 - std::exp(-1.0 / (0.01 * fs));
    setSettings(cur);
    reset();
}

void MixBusChain::reset() noexcept {
    for (int c = 0; c < 2; ++c) {
        preLow[c].reset();
        preMid[c].reset();
        preHigh[c].reset();
        excHp[c].reset();
        mainSplit[c].reset();
    }
    scSplit.reset();
    for (auto& c : comp) c.reset();
    limiter.reset();
    stereo.reset();
    inMeter.reset();
    outMeter.reset();
    gIn = gInTarget;
    gOut = gOutTarget;
    for (auto& g : grBand) g.store(0.0f);
    grLimiter.store(0.0f);
    corr.store(0.0f);
}

void MixBusChain::setSettings(const ChainSettings& s) noexcept {
    cur = s;
    const double amount = std::clamp(static_cast<double>(s.amount), 0.0, 2.0);

    gInTarget = dbToLin(s.inputGainDb);
    gOutTarget = dbToLin(s.outputGainDb);
    ceilingLin = dbToLin(kCeilingDb);

    const auto low = design::lowShelf(fs, 120.0, s.preLowDb);
    const auto mid = design::peaking(fs, 1000.0, 0.9, s.preMidDb);
    const auto high = design::highShelf(fs, 8000.0, s.preHighDb);
    for (int c = 0; c < 2; ++c) {
        preLow[c].setCoeffs(low);
        preMid[c].setCoeffs(mid);
        preHigh[c].setCoeffs(high);
    }

    // AMOUNT controla o Character: 0% = neutro, 100% = referência.
    satMix = std::min(1.0, 0.5 * amount);
    drive = 2.0 * amount;
    excAmt = 0.15 * amount;
    const double ratio = 1.0 + 1.5 * amount;
    for (auto& c : comp) c.setRatio(ratio);
    widthEff = std::clamp(1.0 + (static_cast<double>(s.width) - 1.0) * amount, 0.0, 2.0);
}

double MixBusChain::character(int c, double x) noexcept {
    const double y = x * (1.0 - satMix) + saturate(x, drive) * satMix;
    const double hp = excHp[c].process(y);
    return y + excAmt * std::tanh(4.0 * hp) / 4.0;
}

void MixBusChain::process(float* left, float* right, const float* scLeft, const float* scRight, int n) noexcept {
    for (int i = 0; i < n; ++i) {
        if (!std::isfinite(left[i])) left[i] = 0.0f;
        if (!std::isfinite(right[i])) right[i] = 0.0f;
    }
    {
        const float* ch[2] = { left, right };
        inMeter.process(ch, 2, n);
    }

    const bool useSc = cur.sidechainExt && scLeft != nullptr && scRight != nullptr;
    const double lg = cur.limiterOn ? dbToLin(cur.limiterGainDb) : 1.0;
    double minBand[3] = { 1.0, 1.0, 1.0 };
    double minLim = 1.0;

    for (int i = 0; i < n; ++i) {
        gIn += (gInTarget - gIn) * smoothCoef;
        gOut += (gOutTarget - gOut) * smoothCoef;

        double x[2] = { left[i] * gIn, right[i] * gIn };

        // 1. Pre-EQ
        for (int c = 0; c < 2; ++c)
            x[c] = preHigh[c].process(preMid[c].process(preLow[c].process(x[c])));

        // 2. Character (saturação + excitação)
        for (int c = 0; c < 2; ++c)
            x[c] = character(c, x[c]);

        // 3. Dinâmica multibanda (detecção INT ou EXT)
        if (cur.multibandOn) {
            double lo[2], mi[2], hi[2];
            for (int c = 0; c < 2; ++c)
                mainSplit[c].process(x[c], lo[c], mi[c], hi[c]);

            double det[3];
            if (useSc) {
                double sl = 0.0, sm = 0.0, sh = 0.0;
                scSplit.process(0.5 * (static_cast<double>(scLeft[i]) + static_cast<double>(scRight[i])), sl, sm, sh);
                det[0] = std::fabs(sl);
                det[1] = std::fabs(sm);
                det[2] = std::fabs(sh);
            } else {
                det[0] = std::max(std::fabs(lo[0]), std::fabs(lo[1]));
                det[1] = std::max(std::fabs(mi[0]), std::fabs(mi[1]));
                det[2] = std::max(std::fabs(hi[0]), std::fabs(hi[1]));
            }

            double g[3];
            for (int b = 0; b < 3; ++b) {
                g[b] = comp[b].process(det[b]);
                minBand[b] = std::min(minBand[b], g[b]);
            }
            for (int c = 0; c < 2; ++c)
                x[c] = lo[c] * g[0] + mi[c] * g[1] + hi[c] * g[2];
        }

        // 4. Largura estéreo
        stereo.process(x[0], x[1], widthEff);

        // 5. OUTPUT e LIMITER (último estágio, protege a saída)
        x[0] *= gOut * lg;
        x[1] *= gOut * lg;
        limiter.process(x[0], x[1], ceilingLin, cur.limiterOn);
        minLim = std::min(minLim, limiter.currentGain());

        left[i] = static_cast<float>(x[0]);
        right[i] = static_cast<float>(x[1]);
    }

    for (int b = 0; b < 3; ++b)
        grBand[b].store(static_cast<float>(-linToDb(minBand[b])), std::memory_order_relaxed);
    grLimiter.store(static_cast<float>(-linToDb(minLim)), std::memory_order_relaxed);
    corr.store(static_cast<float>(stereo.correlation()), std::memory_order_relaxed);

    {
        const float* ch[2] = { left, right };
        outMeter.process(ch, 2, n);
    }
}

} // namespace mbp
