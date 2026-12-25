export module SequenceTree.Core:TraversalLogic;

import std;

import :BoundedList;
import :ChildSelector;
import :GraphSnapshot;
import :ModulatorWalk;
import :ScriptRun;

/*
    TraversalLogic follows one voice from its starting node through branches, loops and jumps to
    other trees. Since different paths can take different amounts of time, playback needs the next
    destination to time the current note. It can ask where the voice will go without advancing the
    voice or counting the choice twice.
*/

export class TraversalLogic {
public:

    struct ModulatorStep;
    struct StepResult;

    constexpr TraversalLogic() = default;

    void reset       (NodeInfo::Id root, const TraversalInfo::Settings& newTraversal)                    noexcept [[clang::nonblocking]];
    void begin       (const GraphSnapshot::NodeMap& nodes, NodeInfo::Id startNodeId, int graphLoopLimit) noexcept [[clang::nonblocking]];
    void beginPreview(const GraphSnapshot::NodeMap& nodes, NodeInfo::Id startNodeId, std::optional<NodeInfo::Id> alternativeId) noexcept [[clang::nonblocking]];

    void restoreFrom  (const TraversalLogic& source)        noexcept [[clang::nonblocking]];
    void returnToRoot (const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]];
    void repeatPreview(bool repeats)                        noexcept [[clang::nonblocking]];
    void stop         ()                                    noexcept [[clang::nonblocking]];

    void advanceCrossTreeCounts(const GraphSnapshot::NodeMap& nodes, BoundedList<NodeInfo::Id>& traverserIds) noexcept [[clang::nonblocking]];

    StepResult handleNodeEvent(const GraphSnapshot::NodeMap& nodes, int steps = 1) noexcept [[clang::nonblocking]];

    ScriptRunContext makeScriptContext(const GraphSnapshot::NodeMap& nodes, Walk walk, ScriptWrites writes, ScriptHost* host) noexcept [[clang::nonblocking]];

    const GraphSnapshot::Node* peekNextTarget(const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]];

    ModulatorStep decideNextModulator(const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]];

    [[nodiscard]] bool shouldTraverse() const noexcept [[clang::nonblocking]];

    [[nodiscard]] bool followLoopLimit(const GraphSnapshot::NodeMap& nodes, int graphLoopLimit) noexcept [[clang::nonblocking]];
    [[nodiscard]] bool continueSeeding(const GraphSnapshot::NodeMap& nodes, int& visitsLeft)    noexcept [[clang::nonblocking]];

    struct ModulatorStep
    {
        const GraphSnapshot::Node* current     = nullptr;
        const GraphSnapshot::Node* alternative = nullptr;
        const GraphSnapshot::Node* next        = nullptr;

        std::optional<std::size_t> danglingIndex {};
    };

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

    struct Seeding
    {
        NodeInfo::Id nodeId {};

        int visit = 1;
    };

    TraversalInfo::Settings   traversal;
    ChildSelector childSelector;

    Walker primary;

    ModulatorWalk mod;

    NodeInfo::Id rootId {};

    TraversalMode mode = TraversalMode::Live;

    int previewVisitCount = 1;

    std::optional<Seeding> seeding {};

    static constexpr int maxAdvanceSteps     = 64;
    static constexpr int maxCrossTreeTargets = 1024;

    ScriptProgram* script = nullptr;

    int scriptSlot = 0;

    ScriptGlobals* sharedGlobals    = nullptr;
    ScriptHost*    reportHost       = nullptr;
    std::int64_t*  scriptSafepoints = nullptr;

private:

    enum class TraversalState;

    void advance(const GraphSnapshot::NodeMap& nodes, int steps);

    StepResult stepActive(const GraphSnapshot::NodeMap& nodes, int steps) noexcept [[clang::nonblocking]];

    void handleLoopReset(const GraphSnapshot::NodeMap& nodes, StepResult& result);
    void handleTreeJump (const GraphSnapshot::NodeMap& nodes, StepResult& result);
    void fillEndedResult(StepResult& result) const;

    [[nodiscard]] std::optional<NodeInfo::Id> finishPass(const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]];

    void advanceByScript(const GraphSnapshot::NodeMap& nodes, const GraphSnapshot::Node& leavingNode, int steps, TraversalState deadEndState);
    void skipAhead      (const GraphSnapshot::NodeMap& nodes, int steps);

    void voiceStartAlternative()                                noexcept [[clang::nonblocking]];
    void seedVisitCounts      (const GraphSnapshot::Node& node) noexcept [[clang::nonblocking]];

    [[nodiscard]] bool seedAlternativeChoices(const GraphSnapshot::NodeMap& nodes, const GraphSnapshot::Node& host, int& visitsLeft) noexcept [[clang::nonblocking]];

    enum class TraversalState { Active, End, Reset, Jump };

    struct LoopState
    {
        bool active = false;

        int count = 0;
        int limit = 0;

        std::optional<NodeInfo::Id> returnId {};
    };

    LoopState loop;

    TraversalState state = TraversalState::End;

    std::optional<NodeInfo::Id> referenceTargetId   {};
    std::optional<NodeInfo::Id> pendingJumpTargetId {};
    std::optional<NodeInfo::Id> startAlternativeId  {};

    std::uint64_t membersGeneration = 0;
};
