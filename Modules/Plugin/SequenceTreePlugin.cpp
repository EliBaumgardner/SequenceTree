module;

#include <juce_audio_processors/juce_audio_processors.h>

#include <cstddef>

module SequenceTree.Plugin;

import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.Editor;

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
