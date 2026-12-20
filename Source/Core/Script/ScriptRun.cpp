module;

#include "Core/TrustedNonblocking.h"

#include "lua.h"
#include "lualib.h"

module SequenceTree.Core;

import std;

import :ScriptBindings;

ScriptRun::ScriptRun(const ScriptRunContext& runContext) noexcept [[clang::nonblocking]]
    : context(runContext)
{
    const auto seed = static_cast<unsigned int>(context.randomValue);

    randomState = (seed * randomSeedMultiplier ^ randomSeedOffset) | 1u;
}

std::optional<NodeInfo::Id> ScriptRun::call(int ref, std::span<const int> callArguments) noexcept [[clang::nonblocking]]
{
    lua_State* const  state = context.program.state;
    ScriptMemoryPool& pool  = context.program.pool;

    void* previous = nullptr;

    int status   = LUA_OK;
    int stackTop = 0;

    if (ref == LUA_NOREF && freshTable == ScriptTable::None) {
        return std::nullopt;
    }

    functionRef = ref;
    arguments   = callArguments;

    result.reset();

    const bool startsCall = !pool.capsCall;

    if (startsCall) {
        safepointsLeft = ScriptProgram::safepointBudget;

        TRUSTED_NONBLOCKING(lua_callbacks(state)->userdata = &safepointsLeft);

        pool.callBytes = 0;
        pool.capsCall  = true;
    }

    TRUSTED_NONBLOCKING(previous = lua_getthreaddata(state));
    TRUSTED_NONBLOCKING(lua_setthreaddata(state, this));
    TRUSTED_NONBLOCKING(stackTop = lua_gettop(state));

    TRUSTED_NONBLOCKING(lua_getref(state, context.program.errorHandlerRef));
    TRUSTED_NONBLOCKING(lua_getref(state, context.program.runnerRef));
    TRUSTED_NONBLOCKING(status = lua_pcall(state, 0, 0, stackTop + 1));

    TRUSTED_NONBLOCKING(safepointsLeft = *static_cast<int*>(lua_callbacks(state)->userdata));

    if (startsCall) {
        TRUSTED_NONBLOCKING(lua_callbacks(state)->userdata = nullptr);

        pool.capsCall = false;
    }

    if (startsCall && context.safepointsTaken != nullptr) {
        *context.safepointsTaken += ScriptProgram::safepointBudget - std::max(safepointsLeft, 0);
    }

    if (status != LUA_OK) {
        reportFault(state, status);
    }

    TRUSTED_NONBLOCKING(lua_settop(state, stackTop));
    TRUSTED_NONBLOCKING(lua_setthreaddata(state, previous));

    return result;
}

int ScriptRun::readState(NodeStateSlot slot, NodeInfo::Id nodeId) const noexcept [[clang::nonblocking]]
{
    for (int index = trial.writeCount; index > 0; --index) {
        const NodeStateWrite& write = trial.writes[static_cast<std::size_t>(index - 1)];

        if (write.slot == slot && write.nodeId == nodeId) {
            return write.value;
        }
    }

    return context.nodeState.get(slot, nodeId);
}

void ScriptRun::start(ScriptTable table) noexcept [[clang::nonblocking]]
{
    int initRef = context.program.initRef;

    if (table == ScriptTable::Shared) {
        initRef = context.program.initSharedRef;
    }

    freshTable = table;

    call(initRef, {});
}

void ScriptRun::writeState(NodeStateSlot slot, NodeInfo::Id nodeId, int value) noexcept [[clang::nonblocking]]
{
    if (context.writes == ScriptWrites::Commit) {
        context.nodeState.set(slot, nodeId, value);

        return;
    }

    for (int index = 0; index < trial.writeCount; ++index) {
        NodeStateWrite& write = trial.writes[static_cast<std::size_t>(index)];

        if (write.slot == slot && write.nodeId == nodeId) {
            write.value = value;

            return;
        }
    }

    if (trial.writeCount < Trial::writeCapacity) {
        trial.writes[static_cast<std::size_t>(trial.writeCount++)] = { slot, nodeId, value };
    }
    else {
        trial.overflowed = true;
    }
}

void ScriptRun::enterEnvironment(lua_State* state, int sharedIndex) const noexcept
{
    const int sharedPosition = lua_absindex(state, sharedIndex);

    lua_getref(state, context.program.environmentRef);
    lua_setreadonly(state, -1, false);

    lua_pushvalue(state, sharedPosition);
    lua_rawsetfield(state, -2, "shared");

    ScriptBindings::pushNode(state, context.currentNodeId);
    lua_rawsetfield(state, -2, "current");

    lua_setreadonly(state, -1, true);
    lua_pop(state, 1);
}

