#pragma once

#include "Core/BoundedList.h"
#include "Core/Model/GraphSnapshot.h"
#include "ChildSelector.h"
#include "ModulatorWalk.h"
#include "Core/Script/ScriptRun.h"
#include <unordered_map>
#include <vector>

/*
    A single traversal: the state of one walk through the graph and the step that moves it from node
    to node. The state is the root it started from, the node it is on and its counts. Each time the
    current note ends, the step decides which node comes next, by the script when one is set and by
    the built-in rule otherwise, and reports whether the walk went back to its root, jumped to
    another tree or ended. The note walk and the modulator walk under it follow the same rules and
    keep separate counts. It can also say where it would go next without moving, and it runs note
    preview as well as playback.

    The scripts it runs on its own - the script's advance, its modulator's choice and the setup of
    its variables - report what they print and the faults that stop them to the host it is given
    for that, which may not move the walk or play. Its script variables live in the program, in the
    slot the pool gave it, and start again whenever the program it last ran differs.

    It only decides the path: TraversalDispatcher turns each step into MIDI and canvas updates. It
    uses no JUCE, so the tests run it on its own, and apart from what a script takes from its own
    pool it never allocates on the audio thread.
    TraversalPool holds them, and TraversalSession starts and stops them.
*/

class TraversalLogic {
public:

    struct StepResult;

    constexpr TraversalLogic() = default;

    void reset       (int root, const TraversalInfo::Settings& newTraversal)                 noexcept [[clang::nonblocking]];
    void begin       (const GraphSnapshot::NodeMap& nodes, int startNodeId, int graphLoopLimit) noexcept [[clang::nonblocking]];
    void beginPreview(const GraphSnapshot::NodeMap& nodes, int startNodeId, int alternativeId)  noexcept [[clang::nonblocking]];

    void advance(const GraphSnapshot::NodeMap& nodes, int steps = 1);

    void advanceCrossTreeCounts(const GraphSnapshot::NodeMap& nodes, BoundedList<int>& traverserIds) noexcept [[clang::nonblocking]];

    StepResult handleNodeEvent(const GraphSnapshot::NodeMap& nodes, int steps = 1) noexcept [[clang::nonblocking]];

    ScriptRunContext makeScriptContext(const GraphSnapshot::NodeMap& nodes, Walk walk, ScriptWrites writes, ScriptHost* host) noexcept [[clang::nonblocking]];

    const GraphSnapshot::Node* peekNextTarget     (const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]];
    const GraphSnapshot::Node* decideNextModulator(const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]];

    [[nodiscard]] bool shouldTraverse() const noexcept [[clang::nonblocking]];

    struct LoopState
    {
        bool active = false;

        int count    = 0;
        int limit    = 0;
        int returnId = -1;
    };

    enum class TraversalState { Active, End, Reset, Jump };

    struct StepResult
    {
        enum class Kind { None, Advanced, LoopedToRoot, JumpedToTree, Ended };

        Kind kind = Kind::None;

        int leftId         = -1;
        int enteredId      = -1;
        int referenceOffId = -1;

        bool clearTrail = false;

        int jumpedFromRootId     = -1;
        int leftAlternativeId    = -1;
        int enteredAlternativeId = -1;

        bool pushCounts = false;

        int countSourceNodeId = -1;
        int countSourceCount  = 0;
    };

    TraversalInfo::Settings   traversal;
    ChildSelector childSelector;

    Walker primary;

    LoopState loop;

    ModulatorWalk mod;

    int rootId = 0;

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

    StepResult stepActive(const GraphSnapshot::NodeMap& nodes, int steps);

    void handleLoopReset(const GraphSnapshot::NodeMap& nodes, StepResult& result);
    void handleTreeJump (const GraphSnapshot::NodeMap& nodes, StepResult& result);
    void fillEndedResult(StepResult& result) const;

    void advanceByScript(const GraphSnapshot::NodeMap& nodes, const GraphSnapshot::Node& leavingNode, int steps, TraversalState deadEndState);
    void skipAhead      (const GraphSnapshot::NodeMap& nodes, int steps);

    void seedPreviewCounts(const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]];

    int referenceTargetId   = -1;
    int pendingJumpTargetId = -1;
};
