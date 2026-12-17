module;

#include <ArsNovaUI/Terminal/TerminalSession.h>
#include <juce_audio_processors/juce_audio_processors.h>

export module SequenceTree.Plugin:SequenceTreePlugin;

import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.Standard;

/*
    SequenceTreePlugin is the object the host creates through createPluginFilter: the processor
    with its editor attached. The processor never names the editor, so it builds and links on its
    own, and only this class joins the two.

    The plugin also owns the project terminal. The shell keeps running while the editor is closed
    and stops when the host deletes the plugin.
*/

export class SequenceTreePlugin : public SequenceTreeAudioProcessor
{
public:

    juce::AudioProcessorEditor* createEditor() override;
    bool                        hasEditor   () const override;

private:

    ArsNovaUI::TerminalSession projectTerminal;
};
