export module SequenceTree.Processor:AudioSnapshotPublisher;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :TraversalRuleState;

/*
    AudioSnapshotPublisher gives playback a consistent view of the graph and the compiled
    traversal rule for each audio block, the interval processed by one call to
    SequenceTreeAudioProcessor::processBlock. The message thread publishes a new Snapshot when the
    graph or active rule changes.

    AudioSnapshotPublisher::beginBlock gives the audio thread a pointer that remains valid until
    endBlock. The message thread retains any replaced snapshot that playback might still be using,
    keeping memory cleanup off the audio thread.

    RTGraphBuilder publishes graphs through AudioSnapshotPublisher::publishGraphs and
    ActiveRulePublisher publishes the compiled rule through AudioSnapshotPublisher::publishScript.

    While SequenceTreeAudioProcessor::applyRestoredState loads a patch, everything published after
    AudioSnapshotPublisher::beginRestore is held back. AudioSnapshotPublisher::finishRestore then
    publishes the new graph and the new script in one Snapshot with a higher restoreCount. A
    Snapshot without a script makes playback use the built-in TraversalRule.
*/

export struct GraphUpdate {

    NodeInfo::Id graphId {};

    GraphSnapshot::NodeMap nodes;
};

export struct Snapshot {

    std::shared_ptr<GraphSnapshot::NodeMap> globalNodes;
    std::shared_ptr<ScriptProgram>          traversalScript;

    std::uint64_t generation   = 0;
    std::uint64_t restoreCount = 0;

    int scriptRuleId = TraversalRuleState::noActiveRuleId;
};

export class AudioSnapshotPublisher : private juce::Timer
{
public:

    AudioSnapshotPublisher() = default;
    ~AudioSnapshotPublisher() override;

    const Snapshot* beginBlock() noexcept [[clang::nonblocking]]
    {
        blockEpoch.fetch_add(1, std::memory_order_seq_cst);
        return currentSnapshot.load(std::memory_order_seq_cst);
    }

    void endBlock() noexcept [[clang::nonblocking]]
    {
        blockEpoch.fetch_add(1, std::memory_order_seq_cst);
    }

    void publish      (std::shared_ptr<Snapshot> snapshot);
    void publishScript(std::shared_ptr<ScriptProgram> script, int ruleId = TraversalRuleState::noActiveRuleId);
    void publishGraphs(std::vector<GraphUpdate> updates);

    void beginRestore ();
    void finishRestore(std::shared_ptr<ScriptProgram> script, int ruleId);

    std::shared_ptr<Snapshot> beginEdit() const;

    const Snapshot* getPublished() const { return publishedSnapshot.get(); }

    bool restoring = false;

private:

    void timerCallback          () override;
    void collectRetiredSnapshots();

    static std::optional<NodeInfo::Id> findStartRootId(const GraphSnapshot::NodeMap& nodes);

    static void mergeReplacementNodes(const Snapshot& edit, GraphSnapshot::NodeMap& merged, std::vector<std::shared_ptr<const GraphSnapshot::Node>>& replacementNodes,
                                      const std::unordered_set<NodeInfo::Id>& replacedGraphIds);

    struct RetiredSnapshot
    {
        std::shared_ptr<Snapshot> snapshot;

        std::uint64_t retiredAtEpoch = 0;
    };

    static constexpr int retiredCheckMs = 250;

    std::atomic<Snapshot*>     currentSnapshot { nullptr };
    std::atomic<std::uint64_t> blockEpoch { 0 };

    std::shared_ptr<Snapshot> publishedSnapshot;
    std::shared_ptr<Snapshot> heldSnapshot;

    std::vector<RetiredSnapshot> retiredSnapshots;

    std::uint64_t snapshotGeneration = 0;
};
