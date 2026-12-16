#pragma once

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "ScriptProgram.h"

/*
    SequenceTree uses two stages to turn a Luau traversal rule into a playable script.
    checkTraversalScript produces an outline and diagnostics for the rule editor. Type warnings
    allow compilation to continue.

    compileTraversalScript also runs the top level of the script to find the rule's functions. If
    that succeeds, AudioSnapshotPublisher can publish the resulting ScriptProgram for playback.
*/

struct ScriptDiagnostic
{
    enum class Severity { Error, Warning };

    std::string message;

    int line   = 1;
    int column = 1;
    int length = 1;

    Severity severity = Severity::Error;
};

struct ScriptOutlineEntry
{
    enum class Kind { Global, Member, Function };

    Kind kind = Kind::Member;

    std::string name;
    std::string detail;

    int line = 1;
};

struct ScriptOutline
{
    std::string className;

    std::vector<ScriptOutlineEntry> entries;
};

struct ScriptCompileResult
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

ScriptCompileResult checkTraversalScript  (const std::string& source);
ScriptCompileResult compileTraversalScript(const std::string& source);

const char* defaultTraversalScriptSource();
