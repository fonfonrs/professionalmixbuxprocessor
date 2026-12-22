#pragma once
#include <atomic>

namespace mbp {

// Medidor de pico e RMS sem alocações e sem JUCE.
// process() roda na thread de áudio; getPeak()/getRms() podem ser lidos pela GUI.
class LevelMeter {
public:
    void prepare(double sampleRate, double rmsSeconds = 0.3, double peakDecaySeconds = 1.5);
    void reset() noexcept;
    void process(const float* const* channels, int numChannels, int numSamples) noexcept;

    float getPeak() const noexcept { return peakValue.load(std::memory_order_relaxed); }
    float getRms() const noexcept { return rmsValue.load(std::memory_order_relaxed); }

private:
    double sampleRate = 44100.0;
    double rmsTime = 0.3;
    double peakDecay = 1.5;
    double meanSquare = 0.0;
    std::atomic<float> peakValue { 0.0f };
    std::atomic<float> rmsValue { 0.0f };
};

} // namespace mbp
