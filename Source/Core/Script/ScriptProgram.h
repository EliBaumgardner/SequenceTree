#pragma once

#include "ScriptMemoryPool.h"
#include "lua.h"

#include <cstdint>

/*
    A compiled traversal script as the audio thread runs it: a Luau state in its own memory pool,
    with the script loaded and its functions found, and a table of variables for each traversal and
    for each pool of traversals. The compiler builds it whole on the message thread; once published
    with the graph snapshot only the audio thread touches it, calling the script and running one
    step of its memory cleanup after each block, until it is retired with the last snapshot holding
    it and closed back on the message thread. It also carries the limits a call runs under.

    ScriptRun calls into it and ScriptBindings is what the script calls back.
*/

class ScriptProgram
{
public:

    ~ScriptProgram();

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

    std::uint64_t generation = 0;
};
