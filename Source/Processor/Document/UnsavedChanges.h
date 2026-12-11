#pragma once

#include <juce_data_structures/juce_data_structures.h>

#include <atomic>
#include <functional>
#include <vector>

/*
    Whether the open patch differs from its file. It watches the graph, rules, colour presets,
    canvas settings and the patch's ornament libraries, turns on at any change to them, and tells
    its listeners whenever it turns on or off, which is how the save button greys out, and again
    after each further change while it is on, which is how the processor tells the host that its
    project has something new to save. Loading and saving turn it off. Choosing which ornament to
    edit is not a change. The patch's own name and file are not watched, since renaming moves the
    file at once, and nor are the host parameters, which the audio thread may change while a
    change message would allocate.

    PluginDocument owns it.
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