int ScriptRun::runFunction(lua_State* state)
{
    ScriptRun* const activeRun = static_cast<ScriptRun*>(lua_getthreaddata(state));

    if (activeRun == nullptr || lua_gettop(state) != 0) {
        luaL_error(state, "invalid script runner call");
    }

    ScriptRun& run = *activeRun;

    const ScriptProgram& program = run.context.program;

    const int argumentCount      = static_cast<int>(run.arguments.size());
    const int valuesPassed       = argumentCount + 1;
    const int stackNeeded        = argumentCount + 2;
    const int traversalTables    = lua_gettop(state) + 1;
    const int sharedTables       = traversalTables + 1;
    const int selfIndex          = traversalTables + 2;
    const int sharedIndex        = traversalTables + 3;

    const bool freshTraversal = run.freshTable == ScriptTable::Traversal;
    const bool freshShared    = run.freshTable == ScriptTable::Shared;

    int selfArgument = selfIndex;

    lua_getref(state, program.traversalTablesRef);
    lua_getref(state, program.sharedTablesRef);

    pushSlotTable(state, traversalTables, run.context.traversalSlot, freshTraversal);
    pushSlotTable(state, sharedTables, run.context.sharedSlot, freshShared);

    if (run.context.writes == ScriptWrites::Trial) {
        cloneTrialTables(state, selfIndex, sharedIndex);
    }

    if (freshShared) {
        selfArgument = sharedIndex;
    }

    run.enterEnvironment(state, sharedIndex);

    if (run.functionRef == LUA_NOREF) {
        return 0;
    }

    luaL_checkstack(state, stackNeeded, "script arguments");

    lua_getref(state, run.functionRef);
    lua_pushvalue(state, selfArgument);

    for (const int argument : run.arguments) {
        lua_pushinteger(state, argument);
    }

    lua_call(state, valuesPassed, 1);

    run.result = ScriptBindings::nodeIdAt(state, -1);

    return 0;
}

int ScriptRun::collectFrames(lua_State* state)
{
    ScriptRun* const run = static_cast<ScriptRun*>(lua_getthreaddata(state));

    if (run != nullptr) {
        run->recordFrames(state);
    }

    if (lua_type(state, 1) != LUA_TSTRING) {
        luaL_tolstring(state, 1, nullptr);
    }

    return 1;
}

void ScriptRun::countSafepoint(lua_State* state, int gc)
{
    int* const remaining = static_cast<int*>(lua_callbacks(state)->userdata);

    lua_Debug runningCode {};

    if (gc >= 0 || remaining == nullptr || --*remaining >= 0) {
        return;
    }

    if (lua_getinfo(state, 0, "sl", &runningCode) != 0 && runningCode.currentline > 0) {
        lua_pushfstring(state, "%s:%d: ran more than %d steps in one call - an endless loop?", runningCode.short_src, runningCode.currentline, ScriptProgram::safepointBudget);
        lua_error(state);
    }

    luaL_error(state, "ran more than %d steps in one call - an endless loop?", ScriptProgram::safepointBudget);
}

void ScriptRun::reportFault(lua_State* state, int status) noexcept [[clang::nonblocking]]
{
    const char* message = nullptr;

    std::size_t messageLength = 0;

    int errorType = LUA_TNONE;

    fault.kind             = ScriptFaultKind::RuntimeError;
    fault.scriptGeneration = context.program.generation;
    fault.nodeId           = context.currentNodeId;

    if (status == LUA_ERRMEM) {
        fault.kind       = ScriptFaultKind::MemoryExceeded;
        fault.frameCount = 0;
    }

    if (safepointsLeft < 0) {
        fault.kind = ScriptFaultKind::StepBudgetExceeded;
    }

    TRUSTED_NONBLOCKING(errorType = lua_type(state, -1));

    if (errorType == LUA_TSTRING) {
        TRUSTED_NONBLOCKING(message = lua_tolstring(state, -1, &messageLength));
    }

    if (message != nullptr) {
        const unsigned char* const bytes = reinterpret_cast<const unsigned char*>(message);

        std::size_t copiedLength = std::min(messageLength, fault.message.size() - 1);

        while (copiedLength > 0 && (bytes[copiedLength] & continuationMask) == continuationMark) {
            --copiedLength;
        }

        std::copy_n(message, copiedLength, fault.message.begin());
        fault.message[copiedLength] = '\0';
    }

    if (context.writes == ScriptWrites::Trial || context.host == nullptr) {
        return;
    }

    context.host->reportFault(fault);
}

