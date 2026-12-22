#include "PluginEditor.h"

MixBusEditor::MixBusEditor(MixBusProcessor& p)
    : AudioProcessorEditor(&p),
      proc(p),
      inputK("INPUT", p.apvts, MixBusProcessor::paramInputGain),
      preLowK("LOW", p.apvts, MixBusProcessor::paramPreLow),
      preMidK("MID", p.apvts, MixBusProcessor::paramPreMid),
      preHighK("HIGH", p.apvts, MixBusProcessor::paramPreHigh),
      amountK("AMOUNT", p.apvts, MixBusProcessor::paramAmount),
      widthK("WIDTH", p.apvts, MixBusProcessor::paramWidth),
      limiterK("LIMITER", p.apvts, MixBusProcessor::paramLimiterGain),
      outputK("OUTPUT", p.apvts, MixBusProcessor::paramOutputGain),
      inMeter("INPUT"),
      outMeter("OUTPUT"),
      grLow("GR LOW"),
      grMid("GR MID"),
      grHigh("GR HIGH"),
      grLim("GR LIMITER")
{
    setSize(960, 580);
    setResizable(true, true);
    setResizeLimits(800, 480, 1600, 1000);

    titleLabel.setText("MIX BUS PROCESSOR", juce::dontSendNotification);
    titleLabel.setFont(juce::Font(16.0f, juce::Font::bold));
    corrLabel.setJustificationType(juce::Justification::centredLeft);

    for (const auto& name : MixBusProcessor::presetNames())
        presetBox.addItem(name, presetBox.getNumItems() + 1);
    presetBox.setSelectedId(1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.loadPreset(presetBox.getSelectedItemIndex()); };

    saveButton.setButtonText("Salvar");
    loadButton.setButtonText("Carregar");
    saveButton.onClick = [this] { saveUserPreset(); };
    loadButton.onClick = [this] { loadUserPreset(); };

    mbButton.setButtonText("GR MB");
    scButton.setButtonText("INT");
    limButton.setButtonText("LIMITER");
    mbButton.setClickingTogglesState(true);
    scButton.setClickingTogglesState(true);
    limButton.setClickingTogglesState(true);

    mbAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        p.apvts, MixBusProcessor::paramMultiband, mbButton);
    scAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        p.apvts, MixBusProcessor::paramSidechainExt, scButton);
    limAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        p.apvts, MixBusProcessor::paramLimiterOn, limButton);

    for (auto* c : { static_cast<juce::Component*>(&titleLabel), static_cast<juce::Component*>(&corrLabel),
                     static_cast<juce::Component*>(&presetBox), static_cast<juce::Component*>(&saveButton),
                     static_cast<juce::Component*>(&loadButton), static_cast<juce::Component*>(&mbButton),
                     static_cast<juce::Component*>(&scButton), static_cast<juce::Component*>(&limButton),
                     static_cast<juce::Component*>(&inputK), static_cast<juce::Component*>(&preLowK),
                     static_cast<juce::Component*>(&preMidK), static_cast<juce::Component*>(&preHighK),
                     static_cast<juce::Component*>(&amountK), static_cast<juce::Component*>(&widthK),
                     static_cast<juce::Component*>(&limiterK), static_cast<juce::Component*>(&outputK),
                     static_cast<juce::Component*>(&inMeter), static_cast<juce::Component*>(&outMeter),
                     static_cast<juce::Component*>(&grLow), static_cast<juce::Component*>(&grMid),
                     static_cast<juce::Component*>(&grHigh), static_cast<juce::Component*>(&grLim) })
        addAndMakeVisible(c);

    startTimerHz(30);
}

MixBusEditor::~MixBusEditor()
{
    stopTimer();
}

void MixBusEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff14161a));
}

void MixBusEditor::resized()
{
    auto area = getLocalBounds().reduced(10);

    auto top = area.removeFromTop(40);
    titleLabel.setBounds(top.removeFromLeft(220));
    presetBox.setBounds(top.removeFromLeft(220).reduced(4));
    saveButton.setBounds(top.removeFromLeft(90).reduced(4));
    loadButton.setBounds(top.removeFromLeft(90).reduced(4));
    corrLabel.setBounds(top.reduced(4));

    auto bottom = area.removeFromBottom(170);
    auto limBlock = bottom.removeFromLeft(bottom.getWidth() / 2);
    limButton.setBounds(limBlock.removeFromTop(28).reduced(4));
    grLim.setBounds(limBlock.removeFromBottom(40).reduced(4));
    limiterK.setBounds(limBlock);
    outMeter.setBounds(bottom.removeFromTop(60).reduced(4));
    outputK.setBounds(bottom);

    auto left = area.removeFromLeft(300);
    inMeter.setBounds(left.removeFromTop(56).reduced(4));
    inputK.setBounds(left.removeFromTop(150));
    auto eq = left;
    const int w = eq.getWidth() / 3;
    preLowK.setBounds(eq.removeFromLeft(w));
    preMidK.setBounds(eq.removeFromLeft(w));
    preHighK.setBounds(eq);

    auto right = area.removeFromRight(280);
    grLow.setBounds(right.removeFromTop(34).reduced(2));
    grMid.setBounds(right.removeFromTop(34).reduced(2));
    grHigh.setBounds(right.removeFromTop(34).reduced(2));
    auto btnRow = right.removeFromTop(34);
    mbButton.setBounds(btnRow.removeFromLeft(btnRow.getWidth() / 2).reduced(3));
    scButton.setBounds(btnRow.reduced(3));
    widthK.setBounds(right.removeFromTop(170));

    amountK.setBounds(area.reduced(20));
}

void MixBusEditor::timerCallback()
{
    const auto& ch = proc.getChain();
    inMeter.update(ch.inputMeter().getPeak(), ch.inputMeter().getRms());
    outMeter.update(ch.outputMeter().getPeak(), ch.outputMeter().getRms());
    grLow.setValue(ch.bandGainReductionDb(0));
    grMid.setValue(ch.bandGainReductionDb(1));
    grHigh.setValue(ch.bandGainReductionDb(2));
    grLim.setValue(ch.limiterGainReductionDb());
    corrLabel.setText("Correlacao " + juce::String(ch.correlation(), 2), juce::dontSendNotification);
    scButton.setButtonText(proc.sidechainExtOn() ? "EXT" : "INT");
}

void MixBusEditor::saveUserPreset()
{
    chooser = std::make_unique<juce::FileChooser>(
        "Salvar preset", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.xml");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                         [this](const juce::FileChooser& fc) {
                             auto file = fc.getResult();
                             if (file == juce::File {})
                                 return;
                             if (auto xml = proc.apvts.copyState().createXml())
                                 xml->writeTo(file.withFileExtension(".xml"));
                         });
}

void MixBusEditor::loadUserPreset()
{
    chooser = std::make_unique<juce::FileChooser>(
        "Carregar preset", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.xml");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this](const juce::FileChooser& fc) {
                             auto file = fc.getResult();
                             if (!file.existsAsFile())
                                 return;
                             if (auto xml = juce::parseXML(file)) {
                                 if (xml->hasTagName(proc.apvts.state.getType()))
                                     proc.apvts.replaceState(juce::ValueTree::fromXml(*xml));
                             }
                         });
}
