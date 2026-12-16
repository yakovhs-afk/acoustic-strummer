#include "PluginProcessor.h"

AcousticStrummerProcessor::AcousticStrummerProcessor()
   #if JucePlugin_IsMidiEffect
    : AudioProcessor (BusesProperties()),
   #else
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
   #endif
      params (*this, nullptr, "PARAMS", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout AcousticStrummerProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    StringArray patternNames;
    for (const auto& p : strum::getPatterns())
        patternNames.add (p.name);

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "pattern", 1 }, "Pattern", patternNames, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "strum", 1 }, "Strum Speed",
                                                      NormalisableRange<float> (5.0f, 120.0f, 1.0f), 30.0f,
                                                      AudioParameterFloatAttributes().withLabel ("ms")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "humanize", 1 }, "Humanize",
                                                      NormalisableRange<float> (0.0f, 100.0f, 1.0f), 25.0f,
                                                      AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "swing", 1 }, "Swing",
                                                      NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f,
                                                      AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "velocity", 1 }, "Velocity", 1, 127, 100));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "capo", 1 }, "Capo", 0, 7, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "voicing", 1 }, "Voicing",
                                                       StringArray { "Guitar Shape", "As Played" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "latch", 1 }, "Latch", false));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "channel", 1 }, "Output Channel", 1, 16, 1));

    return layout;
}

void AcousticStrummerProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
}

void AcousticStrummerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();

    if (wasBypassed)
    {
        engine.reset();
        wasBypassed = false;
    }

    strum::Settings st;
    st.pattern     = (int) params.getRawParameterValue ("pattern")->load();
    st.strumMs     = params.getRawParameterValue ("strum")->load();
    st.humanize    = params.getRawParameterValue ("humanize")->load() / 100.0f;
    st.swing       = params.getRawParameterValue ("swing")->load() / 100.0f;
    st.velocity    = (int) params.getRawParameterValue ("velocity")->load();
    st.capo        = (int) params.getRawParameterValue ("capo")->load();
    st.voicingMode = (int) params.getRawParameterValue ("voicing")->load();
    st.latch       = params.getRawParameterValue ("latch")->load() > 0.5f;
    st.channel     = (int) params.getRawParameterValue ("channel")->load();

    strum::Transport tr;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm())
                tr.bpm = *bpm;
            if (auto ppq = pos->getPpqPosition())
            {
                tr.ppq = *ppq;
                tr.playing = pos->getIsPlaying();
            }
        }
    }

    engine.process (midi, buffer.getNumSamples(), tr, st);
}

void AcousticStrummerProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();
    if (! wasBypassed)
    {
        engine.panic (midi);
        wasBypassed = true;
    }
}

juce::AudioProcessorEditor* AcousticStrummerProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor (*this);
}

void AcousticStrummerProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = params.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void AcousticStrummerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (params.state.getType()))
            params.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AcousticStrummerProcessor();
}
