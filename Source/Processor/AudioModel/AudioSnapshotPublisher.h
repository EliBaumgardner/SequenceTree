#pragma once

#include "Core/Model/GraphSnapshot.h"
#include "Core/Script/ScriptCompiler.h"
#include "Core/Script/ScriptProgram.h"
#include "Processor/Document/Rules/TraversalRuleState.h"

#include <juce_data_structures/juce_data_structures.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

/*
    The hand-off of everything the audio thread reads - the graph and the compiled traversal script
    - from the message thread that builds it. Playback reads one unchanging snapshot per block; to
    change what it sees, the message thread copies the snapshot, replaces a part and publishes the
    copy. It also decides which root playback starts from.

    It watches the traversal rules itself, so a rule made live, deleted or restored by undo reaches
    playback whether or not the rules window is open. It republishes only when the playing rule or
    its text has actually changed - at once, or shortly after typing pauses - so editing other rules
    never resets the playing script's variables. Each script it publishes is announced, with the
    rule it came from, to whoever listens, which is how the rules window learns which rule the
    prints and faults of the playing script belong to.

    The compiled script is a Luau program the audio thread changes as it runs, so a snapshot holds
    it by shared pointer and every snapshot published until the next compile holds the same one.
    The audio thread must never free memory, so a replaced snapshot is freed only when no block is
    running, and is kept until a later publish otherwise; a program is closed when the last
    snapshot holding it is freed. The processor owns it, and publishing happens on the message
    thread only.
*/

struct GraphUpdate {

    int graphId = 0;

    GraphSnapshot::NodeMap nodes;
};

struct Snapshot {

    std::shared_ptr<GraphSnapshot::NodeMap> globalNodes;
    std::shared_ptr<ScriptProgram>          traversalScript;

    std::uint64_t generation = 0;
};

class AudioSnapshotPublisher : private juce::ValueTree::Listener,
                               private juce::Timer
{
public:

    explicit AudioSnapshotPublisher(TraversalRuleState& traversalRuleState);
    ~AudioSnapshotPublisher() override;

    const Snapshot* beginBlock()
    {
        blockEpoch.fetch_add(1, std::memory_order_seq_cst);
        return currentSnapshot.load(std::memory_order_seq_cst);
    }

    void endBlock()
    {
        blockEpoch.fetch_add(1, std::memory_order_seq_cst);
    }

    void publish      (std::shared_ptr<Snapshot> snapshot);
    void publishScript(std::shared_ptr<ScriptProgram> script);
    void publishGraphs(std::vector<GraphUpdate> updates);

    ScriptCompileResult publishActiveTraversalRule();

    std::shared_ptr<Snapshot> beginEdit() const;

    const Snapshot* getPublished() const { return publishedSnapshot.get(); }

    using juce::Timer::isTimerRunning;

    std::function<void(int, const ScriptProgram&)> onScriptPublished;

private:

    void valueTreeChildAdded       (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved     (juce::ValueTree& parent, juce::ValueTree& child, int childIndex) override;
    void valueTreeChildOrderChanged(juce::ValueTree& parent, int oldIndex, int newIndex) override;
    void valueTreePropertyChanged  (juce::ValueTree& tree, const juce::Identifier& property) override;

    void timerCallback () override;

    void publishChangedTraversalRule();
    void collectRetiredSnapshots    ();

    static int  findStartRootId      (const GraphSnapshot::NodeMap& nodes);
    static void mergeReplacementNodes(const Snapshot& edit, GraphSnapshot::NodeMap& merged, std::vector<std::shared_ptr<const GraphSnapshot::Node>>& replacementNodes,
                                      const std::unordered_set<int>& replacedGraphIds);

    struct RetiredSnapshot
    {
        std::shared_ptr<Snapshot> snapshot;

        std::uint64_t retiredAtEpoch = 0;
    };

    static constexpr int sourceDebounceMs = 250;

    TraversalRuleState& traversalRuleState;

    std::atomic<Snapshot*>     currentSnapshot { nullptr };
    std::atomic<std::uint64_t> blockEpoch { 0 };

    std::shared_ptr<Snapshot> publishedSnapshot;

    std::vector<RetiredSnapshot> retiredSnapshots;

    std::uint64_t snapshotGeneration = 0;

    int compiledRuleId = TraversalRuleState::noActiveRuleId;

    juce::String compiledRuleSource;
};
