#pragma once
#include <atomic>
#include "dsp/Biquad.h"
#include "dsp/LevelMeter.h"
#include "dsp/Processors.h"

namespace mbp {

struct ChainSettings {
    float inputGainDb = 0.0f;
    float outputGainDb = 0.0f;
    float preLowDb = 0.0f, preMidDb = 0.0f, preHighDb = 0.0f;
    float amount = 1.0f;        // 0..2 (100% = referência)
    float width = 1.0f;         // 0..2
    float limiterGainDb = 0.0f; // entrada do limiter
    bool multibandOn = true;
    bool sidechainExt = false;
    bool limiterOn = true;
};

// Cadeia completa de mix bus, sem dependência de JUCE (testável isoladamente).
class MixBusChain {
public:
    static constexpr double kCeilingDb = -0.3;
    static constexpr double kCrossoverLow = 200.0;
    static constexpr double kCrossoverHigh = 2500.0;
    // Limiares iniciais por banda (LOW, MID, HIGH). Provisórios: calibrar com testes.
    static constexpr double kThresholdDb[3] = { -20.0, -18.0, -16.0 };

    void prepare(double sampleRate);
    void reset() noexcept;
    void setSettings(const ChainSettings& s) noexcept;
    void process(float* left, float* right, const float* scLeft, const float* scRight, int numSamples) noexcept;
    int latencySamples() const noexcept { return limiter.latencySamples(); }

    const LevelMeter& inputMeter() const noexcept { return inMeter; }
    const LevelMeter& outputMeter() const noexcept { return outMeter; }
    float bandGainReductionDb(int band) const noexcept { return grBand[band].load(std::memory_order_relaxed); }
    float limiterGainReductionDb() const noexcept { return grLimiter.load(std::memory_order_relaxed); }
    float correlation() const noexcept { return corr.load(std::memory_order_relaxed); }

private:
    double character(int c, double x) noexcept;

    double fs = 48000.0;
    double smoothCoef = 0.01;
    ChainSettings cur;
    double gIn = 1.0, gInTarget = 1.0, gOut = 1.0, gOutTarget = 1.0;
    double satMix = 0.0, drive = 0.0, excAmt = 0.0, widthEff = 1.0, ceilingLin = 1.0;

    Biquad preLow[2], preMid[2], preHigh[2], excHp[2];
    LR4Splitter mainSplit[2], scSplit;
    BandCompressor comp[3];
    AdaptiveLimiter limiter;
    StereoWidth stereo;
    LevelMeter inMeter, outMeter;

    std::atomic<float> grBand[3] { 0.0f, 0.0f, 0.0f };
    std::atomic<float> grLimiter { 0.0f };
    std::atomic<float> corr { 0.0f };
};

} // namespace mbp
