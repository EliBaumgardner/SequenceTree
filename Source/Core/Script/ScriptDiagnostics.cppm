module SequenceTree.Core:ScriptDiagnostics;

import "Libraries/Scripting.h";
import std;

import :ScriptCompiler;

/*
    The script compiler and ScriptTypeChecker use diagnosticAt to report errors and warnings
    in traversal rules. Luau counts lines and columns from zero, and columns in bytes. diagnosticAt
    reads the rule's source to count the column in characters, as the rule editor does, and adds
    one to the line and the column so ErrorLogPane can display the position as the user sees it.

    ScriptDiagnostic records the length of a single-line span in characters. For an empty span or
    one that crosses a line break, diagnosticAt records one character at the start.

    An error raised while the top level of a rule runs arrives as text that starts with
    ruleChunkName and a line number. runtimeDiagnostic moves that line number into the
    ScriptDiagnostic it returns.

    diagnosticAt and runtimeDiagnostic run on the thread that compiles the rule, never on the audio
    thread.
*/

inline constexpr std::string_view ruleChunkName = "rule";

ScriptDiagnostic diagnosticAt     (std::string_view source, const Luau::Location& location, const std::string& message, ScriptDiagnostic::Severity severity);
ScriptDiagnostic runtimeDiagnostic(std::string_view message);
