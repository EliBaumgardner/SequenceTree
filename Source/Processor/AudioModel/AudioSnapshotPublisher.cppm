export module SequenceTree.Processor:AudioSnapshotPublisher;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

import :TraversalRuleState;

/*
    AudioSnapshotPublisher pairs the playback graph with the rule that should direct its voices.
    The audio thread receives the pair at the start of a block. Moving a note can replace the
    graph while preserving the script's counters. Loading a patch holds back the new graph until
    its own rule or the built-in fallback is ready. If loading stops before either was published,
    the new graph goes out with the built-in rule; otherwise every later edit would be held back
    too and never reach playback.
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

    int scriptRuleId = TraversalInfo::noActiveRuleId;
};

export class AudioSnapshotPublisher
{
public:

    void publish      (std::unique_ptr<Snapshot> snapshot);
    void publishScript(std::shared_ptr<ScriptProgram> script, int ruleId = TraversalInfo::noActiveRuleId);
    void publishGraphs(std::vector<GraphUpdate> updates, std::vector<std::shared_ptr<const GraphSnapshot::Node>> refreshedNodes);
    void finishRestore(std::shared_ptr<ScriptProgram> script, int ruleId);

    std::unique_ptr<Snapshot> beginEdit() const;

    struct RestoreScope
    {
        explicit RestoreScope(AudioSnapshotPublisher& publisher);
        ~RestoreScope();

        RestoreScope           (const RestoreScope&) = delete;
        RestoreScope& operator=(const RestoreScope&) = delete;

        AudioSnapshotPublisher& publisher;
    };

    JuceKit::SnapshotPublisher<Snapshot> handOff;

    bool restoring = false;

private:

    static std::optional<NodeInfo::Id> findStartRootId(const GraphSnapshot::NodeMap& nodes);

    static void mergeReplacementNodes(const Snapshot& edit, GraphSnapshot::NodeMap& merged, std::vector<std::shared_ptr<const GraphSnapshot::Node>>& replacementNodes,
                                      const std::unordered_set<NodeInfo::Id>& replacedGraphIds);

    std::unique_ptr<Snapshot> heldSnapshot;
};
