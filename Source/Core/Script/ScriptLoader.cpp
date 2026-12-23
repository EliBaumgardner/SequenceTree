module SequenceTree.Core;

import "Libraries/Scripting.h";

import :ScriptDiagnostics;
import :ScriptLoader;

static int runTopLevel(ScriptProgram& program, int errorHandler)
{
    const ScriptCallAllowance allowance(program.pool, ScriptCallAllowance::Scope::Own);

    int stepsLeft = ScriptProgram::safepointBudget;
    int status    = LUA_OK;

    lua_callbacks(program.state)->userdata = &stepsLeft;

    status = lua_pcall(program.state, 0, 1, errorHandler);

    lua_callbacks(program.state)->userdata = nullptr;

    return status;
}

static void findFunctions(ScriptProgram& program, int tableIndex, LoadedRule& rule)
{
    lua_State* const state = program.state;

    const std::array<std::pair<const char*, int*>, 4> entries { {
        { "main", &program.mainRef },
        { "advance", &program.advanceRef },
        { "init", &program.initRef },
        { "initShared", &program.initSharedRef },
    } };

    for (const auto& [name, ref] : entries) {
        lua_rawgetfield(state, tableIndex, name);

        if (lua_isfunction(state, -1)) {
            if (lua_getupvalue(state, -1, 1) != nullptr) {
                rule.keepsOwnState = true;

                lua_pop(state, 1);
            }

            *ref = lua_ref(state, -1);
        }
        else if (! lua_isnil(state, -1)) {
            rule.failure = ScriptDiagnostic { std::string("'") + name + "' must be a function", 1, 1, 1 };

            return;
        }

        lua_pop(state, 1);
    }
}

LoadedRule loadRule(ScriptProgram& program, const std::string& bytecode)
{
    static constexpr const char* missingTable = "the script must end by returning its table, as in 'return Traversal'";

    lua_State* const state = program.state;

    const std::string loadName = "=" + std::string(ruleChunkName);

    LoadedRule rule;

    lua_getref(state, program.environmentRef);
    lua_getref(state, program.errorHandlerRef);

    const int errorHandler = lua_gettop(state);
    const int environment  = errorHandler - 1;

    if (luau_load(state, loadName.c_str(), bytecode.data(), bytecode.size(), environment) != 0 || runTopLevel(program, errorHandler) != LUA_OK) {
        rule.failure = runtimeDiagnostic(lua_tostring(state, -1));

        return rule;
    }

    if (! lua_istable(state, -1)) {
        rule.failure = ScriptDiagnostic { missingTable, 1, 1, 1 };

        return rule;
    }

    const int table = lua_gettop(state);

    lua_pushnil(state);

    if (lua_next(state, environment) != 0) {
        rule.keepsOwnState = true;

        lua_pop(state, 2);
    }

    findFunctions(program, table, rule);

    lua_setreadonly(state, environment, true);
    lua_settop(state, 0);

    return rule;
}
