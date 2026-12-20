export module SequenceTree.Core:TraversalLogic;

import std;

import :BoundedList;
import :ChildSelector;
import :GraphSnapshot;
import :ModulatorWalk;
import :ScriptRun;

/*
    TraversalLogic tracks one traversal, a walk from a root node through the graph.
    TraversalLogic::advance uses the active script or the built-in TraversalRule to decide where
    the walk goes next. TraversalDispatcher turns the resulting step into playback and canvas
    updates.

    TraversalLogic::peekNextTarget lets playback ask where a step would lead without moving the
    traversal.
*/

export class TraversalLogic {
public:

    struct StepResult;

    constexpr TraversalLogic() = default;

    void reset       (NodeInfo::Id root, const TraversalInfo::Settings& newTraversal)                    noexcept [[clang::nonblocking]];
    void begin       (const GraphSnapshot::NodeMap& nodes, NodeInfo::Id startNodeId, int graphLoopLimit) noexcept [[clang::nonblocking]];
    void beginPreview(const GraphSnapshot::NodeMap& nodes, NodeInfo::Id startNodeId, std::optional<NodeInfo::Id> alternativeId) noexcept [[clang::nonblocking]];

    void restoreFrom(const TraversalLogic& source) noexcept [[clang::nonblocking]];

    void advance(const GraphSnapshot::NodeMap& nodes, int steps = 1);

    void advanceCrossTreeCounts(const GraphSnapshot::NodeMap& nodes, BoundedList<NodeInfo::Id>& traverserIds) noexcept [[clang::nonblocking]];

    StepResult handleNodeEvent(const GraphSnapshot::NodeMap& nodes, int steps = 1) noexcept [[clang::nonblocking]];

    ScriptRunContext makeScriptContext(const GraphSnapshot::NodeMap& nodes, Walk walk, ScriptWrites writes, ScriptHost* host) noexcept [[clang::nonblocking]];

    const GraphSnapshot::Node* peekNextTarget     (const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]];
    const GraphSnapshot::Node* decideNextModulator(const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]];

    [[nodiscard]] bool shouldTraverse() const noexcept [[clang::nonblocking]];

    struct LoopState
    {
        bool active = false;

        int count = 0;
        int limit = 0;

        std::optional<NodeInfo::Id> returnId {};
    };

    enum class TraversalState { Active, End, Reset, Jump };

    struct StepResult
    {
        enum class Kind { None, Advanced, LoopedToRoot, JumpedToTree, Ended };

        Kind kind = Kind::None;

        std::optional<NodeInfo::Id> leftId {};
        std::optional<NodeInfo::Id> enteredId {};
        std::optional<NodeInfo::Id> referenceOffId {};
        std::optional<NodeInfo::Id> jumpedFromRootId {};
        std::optional<NodeInfo::Id> leftAlternativeId {};
        std::optional<NodeInfo::Id> enteredAlternativeId {};
        std::optional<NodeInfo::Id> countSourceNodeId {};

        bool clearTrail = false;
        bool pushCounts = false;

        int countSourceCount = 0;
    };

    TraversalInfo::Settings   traversal;
    ChildSelector childSelector;

    Walker primary;

    LoopState loop;

    ModulatorWalk mod;

    NodeInfo::Id rootId {};

    TraversalState state = TraversalState::End;

    TraversalMode mode = TraversalMode::Live;

    int previewVisitCount = 1;

    static constexpr int maxAdvanceSteps     = 64;
    static constexpr int maxCrossTreeTargets = 1024;
    static constexpr int xorshiftFirstShift  = 13;
    static constexpr int xorshiftSecondShift = 17;
    static constexpr int xorshiftThirdShift  = 5;

    static constexpr unsigned int seedRootMultiplier     = 2654435761u;
    static constexpr unsigned int seedTypeMultiplier     = 40503u;
    static constexpr unsigned int seedInstanceMultiplier = 2246822519u;
    static constexpr unsigned int seedOffset             = 2463534242u;

    ScriptProgram* script = nullptr;

    std::uint64_t membersGeneration = 0;

    int scriptSlot = 0;

    ScriptGlobals* sharedGlobals    = nullptr;
    ScriptHost*    reportHost       = nullptr;
    std::int64_t*  scriptSafepoints = nullptr;

private:

    StepResult stepActive(const GraphSnapshot::NodeMap& nodes, int steps) noexcept [[clang::nonblocking]];

    void handleLoopReset(const GraphSnapshot::NodeMap& nodes, StepResult& result);
    void handleTreeJump (const GraphSnapshot::NodeMap& nodes, StepResult& result);
    void fillEndedResult(StepResult& result) const;

    [[nodiscard]] std::optional<NodeInfo::Id> finishPass(const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]];

    void advanceByScript(const GraphSnapshot::NodeMap& nodes, const GraphSnapshot::Node& leavingNode, int steps, TraversalState deadEndState);
    void skipAhead      (const GraphSnapshot::NodeMap& nodes, int steps);

    void seedPreviewCounts     (const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]];
    void seedVisitCounts       (const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]];
    void seedAlternativeChoices(const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]];

    std::optional<NodeInfo::Id> referenceTargetId {};
    std::optional<NodeInfo::Id> pendingJumpTargetId {};
};
