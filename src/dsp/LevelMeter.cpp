#include "dsp/LevelMeter.h"
#include <cmath>

namespace mbp {

void LevelMeter::prepare(double sr, double rmsSeconds, double peakDecaySeconds)
{
    sampleRate = sr > 0.0 ? sr : 44100.0;
    rmsTime = rmsSeconds > 0.0 ? rmsSeconds : 0.3;
    peakDecay = peakDecaySeconds > 0.0 ? peakDecaySeconds : 1.5;
    reset();
}

void LevelMeter::reset() noexcept
{
    meanSquare = 0.0;
    peakValue.store(0.0f, std::memory_order_relaxed);
    rmsValue.store(0.0f, std::memory_order_relaxed);
}

void LevelMeter::process(const float* const* channels, int numChannels, int numSamples) noexcept
{
    if (channels == nullptr || numChannels <= 0 || numSamples <= 0)
        return;

    float blockPeak = 0.0f;
    double sumSquares = 0.0;

    for (int c = 0; c < numChannels; ++c)
    {
        const float* data = channels[c];
        if (data == nullptr)
            continue;

        for (int i = 0; i < numSamples; ++i)
        {
            float s = data[i];
            if (!std::isfinite(s))
                s = 0.0f; // NaN/Inf nunca chegam aos medidores

            const float a = std::fabs(s);
            if (a > blockPeak)
                blockPeak = a;

            sumSquares += double(s) * double(s);
        }
    }

    const double blockMeanSquare = sumSquares / (double(numChannels) * double(numSamples));
    const double blockSeconds = double(numSamples) / sampleRate;

    // RMS: suavização de primeira ordem da média quadrática.
    const double alpha = 1.0 - std::exp(-blockSeconds / rmsTime);
    meanSquare += alpha * (blockMeanSquare - meanSquare);

    // Pico: queda exponencial entre blocos.
    const double decay = std::exp(-blockSeconds / peakDecay);
    const float decayedPeak = float(peakValue.load(std::memory_order_relaxed) * decay);

    peakValue.store(blockPeak > decayedPeak ? blockPeak : decayedPeak, std::memory_order_relaxed);
    rmsValue.store(float(std::sqrt(meanSquare)), std::memory_order_relaxed);
}

} // namespace mbp
