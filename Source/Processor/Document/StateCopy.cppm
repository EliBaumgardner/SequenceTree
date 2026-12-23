export module SequenceTree.Processor:StateCopy;

import "Libraries/JuceProcessor.h";
import std;

/*
    StateCopy lets a plugin host request a save from a thread that cannot read the editable
    PluginDocument. The message thread builds a complete copy after edits pause. Other threads can
    read that copy without accessing the live document.

    When the copy is behind, StateCopy::copyForOtherThread waits briefly for the message thread to
    refresh it. If the message thread cannot finish in time, the host receives the last complete
    copy.
*/

export class PluginDocument;

export class StateCopy : public juce::AsyncUpdater, private juce::ValueTree::Listener, private juce::Timer
{
public:

    StateCopy ();
    ~StateCopy() override;

    void handleAsyncUpdate() override;

    juce::ValueTree copyForOtherThread();

    static constexpr int settleMs      = 250;
    static constexpr int refreshWaitMs = 250;

    std::function<juce::ValueTree()> buildState;

    std::atomic<std::uint64_t> changes       { 0 };
    std::atomic<std::uint64_t> copiedChanges { 0 };

private:

    friend class PluginDocument;

    void timerCallback() override;

    void valueTreePropertyChanged  (juce::ValueTree& tree, const juce::Identifier& property)    override;
    void valueTreeChildAdded       (juce::ValueTree& parent, juce::ValueTree& child)            override;
    void valueTreeChildRemoved     (juce::ValueTree& parent, juce::ValueTree& child, int index) override;
    void valueTreeChildOrderChanged(juce::ValueTree& parent, int oldIndex, int newIndex)        override;

    juce::CriticalSection lock;

    juce::ValueTree latest;

    juce::WaitableEvent refreshed;

    std::uint64_t changesAtLastTick = 0;
};
