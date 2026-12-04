#include "PluginEditor.h"

namespace
{
    struct KnobDef
    {
        const char* id;
        const char* name;
        const char* suffix;
    };

    const KnobDef knobDefs[] = {
        { "lowcut",   "LOW CUT",  " Hz" },
        { "clean",    "CLEAN",    " %"  },
        { "presence", "PRESENCE", " %"  },
        { "air",      "AIR",      " %"  },
        { "exciter",  "EXCITER",  " %"  },
        { "width",    "WIDTH",    " %"  },
        { "mix",      "MIX",      " %"  },
        { "output",   "OUTPUT",   " dB" }
    };
}

CrystalAudioProcessorEditor::CrystalAudioProcessorEditor (CrystalAudioProcessor& p)
    : AudioProcessorEditor (&p), crystalProcessor (p)
{
    setLookAndFeel (&lookAndFeel);

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        const auto& def = knobDefs[i];

        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 22);
        k.slider.setTextValueSuffix (def.suffix);
        k.slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        addAndMakeVisible (k.slider);

        k.label.setText (def.name, juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        k.label.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
        addAndMakeVisible (k.label);

        k.attachment = std::make_unique<Attachment> (crystalProcessor.apvts, def.id, k.slider);
    }

    setSize (640, 440);
}

CrystalAudioProcessorEditor::~CrystalAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void CrystalAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0c1620), 0.0f, 0.0f,
                                             juce::Colour (0xff04080c), 0.0f, (float) getHeight(), false));
    g.fillAll();

    g.setColour (juce::Colour (0xff5fe3ff));
    g.setFont (juce::Font (juce::FontOptions (30.0f, juce::Font::bold)));
    g.drawText ("CRYSTAL", 0, 14, getWidth(), 36, juce::Justification::centred);

    g.setColour (juce::Colour (0xff6c8fa0));
    g.setFont (juce::Font (juce::FontOptions (13.0f)));
    g.drawText ("clarity  -  air  -  width", 0, 50, getWidth(), 20, juce::Justification::centred);
}

void CrystalAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (20);
    area.removeFromTop (70);

    const int cols = 4;
    const int rows = 2;
    const int cellW = area.getWidth() / cols;
    const int cellH = area.getHeight() / rows;

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const int col = (int) i % cols;
        const int row = (int) i / cols;

        auto cell = juce::Rectangle<int> (area.getX() + col * cellW, area.getY() + row * cellH, cellW, cellH).reduced (8);
        knobs[i].label.setBounds (cell.removeFromTop (20));
        knobs[i].slider.setBounds (cell);
    }
}
