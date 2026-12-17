module;

#include "Core/TrustedNonblocking.h"

#include "lua.h"

module SequenceTree.Core;

import SequenceTree.Standard;

ScriptProgram::~ScriptProgram()
{
    if (state != nullptr) {
        lua_close(state);
    }
}

bool ScriptProgram::checkpointTables(CheckpointAction action, int playbackSlots) noexcept [[clang::nonblocking]]
{
    constexpr int argumentCount = 5;

    const bool saving = action == CheckpointAction::Save;

    int status = LUA_OK;

    if (transferRef == LUA_NOREF || pool.capsCall) {
        return false;
    }

    pool.capsCall  = true;
    pool.callBytes = 0;

    TRUSTED_NONBLOCKING(lua_getref(state, transferRef));
    TRUSTED_NONBLOCKING(lua_getref(state, traversalTablesRef));
    TRUSTED_NONBLOCKING(lua_getref(state, sharedTablesRef));
    TRUSTED_NONBLOCKING(lua_getref(state, checkpointRef));
    TRUSTED_NONBLOCKING(lua_pushinteger(state, playbackSlots));
    TRUSTED_NONBLOCKING(lua_pushboolean(state, saving));
    TRUSTED_NONBLOCKING(status = lua_pcall(state, argumentCount, 1, 0));

    pool.capsCall = false;

    const bool completed = status == LUA_OK && TRUSTED_NONBLOCKING(lua_toboolean(state, -1));

    TRUSTED_NONBLOCKING(lua_pop(state, 1));

    return completed;
}

int ScriptProgram::transferTables(lua_State* state)
{
    constexpr int liveTables   = 1;
    constexpr int savedTables  = 3;
    constexpr int countIndex   = 4;
    constexpr int actionIndex  = 5;

    const int count = lua_tointeger(state, countIndex);

    const bool saving = lua_toboolean(state, actionIndex);

    bool completed = true;

    if (saving) {
        lua_cleartable(state, savedTables);
    }

    for (int slot = 0; slot <= count && completed; ++slot) {
        int active = liveTables;

        if (slot == count) {
            active = sharedTablesIndex;
        }

        if (saving) {
            completed = copyTable(state, active, savedTables, slot);
        }
        else {
            completed = copyTable(state, savedTables, active, slot);
        }
    }

    lua_pushboolean(state, completed);

    return 1;
}

bool ScriptProgram::copyTable(lua_State* state, int source, int destination, int slot)
{
    int from = slot;
    int to   = slot;

    if (source == sharedTablesIndex) {
        from = 0;
    }

    if (destination == sharedTablesIndex) {
        to = 0;
    }

    lua_rawgeti(state, source, from);

    if (lua_isnil(state, -1)) {
        lua_pop(state, 1);

        return true;
    }

    if (!lua_istable(state, -1) || lua_getreadonly(state, -1) || lua_getmetatable(state, -1)) {
        return false;
    }

    lua_clonetable(state, -1);

    lua_pushnil(state);

    while (lua_next(state, -2)) {
        if (lua_type(state, -2) > LUA_TSTRING || lua_type(state, -1) > LUA_TSTRING) {
            return false;
        }

        lua_pop(state, 1);
    }

    lua_rawseti(state, destination, to);
    lua_pop(state, 1);

    return true;
}
