#pragma once

#include <juce_data_structures/juce_data_structures.h>

#include <atomic>
#include <functional>
#include <vector>

/*
    UnsavedChanges watches the parts of PluginDocument that are written to a patch file. The first
    edit enables saving in PatchControls. Further edits still notify SequenceTreeAudioProcessor so
    the host knows the state has changed again.

    Saving or loading clears the flag. Choosing which ornament to edit leaves the saved content
    unchanged.
*/

class UnsavedChanges : public juce::ValueTree::Listener, public juce::ChangeBroadcaster
{
public:

    ~UnsavedChanges() override;

    void watch         (juce::ValueTree& tree);
    void setHasChanges (bool changed);

    void valueTreePropertyChanged   (juce::ValueTree& tree, const juce::Identifier& property) override;
    void valueTreeChildAdded        (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved      (juce::ValueTree& parent, juce::ValueTree& child, int index) override;
    void valueTreeChildOrderChanged (juce::ValueTree& parent, int oldIndex, int newIndex) override;

    std::atomic<bool> hasChanges { false };

private:

    std::vector<std::reference_wrapper<juce::ValueTree>> watchedTrees;
};
