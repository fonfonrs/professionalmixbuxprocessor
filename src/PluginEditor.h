#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

namespace ui {

class KnobBox : public juce::Component
{
public:
    KnobBox(const juce::String& name, juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId)
    {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 16);
        title.setText(name, juce::dontSendNotification);
        title.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(title);
        addAndMakeVisible(slider);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, paramId, slider);
    }

    void resized() override
    {
        auto a = getLocalBounds();
        title.setBounds(a.removeFromTop(18));
        slider.setBounds(a);
    }

private:
    juce::Slider slider;
    juce::Label title;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Medidor pico/RMS com clip latched. Clique reseta as leituras.
class MeterView : public juce::Component
{
public:
    explicit MeterView(juce::String t) : title(std::move(t)) {}

    void update(float peakLin, float rmsLin)
    {
        peakDb = juce::Decibels::gainToDecibels(peakLin, -100.0f);
        rmsDb = juce::Decibels::gainToDecibels(rmsLin, -100.0f);
        peakHoldDb = std::max(peakHoldDb, peakDb);
        if (peakLin > 1.0f)
            clipLatched = true;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat().reduced(2.0f);
        g.setColour(juce::Colour(0xff1c1f24));
        g.fillRoundedRectangle(area, 4.0f);

        auto r = area.reduced(8.0f);
        auto textRow = r.removeFromTop(16.0f).toNearestInt();
        g.setColour(juce::Colours::lightgrey);
        g.setFont(12.0f);
        g.drawText(title + "  pk " + juce::String(peakDb, 1) + "  rms " + juce::String(rmsDb, 1) + " dB",
                   textRow, juce::Justification::left, false);

        drawBar(g, r.removeFromTop(r.getHeight() * 0.5f).reduced(0.0f, 2.0f), rmsDb, juce::Colour(0xff3fae6b));
        drawBar(g, r.reduced(0.0f, 2.0f), peakDb, juce::Colour(0xff8fd16b));

        if (clipLatched) {
            g.setColour(juce::Colours::red);
            g.fillEllipse(area.getRight() - 14.0f, area.getY() + 6.0f, 8.0f, 8.0f);
        }
    }

    void mouseDown(const juce::MouseEvent&) override
    {
        clipLatched = false;
        peakHoldDb = -100.0f;
        repaint();
    }

private:
    static float toFraction(float db) { return juce::jmap(juce::jlimit(-60.0f, 3.0f, db), -60.0f, 3.0f, 0.0f, 1.0f); }

    static void drawBar(juce::Graphics& g, juce::Rectangle<float> b, float db, juce::Colour c)
    {
        g.setColour(juce::Colour(0xff2a2e35));
        g.fillRect(b);
        g.setColour(c);
        g.fillRect(b.withWidth(b.getWidth() * toFraction(db)));
    }

    juce::String title;
    float peakDb = -100.0f, rmsDb = -100.0f, peakHoldDb = -100.0f;
    bool clipLatched = false;
};

// Mostra redução de ganho (dB positivos) em barra.
class GRView : public juce::Component
{
public:
    explicit GRView(juce::String t) : title(std::move(t)) {}

    void setValue(float db)
    {
        reduction = db;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced(2.0f);
        g.setColour(juce::Colour(0xff1c1f24));
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(juce::Colours::lightgrey);
        g.setFont(12.0f);
        g.drawText(title + "  -" + juce::String(reduction, 1) + " dB",
                   r.toNearestInt().reduced(8, 2), juce::Justification::left, false);
        auto bar = juce::Rectangle<float>(r.getX() + 8.0f, r.getBottom() - 8.0f, r.getWidth() - 16.0f, 5.0f);
        g.setColour(juce::Colour(0xff2a2e35));
        g.fillRect(bar);
        g.setColour(juce::Colour(0xffe0a040));
        g.fillRect(bar.withWidth(bar.getWidth() * juce::jlimit(0.0f, 1.0f, reduction / 24.0f)));
    }

private:
    juce::String title;
    float reduction = 0.0f;
};

} // namespace ui

class MixBusEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MixBusEditor(MixBusProcessor&);
    ~MixBusEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void saveUserPreset();
    void loadUserPreset();

    MixBusProcessor& proc;

    ui::KnobBox inputK, preLowK, preMidK, preHighK, amountK, widthK, limiterK, outputK;
    ui::MeterView inMeter, outMeter;
    ui::GRView grLow, grMid, grHigh, grLim;

    juce::TextButton mbButton, scButton, limButton, saveButton, loadButton;
    juce::ComboBox presetBox;
    juce::Label titleLabel, corrLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> mbAtt, scAtt, limAtt;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixBusEditor)
};
