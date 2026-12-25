module SequenceTree.Core:ScriptOutliner;

import "Libraries/Scripting.h";
import std;

import :ScriptCompiler;

/*
    ScriptOutliner builds the rule editor's navigation list from the declarations Luau can parse.
    A user can still jump to an earlier function while an unfinished line prevents the script from
    compiling.
*/

ScriptOutline outlineScript(const Luau::AstStatBlock& root);
