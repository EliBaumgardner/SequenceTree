module SequenceTree.Core:ScriptLoader;

import std;

import :ScriptCompiler;
import :ScriptProgram;

/*
    loadRule runs the top level of a compiled traversal rule once, on the message thread, and
    stores references to the functions it returns in the ScriptProgram. The top level may use as
    many steps and as much memory as one call during playback.

    LoadedRule::failure explains why a rule cannot be used. LoadedRule::keepsOwnState is true when
    the rule keeps values outside self and shared, in a global or in a variable its functions
    capture. compileTraversalScript prepares checkpoints only for a rule that does not, because
    ScriptProgram::checkpointTables copies self and shared alone.
*/

struct LoadedRule
{
    std::optional<ScriptDiagnostic> failure;

    bool keepsOwnState = false;
};

LoadedRule loadRule(ScriptProgram& program, const std::string& bytecode);
