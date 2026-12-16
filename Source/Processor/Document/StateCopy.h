 #pragma once

#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <vector>

/*
    StateCopy lets a plugin host request a save from a thread that cannot read the editable
    PluginDocument. The message thread builds a complete copy after edits pause. Other threads can
    read that copy without accessing the live document.

    When the copy is behind, the requesting thread can wait briefly for a refresh. If the message
    thread cannot finish in time, the host receives the last complete copy.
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
