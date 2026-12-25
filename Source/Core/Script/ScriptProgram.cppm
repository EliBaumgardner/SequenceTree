export module SequenceTree.Core:ScriptProgram;

import "Libraries/Scripting.h";
import std;

import :ScriptCallAllowance;
import :ScriptMemoryPool;

/*
    ScriptProgram owns the interpreter and persistent state of one compiled Luau rule. Each voice
    has a table of private variables and can also use a table shared with other voices. Playback
    can save simple counters from these tables for a loop. Nested tables prevent reuse because
    later changes could also alter the saved copy.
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
