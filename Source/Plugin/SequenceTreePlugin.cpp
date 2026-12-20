module SequenceTree.Plugin;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.Processor;
import std;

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
