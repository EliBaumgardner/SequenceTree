#pragma once

#include <string>
#include <vector>

#include "RTScript.h"

/*
    The way into the traversal scripting language: one call that turns a script's text into the
    compiled form the audio thread runs. It runs three phases in order - splitting the text into
    words, checking the grammar into a syntax tree, and writing instructions - and stops at the
    first phase that finds errors, which come back as messages tied to the place in the text they
    concern. Each compile starts fresh. The result also carries an outline of the script's class,
    variables and functions, filled whenever the text could be split into words, so the editor can
    show it while the script still has errors. The header also holds the script a new rule starts
    with.

    It runs on the message thread: AudioSnapshotPublisher compiles the rule that plays, and
    TraversalRulesWindow compiles the text being edited to show its errors.
*/

struct ScriptDiagnostic
{
    std::string message;
    int         line   = 1;
    int         column = 1;
    int         length = 1;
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
    RTScript                      script;
    std::vector<ScriptDiagnostic> diagnostics;

    ScriptOutline outline;

    [[nodiscard]] bool succeeded() const { return diagnostics.empty(); }
};

ScriptCompileResult compileTraversalScript(const std::string& source);

const char* defaultTraversalScriptSource();
