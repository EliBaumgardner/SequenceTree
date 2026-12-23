export module SequenceTree.Processor:UnsavedChanges;

import "Libraries/JuceProcessor.h";
import std;

/*
    UnsavedChanges watches everything written to a patch file: the parts of PluginDocument and the
    plugin parameters, which SequenceTreeAudioProcessor registers. The first edit enables saving in
    PatchControls. Further edits of the document still notify SequenceTreeAudioProcessor so the host
    knows the state has changed again. The host already follows its own parameters, so automating
    one notifies it only the first time.

    Saving or loading clears the flag. Choosing which ornament to edit leaves the saved content
    unchanged.
*/

export class UnsavedChanges : public juce::ValueTree::Listener, public juce::ChangeBroadcaster
{
public:

    void setHasChanges(bool changed);

    void valueTreePropertyChanged   (juce::ValueTree& tree, const juce::Identifier& property) override;
    void valueTreeChildAdded        (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved      (juce::ValueTree& parent, juce::ValueTree& child, int index) override;
    void valueTreeChildOrderChanged (juce::ValueTree& parent, int oldIndex, int newIndex) override;

    std::atomic<bool> hasChanges { false };
};
