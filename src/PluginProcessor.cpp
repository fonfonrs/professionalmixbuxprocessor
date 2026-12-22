#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace {

struct PresetDef {
    const char* name;
    float inGain, outGain, preLow, preMid, preHigh, amount, width, limGain;
    bool multiband, sidechainExt, limiterOn;
};

// Presets iniciais de exemplo, criados para este projeto (não são configurações de terceiros).
// Os valores são pontos de partida, a ajustar por escuta.
const PresetDef kPresets[] = {
    { "Init",           0.0f,  0.0f,  0.0f, 0.0f,  0.0f, 1.0f, 1.00f,  0.0f, true, false, true },
    { "Punch Suave",    0.0f,  0.0f,  1.0f, 0.0f,  1.0f, 1.1f, 1.05f,  2.0f, true, false, true },
    { "Presenca",       0.0f,  0.0f,  0.0f, 1.0f,  2.0f, 1.0f, 1.10f,  2.0f, true, false, true },
    { "Master Limpo",   0.0f, -0.5f,  0.0f, 0.0f,  0.0f, 0.6f, 1.00f,  1.5f, true, false, true },
    { "Lateral Aberto", 0.0f,  0.0f,  0.0f, 0.5f,  0.0f, 1.0f, 1.40f,  2.0f, true, false, true },
};

void setParamValue(juce::AudioProcessorValueTreeState& apvts, const char* id, float value)
{
    if (auto* p = apvts.getParameter(id))
        p->setValueNotifyingHost(p->convertTo0to1(value));
}

} // namespace

MixBusProcessor::MixBusProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withInput("Sidechain", juce::AudioChannelSet::stereo(), false)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "STATE", createParameterLayout())
{
    pIn = apvts.getRawParameterValue(paramInputGain);
    pOut = apvts.getRawParameterValue(paramOutputGain);
    pPreLow = apvts.getRawParameterValue(paramPreLow);
    pPreMid = apvts.getRawParameterValue(paramPreMid);
    pPreHigh = apvts.getRawParameterValue(paramPreHigh);
    pAmount = apvts.getRawParameterValue(paramAmount);
    pWidth = apvts.getRawParameterValue(paramWidth);
    pLimGain = apvts.getRawParameterValue(paramLimiterGain);
    pMultiband = apvts.getRawParameterValue(paramMultiband);
    pSidechain = apvts.getRawParameterValue(paramSidechainExt);
    pLimiterOn = apvts.getRawParameterValue(paramLimiterOn);
}

juce::AudioProcessorValueTreeState::ParameterLayout MixBusProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto addDb = [&](const char* id, const char* name, float min, float max) {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float>(min, max, 0.01f), 0.0f));
    };
    auto addPercentRange = [&](const char* id, const char* name, float def) {
        auto attrs = juce::AudioParameterFloatAttributes().withStringFromValueFunction(
            [](float v, int) { return juce::String(juce::roundToInt(v * 100.0f)) + " %"; });
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float>(0.0f, 2.0f, 0.001f), def, attrs));
    };
    auto addBool = [&](const char* id, const char* name, bool def) {
        params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { id, 1 }, name, def));
    };

    addDb(paramInputGain, "Input", -24.0f, 24.0f);
    addDb(paramOutputGain, "Output", -24.0f, 24.0f);
    addDb(paramPreLow, "Pre Low", -12.0f, 12.0f);
    addDb(paramPreMid, "Pre Mid", -12.0f, 12.0f);
    addDb(paramPreHigh, "Pre High", -12.0f, 12.0f);
    addPercentRange(paramAmount, "Amount", 1.0f);
    addPercentRange(paramWidth, "Width", 1.0f);
    addDb(paramLimiterGain, "Limiter", 0.0f, 18.0f);
    addBool(paramMultiband, "Multiband", true);
    addBool(paramSidechainExt, "Sidechain EXT", false);
    addBool(paramLimiterOn, "Limiter On", true);

    return { params.begin(), params.end() };
}

void MixBusProcessor::prepareToPlay(double sampleRate, int)
{
    chain.prepare(sampleRate);
    chain.reset();
    setLatencySamples(chain.latencySamples());
}

bool MixBusProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.inputBuses.size() > 1) {
        const auto sc = layouts.getChannelSet(true, 1);
        if (!sc.isDisabled() && sc != juce::AudioChannelSet::stereo() && sc != juce::AudioChannelSet::mono())
            return false;
    }
    return true;
}

void MixBusProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    auto main = getBusBuffer(buffer, false, 0);
    if (main.getNumChannels() < 2)
        return;

    float* L = main.getWritePointer(0);
    float* R = main.getWritePointer(1);
    const int n = main.getNumSamples();

    const float* scL = nullptr;
    const float* scR = nullptr;
    if (getBusCount(true) > 1 && getBus(true, 1)->isEnabled()) {
        auto sc = getBusBuffer(buffer, true, 1);
        if (sc.getNumChannels() >= 1) {
            scL = sc.getReadPointer(0);
            scR = sc.getNumChannels() > 1 ? sc.getReadPointer(1) : scL;
        }
    }

    mbp::ChainSettings s;
    s.inputGainDb = pIn->load();
    s.outputGainDb = pOut->load();
    s.preLowDb = pPreLow->load();
    s.preMidDb = pPreMid->load();
    s.preHighDb = pPreHigh->load();
    s.amount = pAmount->load();
    s.width = pWidth->load();
    s.limiterGainDb = pLimGain->load();
    s.multibandOn = pMultiband->load() > 0.5f;
    s.sidechainExt = pSidechain->load() > 0.5f && scL != nullptr;
    s.limiterOn = pLimiterOn->load() > 0.5f;

    chain.setSettings(s);
    chain.process(L, R, scL, scR, n);
}

juce::AudioProcessorEditor* MixBusProcessor::createEditor()
{
    return new MixBusEditor(*this);
}

juce::StringArray MixBusProcessor::presetNames()
{
    juce::StringArray names;
    for (const auto& p : kPresets)
        names.add(p.name);
    return names;
}

void MixBusProcessor::loadPreset(int index)
{
    if (index < 0 || index >= static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0])))
        return;
    const auto& p = kPresets[index];
    setParamValue(apvts, paramInputGain, p.inGain);
    setParamValue(apvts, paramOutputGain, p.outGain);
    setParamValue(apvts, paramPreLow, p.preLow);
    setParamValue(apvts, paramPreMid, p.preMid);
    setParamValue(apvts, paramPreHigh, p.preHigh);
    setParamValue(apvts, paramAmount, p.amount);
    setParamValue(apvts, paramWidth, p.width);
    setParamValue(apvts, paramLimiterGain, p.limGain);
    setParamValue(apvts, paramMultiband, p.multiband ? 1.0f : 0.0f);
    setParamValue(apvts, paramSidechainExt, p.sidechainExt ? 1.0f : 0.0f);
    setParamValue(apvts, paramLimiterOn, p.limiterOn ? 1.0f : 0.0f);
}

void MixBusProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void MixBusProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MixBusProcessor();
}
