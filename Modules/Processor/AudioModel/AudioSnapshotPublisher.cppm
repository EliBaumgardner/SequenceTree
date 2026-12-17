module;

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <unordered_set>


export module SequenceTree.Processor:AudioSnapshotPublisher;

import SequenceTree.Core;
import SequenceTree.Libraries;

import :TraversalRuleState;

/*
    AudioSnapshotPublisher gives playback a consistent view of the graph and the compiled
    traversal rule for each audio block, the interval processed by one call to
    SequenceTreeAudioProcessor::processBlock. The message thread publishes a new Snapshot when the
    graph or active rule changes.

    AudioSnapshotPublisher::beginBlock gives the audio thread a pointer that remains valid until
    endBlock. The message thread retains any replaced snapshot that playback might still be using,
    keeping memory cleanup off the audio thread.

    Edits to a rule can finish compiling after the user changes the rule again. The publisher
    checks the result against the current rule before making the script available to playback.
*/

export struct GraphUpdate {

    int graphId = 0;

    GraphSnapshot::NodeMap nodes;
};

export struct Snapshot {

    std::shared_ptr<GraphSnapshot::NodeMap> globalNodes;
    std::shared_ptr<ScriptProgram>          traversalScript;

    std::uint64_t generation = 0;
};

export class AudioSnapshotPublisher : private juce::ValueTree::Listener,
                               private juce::Timer
{
public:

    struct Compilation;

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

    std::shared_ptr<Compilation> requestCompilation(int ruleId, const juce::String& source);

    std::shared_ptr<Snapshot> beginEdit() const;

    const Snapshot* getPublished() const { return publishedSnapshot.get(); }

    using juce::Timer::isTimerRunning;

    struct Compilation
    {
        int ruleId = TraversalRuleState::noActiveRuleId;

        juce::String source;

        ScriptCompileResult result;

        std::atomic<bool> ready { false };
    };

    static constexpr int resultPollMs = 10;

    std::function<void(int, const ScriptProgram&)> onScriptPublished;

private:

    void valueTreeChildAdded       (juce::ValueTree& parent, juce::ValueTree& child)                 override;
    void valueTreeChildRemoved     (juce::ValueTree& parent, juce::ValueTree& child, int childIndex) override;
    void valueTreeChildOrderChanged(juce::ValueTree& parent, int oldIndex, int newIndex)             override;
    void valueTreePropertyChanged  (juce::ValueTree& tree, const juce::Identifier& property)         override;

    void timerCallback () override;

    void publishCompiledRule(const ScriptCompileResult& result);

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

    std::unique_ptr<juce::ThreadPool> compiler;

    std::weak_ptr<Compilation> recentCompilation;

    std::shared_ptr<Compilation> pendingPublication;

    std::vector<RetiredSnapshot> retiredSnapshots;

    std::uint64_t snapshotGeneration = 0;

    int compiledRuleId = TraversalRuleState::noActiveRuleId;

    juce::String compiledRuleSource;
};
