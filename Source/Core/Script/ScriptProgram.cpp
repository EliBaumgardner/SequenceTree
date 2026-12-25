module SequenceTree.Core;

import "JuceKit/TrustedNonblocking.h";
import "Libraries/Scripting.h";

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

    const ScriptCallAllowance allowance(pool, ScriptCallAllowance::Scope::Own);

    TRUSTED_NONBLOCKING(lua_getref(state, transferRef       ));
    TRUSTED_NONBLOCKING(lua_getref(state, traversalTablesRef));
    TRUSTED_NONBLOCKING(lua_getref(state, sharedTablesRef   ));
    TRUSTED_NONBLOCKING(lua_getref(state, checkpointRef     ));

    TRUSTED_NONBLOCKING(lua_pushinteger(state, playbackSlots));
    TRUSTED_NONBLOCKING(lua_pushboolean(state, saving));
    TRUSTED_NONBLOCKING(status = lua_pcall(state, argumentCount, 1, 0));

    const bool completed = status == LUA_OK && TRUSTED_NONBLOCKING(lua_toboolean(state, -1));

    TRUSTED_NONBLOCKING(lua_pop(state, 1));

    return completed;
}

void ScriptProgram::prepareCheckpoints()
{
    lua_pushcfunction(state, &ScriptProgram::transferTables, "checkpoint");

    transferRef = lua_ref(state, -1);

    lua_pop(state, 1);

    lua_newtable(state);

    checkpointRef = lua_ref(state, -1);

    lua_pop(state, 1);
}

int ScriptProgram::transferTables(lua_State* state)
{
    constexpr int traversalTables = 1;
    constexpr int sharedTables    = 2;
    constexpr int savedTables     = 3;
    constexpr int countIndex      = 4;
    constexpr int actionIndex     = 5;

    const int count = lua_tointeger(state, countIndex);

    const bool saving = lua_toboolean(state, actionIndex);

    bool completed = true;

    if (saving) {
        lua_cleartable(state, savedTables);
    }

    for (int slot = 0; slot <= count && completed; ++slot) {
        const TableSlot saved { savedTables, slot };

        TableSlot live { traversalTables, slot };

        if (slot == count) {
            live = { sharedTables, 0 };
        }

        if (saving) {
            completed = copyTable(state, live, saved);
        }
        else {
            completed = copyTable(state, saved, live);
        }
    }

    lua_pushboolean(state, completed);

    return 1;
}

bool ScriptProgram::copyTable(lua_State* state, const TableSlot& source, const TableSlot& destination)
{
    lua_rawgeti(state, source.tables, source.slot);

    if (lua_isnil(state, -1)) {
        lua_pop(state, 1);

        return true;
    }

    if (!lua_istable(state, -1) || lua_getreadonly(state, -1) || lua_getmetatable(state, -1)) {
        return false;
    }

    // Luau copies only the outer table. If a checkpoint kept a nested table, later changes to that
    // table would also change the script state saved for the next loop.
    lua_clonetable(state, -1);

    lua_pushnil(state);

    while (lua_next(state, -2)) {
        if (lua_type(state, -2) > LUA_TSTRING || lua_type(state, -1) > LUA_TSTRING) {
            return false;
        }

        lua_pop(state, 1);
    }

    lua_rawseti(state, destination.tables, destination.slot);
    lua_pop(state, 1);

    return true;
}
