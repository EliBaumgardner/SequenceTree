export module SequenceTree.Plugin:SequenceTreePlugin;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

/*
    SequenceTreePlugin connects the processor to the host and creates the editor on request. The
    plugin keeps the rules terminal alive between editor windows. When the plugin declares no MIDI
    output to the host, it clears the host buffer after the processor has sent live notes to the
    virtual port.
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
