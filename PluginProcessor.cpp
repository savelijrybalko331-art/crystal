#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout CrystalAudioProcessor::createParameterLayout()
{
    using P = juce::AudioParameterFloat;
    using Attr = juce::AudioParameterFloatAttributes;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto asInt   = [] (float v, int) { return juce::String (juce::roundToInt (v)); };
    auto asOne   = [] (float v, int) { return juce::String (v, 1); };
    auto fromTxt = [] (const juce::String& t) { return t.getFloatValue(); };

    // Low Cut: 20..300 Hz
    layout.add (std::make_unique<P> (juce::ParameterID { "lowcut", 1 }, "Low Cut",
                                     juce::NormalisableRange<float> (20.0f, 300.0f, 1.0f, 0.4f), 30.0f,
                                     Attr().withStringFromValueFunction (asInt).withValueFromStringFunction (fromTxt)));

    auto addPercent = [&] (const char* id, const char* name, float def, float maxValue)
    {
        layout.add (std::make_unique<P> (juce::ParameterID { id, 1 }, name,
                                         juce::NormalisableRange<float> (0.0f, maxValue, 1.0f), def,
                                         Attr().withStringFromValueFunction (asInt).withValueFromStringFunction (fromTxt)));
    };

    addPercent ("clean",    "Clean",    25.0f, 100.0f);
    addPercent ("presence", "Presence", 20.0f, 100.0f);
    addPercent ("air",      "Air",      30.0f, 100.0f);
    addPercent ("exciter",  "Exciter",  15.0f, 100.0f);
    addPercent ("width",    "Width",   100.0f, 200.0f);
    addPercent ("mix",      "Mix",     100.0f, 100.0f);

    layout.add (std::make_unique<P> (juce::ParameterID { "output", 1 }, "Output",
                                     juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
                                     Attr().withStringFromValueFunction (asOne).withValueFromStringFunction (fromTxt)));

    return layout;
}

//==============================================================================
CrystalAudioProcessor::CrystalAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

bool CrystalAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

//==============================================================================
void CrystalAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };

    lowCutFilter.prepare (spec);
    cleanFilter.prepare (spec);
    presenceFilter.prepare (spec);
    airFilter.prepare (spec);
    exciterHp1.prepare (spec);
    exciterHp2.prepare (spec);

    const auto exciterFreq = (float) juce::jmin (4000.0, sampleRate * 0.45);
    *exciterHp1.state = *Coeffs::makeHighPass (sampleRate, exciterFreq, 0.707f);
    *exciterHp2.state = *Coeffs::makeHighPass (sampleRate, exciterFreq, 0.707f);

    dryBuffer.setSize (2, samplesPerBlock);
    exciterBuffer.setSize (2, samplesPerBlock);

    mixSmoothed.reset (sampleRate, 0.05);
    widthSmoothed.reset (sampleRate, 0.05);
    outputSmoothed.reset (sampleRate, 0.05);
    exciterSmoothed.reset (sampleRate, 0.05);

    mixSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("mix") / 100.0f);
    widthSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("width") / 100.0f);
    outputSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain ((float) *apvts.getRawParameterValue ("output")));
    exciterSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("exciter") / 100.0f * 0.35f);

    filtersDirty = true;
}