void ScriptRun::recordFrames(lua_State* state)
{
    lua_Debug frame {};

    fault.frameCount = 0;

    for (int level = 1; fault.frameCount < ScriptFault::maxFrames && lua_getinfo(state, level, "sln", &frame) != 0; ++level) {
        std::string_view name;

        if (frame.name != nullptr) {
            name = frame.name;
        }

        if (name == runnerName) {
            break;
        }

        if (frame.source != nullptr && sortChunkName == frame.source) {
            continue;
        }

        if (frame.currentline >= 0) {
            ScriptFaultFrame& recorded = fault.frames[static_cast<std::size_t>(fault.frameCount++)];

            const std::size_t nameLength = std::min(name.size(), recorded.function.size() - 1);

            recorded.line                 = frame.currentline;
            recorded.function[nameLength] = '\0';

            std::copy_n(name.begin(), nameLength, recorded.function.begin());
        }
    }
}

void ScriptRun::pushSlotTable(lua_State* state, int tablesIndex, int slot, bool fresh)
{
    lua_rawgeti(state, tablesIndex, slot);

    if (! fresh && ! lua_isnil(state, -1)) {
        return;
    }

    lua_pop(state, 1);
    lua_newtable(state);

    lua_pushvalue(state, -1);
    lua_rawseti(state, tablesIndex, slot);
}

void ScriptRun::cloneTrialTables(lua_State* state, int selfIndex, int sharedIndex)
{
    int pendingCount = 0;

    luaL_checkstack(state, trialCloneStackSlots, "trial tables");

    lua_createtable(state, 0, 0);
    lua_createtable(state, 0, 0);

    const int pendingIndex = lua_gettop(state);
    const int seenIndex    = pendingIndex - 1;

    pushTrialClone(state, selfIndex, seenIndex, pendingIndex);

    lua_replace(state, selfIndex);

    pushTrialClone(state, sharedIndex, seenIndex, pendingIndex);

    lua_replace(state, sharedIndex);

    pendingCount = lua_objlen(state, pendingIndex);

    while (pendingCount > 0) {
        lua_rawgeti(state, pendingIndex, pendingCount);

        lua_pushnil(state);

        lua_rawseti(state, pendingIndex, pendingCount);

        copyTrialNestedTables(state, seenIndex, pendingIndex);

        pendingCount = lua_objlen(state, pendingIndex);
    }

    lua_pop(state, 2);
}

void ScriptRun::pushTrialClone(lua_State* state, int sourceIndex, int seenIndex, int pendingIndex)
{
    const int nextPending = lua_objlen(state, pendingIndex) + 1;

    lua_pushvalue(state, sourceIndex);

    lua_rawget(state, seenIndex);

    if (! lua_isnil(state, -1)) {
        return;
    }

    lua_pop(state, 1);

    lua_clonetable(state, sourceIndex);

    lua_pushvalue(state, sourceIndex);
    lua_pushvalue(state, -2);

    lua_rawset(state, seenIndex);

    lua_pushvalue(state, sourceIndex);

    lua_rawseti(state, pendingIndex, nextPending);
}

void ScriptRun::copyTrialNestedTables(lua_State* state, int seenIndex, int pendingIndex)
{
    const int sourceIndex = lua_gettop(state);
    const int cloneIndex  = sourceIndex + 1;
    const int keyIndex    = sourceIndex + 2;
    const int valueIndex  = sourceIndex + 3;

    const int sourceReadonly = lua_getreadonly(state, sourceIndex);

    lua_pushvalue(state, sourceIndex);

    lua_rawget(state, seenIndex);

    lua_pushnil(state);

    while (lua_next(state, sourceIndex) != 0) {
        if (lua_istable(state, valueIndex)) {
            pushTrialClone(state, valueIndex, seenIndex, pendingIndex);

            lua_pushvalue(state, keyIndex);

            lua_insert(state, -2);

            lua_rawset(state, cloneIndex);
        }

        lua_pop(state, 1);
    }

    lua_setreadonly(state, cloneIndex, sourceReadonly);

    lua_pop(state, 2);
}
