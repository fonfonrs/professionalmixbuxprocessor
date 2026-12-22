#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/MixBusChain.h"

class MixBusProcessor : public juce::AudioProcessor
{
public:
    MixBusProcessor();
    ~MixBusProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    const mbp::MixBusChain& getChain() const noexcept { return chain; }
    bool sidechainExtOn() const noexcept { return pSidechain->load() > 0.5f; }

    static juce::StringArray presetNames();
    void loadPreset(int index);

    static constexpr const char* paramInputGain = "inputGain";
    static constexpr const char* paramOutputGain = "outputGain";
    static constexpr const char* paramPreLow = "preLow";
    static constexpr const char* paramPreMid = "preMid";
    static constexpr const char* paramPreHigh = "preHigh";
    static constexpr const char* paramAmount = "amount";
    static constexpr const char* paramWidth = "width";
    static constexpr const char* paramLimiterGain = "limiterGain";
    static constexpr const char* paramMultiband = "multiband";
    static constexpr const char* paramSidechainExt = "sidechainExt";
    static constexpr const char* paramLimiterOn = "limiterOn";

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    mbp::MixBusChain chain;

    // Ponteiros cacheados: nada de busca por nome na thread de áudio.
    std::atomic<float>* pIn = nullptr;
    std::atomic<float>* pOut = nullptr;
    std::atomic<float>* pPreLow = nullptr;
    std::atomic<float>* pPreMid = nullptr;
    std::atomic<float>* pPreHigh = nullptr;
    std::atomic<float>* pAmount = nullptr;
    std::atomic<float>* pWidth = nullptr;
    std::atomic<float>* pLimGain = nullptr;
    std::atomic<float>* pMultiband = nullptr;
    std::atomic<float>* pSidechain = nullptr;
    std::atomic<float>* pLimiterOn = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixBusProcessor)
};
