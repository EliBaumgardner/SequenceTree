export module SequenceTree.Core:ScriptCompiler;

import std;

import :ScriptProgram;

/*
    ScriptCompiler turns a Luau traversal rule into a program playback can run. It first checks
    the text and builds an outline, then runs the script's setup under execution and memory
    limits. The rule editor uses this full compilation path so it can report setup failures even
    in syntactically valid scripts.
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
