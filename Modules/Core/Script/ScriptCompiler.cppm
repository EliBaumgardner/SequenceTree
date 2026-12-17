module;

#include <algorithm>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

export module SequenceTree.Core:ScriptCompiler;

import :ScriptProgram;

/*
    SequenceTree uses two stages to turn a Luau traversal rule into a playable script.
    checkTraversalScript produces an outline and diagnostics for the rule editor. Type warnings
    allow compilation to continue.

    compileTraversalScript also runs the top level of the script to find the rule's functions. It
    holds the top level to the allowance of one call (ScriptProgram::safepointBudget steps and
    ScriptMemoryPool::callCapBytes of memory), so what the top level keeps cannot crowd out the
    calls made during playback; a top level that goes over fails to compile with a diagnostic. If
    the run succeeds, AudioSnapshotPublisher can publish the resulting ScriptProgram for playback.
*/

export struct ScriptDiagnostic
{
    enum class Severity { Error, Warning };

    std::string message;

    int line   = 1;
    int column = 1;
    int length = 1;

    Severity severity = Severity::Error;
};

export struct ScriptOutlineEntry
{
    enum class Kind { Global, Member, Function };

    Kind kind = Kind::Member;

    std::string name;
    std::string detail;

    int line = 1;
};

export struct ScriptOutline
{
    std::string className;

    std::vector<ScriptOutlineEntry> entries;
};

export struct ScriptCompileResult
{
    std::shared_ptr<ScriptProgram> program;
    std::vector<ScriptDiagnostic>  diagnostics;

    ScriptOutline outline;

    std::string bytecode;

    [[nodiscard]] bool succeeded() const
    {
        return std::ranges::none_of(diagnostics, [] (const ScriptDiagnostic& diagnostic) { return diagnostic.severity == ScriptDiagnostic::Severity::Error; });
    }
};

export ScriptCompileResult checkTraversalScript  (const std::string& source);
export ScriptCompileResult compileTraversalScript(const std::string& source);

export const char* defaultTraversalScriptSource();
