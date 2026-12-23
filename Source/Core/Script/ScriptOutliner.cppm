module SequenceTree.Core:ScriptOutliner;

import "Libraries/Scripting.h";
import std;

import :ScriptCompiler;

/*
    outlineScript lists the functions of a parsed traversal rule and the variables that its init
    and initShared functions set, in the order they appear in the source. checkTraversalScript
    returns the list as a ScriptOutline, which the rule editor shows beside the rule.

    outlineScript runs on the thread that compiles the rule, never on the audio thread.
*/

ScriptOutline outlineScript(const Luau::AstStatBlock& root);
