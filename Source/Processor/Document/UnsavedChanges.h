#pragma once

#include <juce_data_structures/juce_data_structures.h>

#include <atomic>
#include <functional>
#include <vector>

/*
    Whether the open patch has changed since it was last written to its file or loaded from it.
    hasChanges turns true when any tree added with watch has a property or child added, removed,
    moved or changed, and every change from false to true or back sends a change message to the
    listeners, which is how the patch controls grey their save button. setHasChanges is also how a
    caller says the document now matches its file (false) or differs from it (true).

    PluginDocument owns one and watches the graph, traversal rules, colour presets and canvas
    settings. applyRestoredState and savePatchFile set it false after a load or a save. The patch
    tree is not watched, because renaming a patch moves its file at once, and neither are the host
    parameters: the audio thread may change them, and a change message allocates.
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
