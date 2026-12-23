export module SequenceTree.Plugin:SequenceTreePlugin;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

/*
    SequenceTreePlugin is the object the host creates through createPluginFilter: the processor
    with its editor attached. The processor never names the editor, so it builds and links on its
    own, and only this class joins the two.

    The plugin declares no MIDI output, because the notes leave through VirtualMidiOutput, and a
    host that also forwarded them would play every note twice. SequenceTreePlugin::processBlock
    therefore empties the host's buffer once the processor has mirrored the block to the port.

    The plugin also owns the project terminal. The shell keeps running while the editor is closed
    and stops when the host deletes the plugin.
*/

export class SequenceTreePlugin : public SequenceTreeAudioProcessor
{
public:

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]] override;

    void processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]] override;

    juce::AudioProcessorEditor* createEditor() override;
    bool                        hasEditor   () const override;

private:

    KitUI::TerminalSession projectTerminal;
};
