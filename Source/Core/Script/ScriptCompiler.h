#pragma once

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "ScriptProgram.h"

/*
    The way into traversal scripts, which are written in Luau. Checking a script reports every
    grammar error with the line, column and length it concerns, outlines the script's table - its
    functions and the variables its init functions set - even while it has errors, compiles it, and
    type-checks it; what the type checker finds is a warning that never stops a script from playing.
    Compiling a script checks it and then builds the program the audio thread runs, running the
    script once to find its functions; an error in that first run is reported like a grammar error.
    Each compile starts fresh and gets a number of its own. The header also holds the script a new
    rule starts with.

    It runs on the message thread: TraversalRulesWindow compiles the text being edited to show
    every error playback would meet and throws the program away, and AudioSnapshotPublisher
    compiles the rule that plays.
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
