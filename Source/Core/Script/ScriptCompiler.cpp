module;

#include "Luau/Ast.h"
#include "Luau/BytecodeBuilder.h"
#include "Luau/Compiler.h"
#include "Luau/FileResolver.h"
#include "Luau/Location.h"
#include "Luau/Parser.h"
#include "lua.h"

module SequenceTree.Core;

import std;

import :ScriptBindings;
import :ScriptDiagnostics;
import :ScriptTypeChecker;

static constexpr std::string_view chunkName = "rule";

static constexpr std::array<const char*, 3> mutableGlobals { "current", "shared", nullptr };

static constexpr unsigned char continuationMask = 0xC0;
static constexpr unsigned char continuationMark = 0x80;

static std::string_view lineAt(std::string_view source, unsigned int lineIndex)
{
    std::size_t lineStart = 0;

    for (unsigned int line = 0; line < lineIndex; ++line) {
        const std::size_t lineBreak = source.find('\n', lineStart);

        if (lineBreak == std::string_view::npos) {
            return {};
        }

        lineStart = lineBreak + 1;
    }

    const std::size_t lineEnd = std::min(source.find('\n', lineStart), source.size());

    return source.substr(lineStart, lineEnd - lineStart);
}

static int charactersBefore(std::string_view lineText, unsigned int byteColumn)
{
    const std::size_t      prefixLength = std::min<std::size_t>(byteColumn, lineText.size());
    const std::string_view prefix       = lineText.substr(0, prefixLength);

    const auto startsCharacter = [](char byte) { return (static_cast<unsigned char>(byte) & continuationMask) != continuationMark; };

    const std::size_t characters = static_cast<std::size_t>(std::ranges::count_if(prefix, startsCharacter));

    return static_cast<int>(characters + (byteColumn - prefixLength));
}

ScriptDiagnostic diagnosticAt(std::string_view source, const Luau::Location& location, const std::string& message, ScriptDiagnostic::Severity severity)
{
    const std::string_view lineText = lineAt(source, location.begin.line);

    const int line        = static_cast<int>(location.begin.line) + 1;
    const int startColumn = charactersBefore(lineText, location.begin.column);
    const int width       = charactersBefore(lineText, location.end.column) - startColumn;

    ScriptDiagnostic diagnostic { message, line, startColumn + 1, 1, severity };

    if (location.end.line == location.begin.line && width > 0) {
        diagnostic.length = width;
    }

    return diagnostic;
}

static ScriptDiagnostic runtimeDiagnostic(std::string_view message)
{
    const std::size_t lineStart = chunkName.size() + 1;

    ScriptDiagnostic diagnostic { std::string(message), 1, 1, 1 };

    if (! message.starts_with(chunkName) || message.size() <= lineStart || message[chunkName.size()] != ':') {
        return diagnostic;
    }

    const char* const digits     = message.data() + lineStart;
    const char* const messageEnd = message.data() + message.size();

    const auto [lineEnd, error] = std::from_chars(digits, messageEnd, diagnostic.line);

    if (error == std::errc() && lineEnd < messageEnd && *lineEnd == ':') {
        const std::string_view text(lineEnd + 1, messageEnd);

        const std::size_t firstCharacter = text.find_first_not_of(" \t\r\n");

        if (firstCharacter != std::string_view::npos) {
            diagnostic.message = std::string(text.substr(firstCharacter));
        }
    }

    return diagnostic;
}

