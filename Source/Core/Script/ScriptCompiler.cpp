module SequenceTree.Core;

import :ScriptBindings;
import :ScriptDiagnostics;
import :ScriptLibraryCosts;
import :ScriptLoader;
import :ScriptOutliner;
import :ScriptTypeChecker;

static constexpr std::array<const char*, 3> mutableGlobals { "current", "shared", nullptr };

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
        result.outline = outlineScript(*parsed.root);
    }

    if (! result.diagnostics.empty()) {
        return result;
    }

    options.mutableGlobals   = mutableGlobals.data();
    options.disabledBuiltins = ScriptLibraryCosts::disabledShortcuts.data();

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

    if (program->state == nullptr) {
        result.diagnostics.push_back({ "Could not initialise the script runtime" });

        return result;
    }

    ScriptBindings::install(*program);

    const LoadedRule rule = loadRule(*program, result.bytecode);

    if (rule.failure.has_value()) {
        result.diagnostics.push_back(*rule.failure);

        return result;
    }

    if (! rule.keepsOwnState) {
        program->prepareCheckpoints();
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
        "-- Moving to a note and sounding it are separate choices.\n"
        "-- Leave out playNote to turn this step into a rest.\n"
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
