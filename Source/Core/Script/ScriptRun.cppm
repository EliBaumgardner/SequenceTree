export module SequenceTree.Core:ScriptRun;

import "JuceKit/InlineVector.h";
import "Libraries/Scripting.h";
import std;

import :ScriptFault;
import :ScriptProgram;
import :TraversalRule;

/*
    ScriptRun executes a Luau rule for one voice. To time the current note, playback can run the
    rule once to predict the next branch and again to take it. The prediction discards changes to
    node counters and to the script's private and shared tables. A counter captured from outside
    the function can still advance twice.
*/

export enum class ScriptWrites { Commit, Trial };
export enum class ScriptTable  { None, Traversal, Shared };

export struct ScriptNote
{
    enum class Kind { Default, Played, Silent };

    Kind kind = Kind::Default;

    std::optional<NodeInfo::Id> nodeId {};

    int pitch = 0;

    double duration = 0.0;

    int velocity = 0;
};

export struct ScriptConsoleEvent
{
    ScriptPrintKind kind = ScriptPrintKind::Line;

    std::uint64_t scriptGeneration = 0;

    std::string_view text;

    std::optional<NodeInfo::Id> nodeId {};
};

export struct AdvanceRefused {};
export struct TraversalEnded {};

export using AdvanceResult = std::variant<AdvanceRefused, TraversalEnded, NodeInfo::Id>;

export class ScriptHost
{
public:

    virtual ~ScriptHost() = default;

    virtual double noteDuration (NodeInfo::Id nodeId)             noexcept [[clang::nonblocking]] = 0;

    virtual AdvanceResult advance(int steps) noexcept [[clang::nonblocking]] = 0;

    virtual void playNote       (const ScriptNote& note)          noexcept [[clang::nonblocking]] = 0;
    virtual void logConsole     (const ScriptConsoleEvent& event) noexcept [[clang::nonblocking]] = 0;
    virtual void reportFault    (const ScriptFault& fault)        noexcept [[clang::nonblocking]] = 0;
};

export struct ScriptGlobals
{
    std::uint64_t generation = 0;

    std::optional<int> slot {};
};

export struct ScriptRunContext
{
    ScriptProgram& program;
    const GraphSnapshot::NodeMap& nodes;

    NodeStateTable& nodeState;

    TraversalInfo::Key traversalKey;

    int randomValue = 0;

    std::optional<NodeInfo::Id> currentNodeId {};

    NodeStateSlot  countSlot  = NodeStateSlot::Count;
    ChildPredicate isEligible = nullptr;

    ScriptWrites writes = ScriptWrites::Commit;

    ScriptHost* host = nullptr;

    int traversalSlot = 0;

    std::optional<int> sharedSlot {};

    std::int64_t* safepointsTaken = nullptr;
};

export class ScriptRun
{
public:

    explicit ScriptRun(const ScriptRunContext& runContext) noexcept [[clang::nonblocking]];

    std::optional<NodeInfo::Id> call(int functionRef, std::span<const int> callArguments) noexcept [[clang::nonblocking]];

    [[nodiscard]] int readState(NodeStateSlot slot, NodeInfo::Id nodeId) const noexcept [[clang::nonblocking]];

    void start           (ScriptTable table)                                   noexcept [[clang::nonblocking]];
    void writeState      (NodeStateSlot slot, NodeInfo::Id nodeId, int value)  noexcept [[clang::nonblocking]];
    void enterEnvironment(lua_State* state, int sharedIndex)             const noexcept;

    static int runFunction  (lua_State* state);
    static int collectFrames(lua_State* state);

    static void countSafepoint(lua_State* state, int gc);
    static void chargeWork    (lua_State* state, double work);

    ScriptRun           (const ScriptRun&) = delete;
    ScriptRun& operator=(const ScriptRun&) = delete;

    struct Trial
    {
        static constexpr int writeCapacity = 64;

        JuceKit::InlineVector<NodeStateWrite, writeCapacity> writes;

        bool overflowed = false;
    };

    static constexpr std::string_view runnerName = "scriptRunner";

    static constexpr double workPerStep = 128.0;

    ScriptRunContext context;

    Trial       trial;
    ScriptFault fault;

    int printCount = 0;

    unsigned int randomState = 1;

    bool lookAheadRanOut = false;

private:

    void reportFault (lua_State* state, int status) noexcept [[clang::nonblocking]];
    void recordFrames(lua_State* state);

    [[noreturn]] static void raiseBudgetError(lua_State* state);

    static void pushSlotTable        (lua_State* state, int tablesIndex, std::optional<int> slot, bool fresh);
    static void cloneTrialTables     (lua_State* state, int selfIndex, int sharedIndex);
    static void pushTrialClone       (lua_State* state, int sourceIndex, int seenIndex, int pendingIndex);
    static void copyTrialNestedTables(lua_State* state, int seenIndex, int pendingIndex);

    static constexpr unsigned int randomSeedMultiplier = 2654435761u;
    static constexpr unsigned int randomSeedOffset     = 2463534242u;

    static constexpr unsigned char continuationMask = 0xC0;
    static constexpr unsigned char continuationMark = 0x80;

    static constexpr int trialCloneStackSlots = 10;

    std::span<const int> arguments;

    ScriptTable freshTable = ScriptTable::None;

    std::optional<NodeInfo::Id> result {};

    int functionRef    = LUA_NOREF;
    int safepointsLeft = ScriptProgram::safepointBudget;
};
