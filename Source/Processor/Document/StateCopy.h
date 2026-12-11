 #pragma once

#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <vector>

/*
    A copy of the plugin's saved state, for a host that asks for the state on a thread of its own.
    The document may only be read on the message thread, so that thread builds the whole state
    there and a reader on any other thread takes the latest finished copy under the lock instead
    of touching the document. A copy is never changed once it is published, so it can be read after
    the lock is let go; a reader that needs to change it copies it first.

    Building the state copies the whole document, so it is not done on every edit. Each change to a
    watched tree is only counted; the copy is built again once the changes have stopped for a
    moment, and at once when a reader that finds it behind asks for it, which the reader then waits
    a short while for. If the message thread cannot answer in that time the reader takes the copy
    it has, which is at most the last moment of editing behind.

    PluginDocument owns it and has it watch every tree a save writes. The processor supplies how a
    state is built, and reads the copy when the host saves off the message thread.
*/

class StateCopy : public juce::AsyncUpdater, private juce::ValueTree::Listener, private juce::Timer
{
public:

    StateCopy ();
    ~StateCopy() override;

    void watch            (juce::ValueTree& tree);
    void handleAsyncUpdate() override;

    static constexpr int settleMs      = 250;
    static constexpr int refreshWaitMs = 250;

    std::function<juce::ValueTree()> buildState;

    juce::CriticalSection lock;

    juce::ValueTree latest;

    juce::WaitableEvent refreshed;

    std::atomic<std::uint64_t> changes       { 0 };
    std::atomic<std::uint64_t> copiedChanges { 0 };

private:

    void timerCallback() override;

    void valueTreePropertyChanged  (juce::ValueTree& tree, const juce::Identifier& property)    override;
    void valueTreeChildAdded       (juce::ValueTree& parent, juce::ValueTree& child)            override;
    void valueTreeChildRemoved     (juce::ValueTree& parent, juce::ValueTree& child, int index) override;
    void valueTreeChildOrderChanged(juce::ValueTree& parent, int oldIndex, int newIndex)        override;

    std::vector<std::reference_wrapper<juce::ValueTree>> watchedTrees;

    std::uint64_t changesAtLastTick = 0;
};