static void outlineVariables(ScriptOutline& outline, const Luau::AstExprFunction& function, ScriptOutlineEntry::Kind kind)
{
    const char* detail = "self";

    if (function.args.size == 0) {
        return;
    }

    if (kind == ScriptOutlineEntry::Kind::Global) {
        detail = "shared";
    }

    const Luau::AstLocal* const table = function.args.data[0];

    for (Luau::AstStat* const statement : function.body->body) {
        const Luau::AstStatAssign* const assignment = statement->as<Luau::AstStatAssign>();

        if (assignment == nullptr) {
            continue;
        }

        for (Luau::AstExpr* const target : assignment->vars) {
            const Luau::AstExprIndexName* const field = target->as<Luau::AstExprIndexName>();

            if (field == nullptr || field->expr->as<Luau::AstExprLocal>() == nullptr || field->expr->as<Luau::AstExprLocal>()->local != table) {
                continue;
            }

            const int line = static_cast<int>(statement->location.begin.line) + 1;

            outline.entries.push_back({ kind, field->index.value, detail, line });
        }
    }
}

static void outlineFunction(ScriptOutline& outline, const Luau::AstStatFunction& statement)
{
    const Luau::AstExprIndexName* const name     = statement.name->as<Luau::AstExprIndexName>();
    const Luau::AstExprFunction&        function = *statement.func;

    const int line = static_cast<int>(statement.location.begin.line) + 1;

    std::string parameters;

    if (name == nullptr) {
        return;
    }

    const std::string_view functionName = name->index.value;

    for (std::size_t index = 1; index < function.args.size; ++index) {
        if (! parameters.empty()) {
            parameters += ", ";
        }

        parameters += function.args.data[index]->name.value;
    }

    outline.entries.push_back({ ScriptOutlineEntry::Kind::Function, std::string(functionName) + "(" + parameters + ")", "function", line });

    if (functionName == "init") {
        outlineVariables(outline, function, ScriptOutlineEntry::Kind::Member);
    }

    if (functionName == "initShared") {
        outlineVariables(outline, function, ScriptOutlineEntry::Kind::Global);
    }
}

static ScriptOutline makeOutline(const Luau::AstStatBlock& root)
{
    ScriptOutline outline;

    for (Luau::AstStat* const statement : root.body) {
        const Luau::AstStatLocal*    const local    = statement->as<Luau::AstStatLocal>();
        const Luau::AstStatFunction* const function = statement->as<Luau::AstStatFunction>();

        const bool declaresTable = local != nullptr && local->vars.size == 1 && local->values.size == 1 && local->values.data[0]->is<Luau::AstExprTable>();

        if (declaresTable && outline.className.empty()) {
            outline.className = local->vars.data[0]->name.value;
        }

        if (function != nullptr) {
            outlineFunction(outline, *function);
        }
    }

    std::ranges::stable_sort(outline.entries, {}, &ScriptOutlineEntry::line);

    return outline;
}

static std::optional<ScriptDiagnostic> findFunctions(ScriptProgram& program, int tableIndex)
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
                program.transferRef = LUA_NOREF;

                lua_pop(state, 1);
            }

            *ref = lua_ref(state, -1);
        }
        else if (! lua_isnil(state, -1)) {
            return ScriptDiagnostic { std::string("'") + name + "' must be a function", 1, 1, 1 };
        }

        lua_pop(state, 1);
    }

    return std::nullopt;
}

static std::optional<ScriptDiagnostic> runChunk(ScriptProgram& program, const std::string& bytecode)
{
    static constexpr const char* missingTable = "the script must end by returning its table, as in 'return Traversal'";

    lua_State* const state = program.state;

    int chunkSafepoints = ScriptProgram::safepointBudget;
    int status          = LUA_OK;

    lua_pushcfunction(state, &ScriptProgram::transferTables, "checkpoint");

    program.transferRef = lua_ref(state, -1);

    lua_pop(state, 1);

    lua_newtable(state);

    program.checkpointRef = lua_ref(state, -1);

    lua_pop(state, 1);

    lua_getref(state, program.environmentRef);
    lua_getref(state, program.errorHandlerRef);

    const int errorHandler = lua_gettop(state);
    const int environment  = errorHandler - 1;

    const std::string loadName = "=" + std::string(chunkName);

    if (luau_load(state, loadName.c_str(), bytecode.data(), bytecode.size(), environment) != 0) {
        return runtimeDiagnostic(lua_tostring(state, -1));
    }

    program.pool.callBytes         = 0;
    program.pool.capsCall          = true;
    lua_callbacks(state)->userdata = &chunkSafepoints;
    status                         = lua_pcall(state, 0, 1, errorHandler);
    lua_callbacks(state)->userdata = nullptr;
    program.pool.capsCall          = false;

    if (status != LUA_OK) {
        return runtimeDiagnostic(lua_tostring(state, -1));
    }

    if (! lua_istable(state, -1)) {
        return ScriptDiagnostic { missingTable, 1, 1, 1 };
    }

    const int table = lua_gettop(state);

    lua_pushnil(state);

    if (lua_next(state, environment) != 0) {
        program.transferRef = LUA_NOREF;

        lua_pop(state, 2);
    }

    std::optional<ScriptDiagnostic> failure = findFunctions(program, table);

    lua_setreadonly(state, environment, true);
    lua_settop(state, 0);

    return failure;
}