//==============================================================================
void CrystalAudioProcessor::updateFilters()
{
    const float lowCut   = *apvts.getRawParameterValue ("lowcut");
    const float clean    = *apvts.getRawParameterValue ("clean");
    const float presence = *apvts.getRawParameterValue ("presence");
    const float air      = *apvts.getRawParameterValue ("air");

    const double nyquistSafe = currentSampleRate * 0.45;

    if (filtersDirty || lowCut != lastLowCut)
    {
        *lowCutFilter.state = *Coeffs::makeHighPass (currentSampleRate, lowCut, 0.707f);
        lastLowCut = lowCut;
    }

    if (filtersDirty || clean != lastClean)
    {
        // Мягкий провал в районе 300 Гц: убирает "муть" и "коробку"
        const float gainDb = -clean / 100.0f * 6.0f;
        *cleanFilter.state = *Coeffs::makePeakFilter (currentSampleRate, (float) juce::jmin (300.0, nyquistSafe), 0.9f,
                                                      juce::Decibels::decibelsToGain (gainDb));
        lastClean = clean;
    }

    if (filtersDirty || presence != lastPresence)
    {
        // Подъём в районе 3.5 кГц: чёткость, разборчивость
        const float gainDb = presence / 100.0f * 5.0f;
        *presenceFilter.state = *Coeffs::makePeakFilter (currentSampleRate, (float) juce::jmin (3500.0, nyquistSafe), 0.8f,
                                                         juce::Decibels::decibelsToGain (gainDb));
        lastPresence = presence;
    }

    if (filtersDirty || air != lastAir)
    {
        // Высокая полка от 10 кГц: "воздух" и блеск
        const float gainDb = air / 100.0f * 8.0f;
        *airFilter.state = *Coeffs::makeHighShelf (currentSampleRate, (float) juce::jmin (10000.0, nyquistSafe), 0.6f,
                                                   juce::Decibels::decibelsToGain (gainDb));
        lastAir = air;
    }

    filtersDirty = false;
}

//==============================================================================
void CrystalAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();

    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    updateFilters();

    // Сухой сигнал для регулятора Mix
    dryBuffer.makeCopyOf (buffer, true);

    // --- Эквализация ---
    {
        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> context (block);
        lowCutFilter.process (context);
        cleanFilter.process (context);
        presenceFilter.process (context);
        airFilter.process (context);
    }

    // --- Exciter: берём верха, слегка насыщаем, добавляем обратно ---
    exciterBuffer.makeCopyOf (buffer, true);
    {
        juce::dsp::AudioBlock<float> block (exciterBuffer);
        juce::dsp::ProcessContextReplacing<float> context (block);
        exciterHp1.process (context);

        constexpr float drive = 3.0f;
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = exciterBuffer.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
            {
                const float v = d[i] * drive;
                d[i] = std::tanh (v) + 0.25f * v * v;
            }
        }

        exciterHp2.process (context); // убираем всё, что ниже верхов (в т.ч. постоянную составляющую)
    }

    exciterSmoothed.setTargetValue (*apvts.getRawParameterValue ("exciter") / 100.0f * 0.35f);
    mixSmoothed.setTargetValue (*apvts.getRawParameterValue ("mix") / 100.0f);
    widthSmoothed.setTargetValue (*apvts.getRawParameterValue ("width") / 100.0f);
    outputSmoothed.setTargetValue (juce::Decibels::decibelsToGain ((float) *apvts.getRawParameterValue ("output")));

    auto* l  = buffer.getWritePointer (0);
    auto* r  = buffer.getWritePointer (1);
    auto* dl = dryBuffer.getReadPointer (0);
    auto* dr = dryBuffer.getReadPointer (1);
    auto* el = exciterBuffer.getReadPointer (0);
    auto* er = exciterBuffer.getReadPointer (1);

    for (int i = 0; i < numSamples; ++i)
    {
        const float exc    = exciterSmoothed.getNextValue();
        const float mix    = mixSmoothed.getNextValue();
        const float width  = widthSmoothed.getNextValue();
        const float outGain = outputSmoothed.getNextValue();

        float wetL = l[i] + el[i] * exc;
        float wetR = r[i] + er[i] * exc;

        // Ширина стерео (mid/side)
        const float mid  = (wetL + wetR) * 0.5f;
        const float side = (wetL - wetR) * 0.5f * width;
        wetL = mid + side;
        wetR = mid - side;

        l[i] = (dl[i] * (1.0f - mix) + wetL * mix) * outGain;
        r[i] = (dr[i] * (1.0f - mix) + wetR * mix) * outGain;
    }
}

//==============================================================================
juce::AudioProcessorEditor* CrystalAudioProcessor::createEditor()
{
    return new CrystalAudioProcessorEditor (*this);
}

void CrystalAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void CrystalAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CrystalAudioProcessor();
}
