module SequenceTree.Plugin;

import "JuceKit/TrustedNonblocking.h";
import "JuceKit/JuceProcessor.h";
import SequenceTree.Editor;

void SequenceTreePlugin::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    TRUSTED_NONBLOCKING(const bool declaresMidiOutput = producesMidi());

    SequenceTreeAudioProcessor::processBlock(buffer, midiMessages);

    if (! declaresMidiOutput) {
        TRUSTED_NONBLOCKING(midiMessages.clear());
    }
}

void SequenceTreePlugin::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    TRUSTED_NONBLOCKING(const bool declaresMidiOutput = producesMidi());

    SequenceTreeAudioProcessor::processBlockBypassed(buffer, midiMessages);

    if (! declaresMidiOutput) {
        TRUSTED_NONBLOCKING(midiMessages.clear());
    }
}

juce::AudioProcessorEditor* SequenceTreePlugin::createEditor()
{
    return new SequenceTreeAudioProcessorEditor (*this, projectTerminal);
}

bool SequenceTreePlugin::hasEditor() const
{
    return true;
}

extern "C++"
{
    juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
    {
        return new SequenceTreePlugin();
    }
}
