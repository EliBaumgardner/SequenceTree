module SequenceTree.Core:ScriptLoader;

import std;

import :ScriptCompiler;
import :ScriptProgram;

/*
    ScriptLoader runs a Luau script's setup and checks the functions it returns for playback. It
    also detects variables those functions retain outside the tables saved for each voice.
    Restoring only the tables could leave a counter ahead of the music, so such a rule prevents
    playback from saving a loop position.
*/

struct LoadedRule
{
    std::optional<ScriptDiagnostic> failure;

    bool keepsOwnState = false;
};

LoadedRule loadRule(ScriptProgram& program, const std::string& bytecode);
