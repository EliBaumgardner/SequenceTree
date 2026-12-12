#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "Core/Script/ScriptFault.h"
#include "Core/Script/ScriptProgram.h"
#include "TraversalRule.h"

/*
    One call of a compiled traversal script on the audio thread, for one traversal. It runs one of
    the script's functions with the traversal's own variables as self and its pool's as shared, and
    returns where the script sends the walk; a call stops after a fixed number of steps and takes its
    memory from the program's pool under a cap, so a script can neither hang nor starve playback.
    A trial run works on copies and logs its count changes, so playback can ask where a walk would
    go without moving it, and prints and reports nothing. A run that faults tells its host why and
    on which line of which function, out through each caller.

    TraversalLogic gathers what the script may see into a run, ScriptBindings finds the run through
    the Luau state when the script calls back, and TraversalStepper is the host that steps the walk
    or plays a note.
*/

enum class ScriptWrites { Commit, Trial };
enum class ScriptTable  { None, Traversal, Shared };

struct ScriptNote
{
    enum class Kind { Default, Played, Silent };

    Kind kind = Kind::Default;

    int nodeId   = -1;
    int pitch    = 0;
    int duration = 0;
    int velocity = 0;
};

struct ScriptConsoleEvent
{
    ScriptPrintKind kind = ScriptPrintKind::Line;

    std::uint64_t scriptGeneration = 0;

    std::string_view text;

    int nodeId = -1;
};


class ScriptHost
{
public:

    virtual ~ScriptHost() = default;

    virtual int  advance     (int steps)                       noexcept [[clang::nonblocking]] = 0;
    virtual int  noteDuration(int nodeId)                      noexcept [[clang::nonblocking]] = 0;
    virtual void playNote    (const ScriptNote& note)          noexcept [[clang::nonblocking]] = 0;
    virtual void logConsole  (const ScriptConsoleEvent& event) noexcept [[clang::nonblocking]] = 0;
    virtual void reportFault (const ScriptFault& fault)        noexcept [[clang::nonblocking]] = 0;
};

struct ScriptGlobals
{
    std::uint64_t generation = 0;

    int slot = -1;
};

struct ScriptRunContext
{
    ScriptProgram&                program;
    const GraphSnapshot::NodeMap& nodes;

    NodeStateTable& nodeState;

    TraversalInfo::Key traversalKey;

    int randomValue   = 0;
    int currentNodeId = -1;

    NodeStateSlot  countSlot  = NodeStateSlot::Count;
    ChildPredicate isEligible = nullptr;

    ScriptWrites writes = ScriptWrites::Commit;

    ScriptHost* host = nullptr;

    int traversalSlot = 0;
    int sharedSlot    = -1;

    std::int64_t* safepointsTaken = nullptr;
};

class ScriptRun
{
public:

    explicit ScriptRun(const ScriptRunContext& runContext) noexcept [[clang::nonblocking]];
    ~ScriptRun ()                                          noexcept [[clang::nonblocking]];

    int call(int functionRef, std::span<const int> callArguments) noexcept [[clang::nonblocking]];

    [[nodiscard]] int readState(NodeStateSlot slot, int nodeId) const noexcept [[clang::nonblocking]];

    void start           (ScriptTable table)                          noexcept [[clang::nonblocking]];
    void writeState      (NodeStateSlot slot, int nodeId, int value)  noexcept [[clang::nonblocking]];
    void enterEnvironment(lua_State* state, int sharedIndex)    const noexcept;

    static int runFunction  (lua_State* state);
    static int collectFrames(lua_State* state);

    static void countSafepoint(lua_State* state, int gc);

    ScriptRun           (const ScriptRun&) = delete;
    ScriptRun& operator=(const ScriptRun&) = delete;

    struct TrialWrite
    {
        NodeStateSlot slot = NodeStateSlot::Count;

        int nodeId = -1;
        int value  = 0;
    };

    struct Trial
    {
        static constexpr int writeCapacity = 64;

        std::array<TrialWrite, writeCapacity> writes {};

        int writeCount = 0;

        bool overflowed = false;
    };

    static constexpr std::string_view runnerName = "scriptRunner";

    ScriptRunContext context;

    Trial       trial;
    ScriptFault fault;

    std::span<const int> arguments;

    ScriptRun* outer = nullptr;

    ScriptTable freshTable = ScriptTable::None;

    int functionRef    = LUA_NOREF;
    int result         = -1;
    int safepointsLeft = ScriptProgram::safepointBudget;
    int printCount     = 0;

    unsigned int randomState = 1;

private:

    void reportFault (lua_State* state, int status) noexcept [[clang::nonblocking]];
    void recordFrames(lua_State* state);

    static void pushSlotTable(lua_State* state, int tablesIndex, int slot, bool fresh);

    static constexpr unsigned int randomSeedMultiplier = 2654435761u;
    static constexpr unsigned int randomSeedOffset     = 2463534242u;

    static constexpr unsigned char continuationMask = 0xC0;
    static constexpr unsigned char continuationMark = 0x80;
};
