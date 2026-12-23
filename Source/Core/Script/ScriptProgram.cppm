export module SequenceTree.Core:ScriptProgram;

import "Libraries/Scripting.h";
import std;

import :ScriptCallAllowance;
import :ScriptMemoryPool;

/*
    ScriptProgram holds a compiled Luau traversal rule and the variables that survive between
    calls. Each traversal has private variables and can also share variables with other traversals
    in the same TraversalPool.

    After AudioSnapshotPublisher publishes the program, ScriptRun executes the rule on the audio
    thread. The message thread releases the program after the last snapshot that holds the program
    is retired.

    ScriptProgram::checkpointTables saves a copy of those variables and puts it back later, so
    TraversalSession can replay from a point it has already passed. compileTraversalScript calls
    prepareCheckpoints only for a rule that keeps everything in self and shared. For any other rule
    checkpointTables returns false.
*/

export class ScriptProgram
{
public:

    enum class CheckpointAction;

    ~ScriptProgram();

    bool checkpointTables(CheckpointAction action, int playbackSlots) noexcept [[clang::nonblocking]];

    void prepareCheckpoints();

    enum class CheckpointAction { Save, Restore };

    static constexpr int cleanupStepKilobytes = 256;
    static constexpr int safepointBudget      = 8192;
    static constexpr int maxPrintsPerCall     = 16;

    ScriptMemoryPool pool;

    lua_State* const state = lua_newstate(&ScriptMemoryPool::reallocate, &pool);

    int mainRef       = LUA_NOREF;
    int advanceRef    = LUA_NOREF;
    int initRef       = LUA_NOREF;
    int initSharedRef = LUA_NOREF;

    int traversalTablesRef = LUA_NOREF;
    int sharedTablesRef    = LUA_NOREF;
    int environmentRef     = LUA_NOREF;

    int runnerRef        = LUA_NOREF;
    int errorHandlerRef  = LUA_NOREF;
    int childIteratorRef = LUA_NOREF;

    int checkpointRef = LUA_NOREF;
    int transferRef   = LUA_NOREF;

    std::uint64_t generation = 0;

private:

    struct TableSlot;

    static int  transferTables(lua_State* state);
    static bool copyTable     (lua_State* state, const TableSlot& source, const TableSlot& destination);

    struct TableSlot
    {
        int tables = 0;
        int slot   = 0;
    };
};