static std::atomic<std::uint64_t> compileCount { 0 };

ScriptCompileResult checkTraversalScript(const std::string& source)
{
    ScriptCompileResult result;

    Luau::Allocator       allocator;
    Luau::AstNameTable    names(allocator);
    Luau::CompileOptions  options;
    Luau::BytecodeBuilder builder;

    const Luau::ParseResult parsed = Luau::Parser::parse(source.data(), source.size(), names, allocator);

    for (const Luau::ParseError& error : parsed.errors) {
        result.diagnostics.push_back(diagnosticAt(source, error.getLocation(), error.getMessage(), ScriptDiagnostic::Severity::Error));
    }

    if (parsed.root != nullptr) {
        result.outline = makeOutline(*parsed.root);
    }

    if (! result.diagnostics.empty()) {
        return result;
    }

    options.mutableGlobals = mutableGlobals.data();

    try {
        Luau::compileOrThrow(builder, parsed, names, options);

        result.bytecode = builder.getBytecode();
    }
    catch (const Luau::CompileError& error) {
        result.diagnostics.push_back(diagnosticAt(source, error.getLocation(), error.what(), ScriptDiagnostic::Severity::Error));
    }

    if (parsed.root != nullptr) {
        ScriptTypeChecker(source).check(*parsed.root, result.diagnostics);
    }

    return result;
}

ScriptCompileResult compileTraversalScript(const std::string& source)
{
    ScriptCompileResult result = checkTraversalScript(source);

    if (! result.succeeded()) {
        return result;
    }

    std::shared_ptr<ScriptProgram> program = std::make_shared<ScriptProgram>();

    if (program->state == nullptr || !ScriptBindings::install(*program)) {
        result.diagnostics.push_back({ "Could not initialise the script runtime" });

        return result;
    }

    std::optional<ScriptDiagnostic> failure = runChunk(*program, result.bytecode);

    if (failure.has_value()) {
        result.diagnostics.push_back(std::move(*failure));

        return result;
    }

    lua_gc(program->state, LUA_GCCOLLECT, 0);
    lua_gc(program->state, LUA_GCSTOP, 0);

    if (program->pool.lockFailed) {
        result.diagnostics.push_back({ "Script memory could not be locked in RAM. Playback may pause during paging.", 1, 1, 1, ScriptDiagnostic::Severity::Warning });
    }

    program->pool.cleanupBytes = 0;

    program->generation = ++compileCount;
    result.program      = std::move(program);

    return result;
}

const char* defaultTraversalScriptSource()
{
    return
        "-- main runs each time a note ends. It moves the walk\n"
        "-- one node and plays that node as it is written.\n"
        "\n"
        "local Traversal = {}\n"
        "\n"
        "function Traversal.main(self)\n"
        "    local node = advance(1)\n"
        "\n"
        "    if node == nil then\n"
        "        return\n"
        "    end\n"
        "\n"
        "    playNote(node, node.pitch, node.duration, node.velocity)\n"
        "end\n"
        "\n"
        "return Traversal\n";
}
