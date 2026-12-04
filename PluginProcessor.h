#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

//==============================================================================
// Crystal - эффект "кристальный звук":
//   Low Cut -> Clean (вырезает муть) -> Presence (чёткость) -> Air (воздух)
//   -> Exciter (гармоники в верхах) -> Width (стерео) -> Mix -> Output
//==============================================================================
class CrystalAudioProcessor : public juce::AudioProcessor
{
public:
    CrystalAudioProcessor();
    ~CrystalAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Crystal"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;

private:
    using Filter = juce::dsp::IIR::Filter<float>;
    using Coeffs = juce::dsp::IIR::Coefficients<float>;
    using StereoFilter = juce::dsp::ProcessorDuplicator<Filter, Coeffs>;

    void updateFilters();

    StereoFilter lowCutFilter, cleanFilter, presenceFilter, airFilter;
    StereoFilter exciterHp1, exciterHp2;

    juce::AudioBuffer<float> dryBuffer, exciterBuffer;
    juce::SmoothedValue<float> mixSmoothed, widthSmoothed, outputSmoothed, exciterSmoothed;

    double currentSampleRate = 44100.0;
    float lastLowCut = -1.0f, lastClean = -1.0f, lastPresence = -1.0f, lastAir = -1.0f;
    bool filtersDirty = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CrystalAudioProcessor)
};
