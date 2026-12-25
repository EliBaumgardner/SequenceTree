module SequenceTree.Core:ScriptDiagnostics;

import "Libraries/Scripting.h";
import std;

import :ScriptCompiler;

/*
    ScriptDiagnostics locates errors in the source text of a Luau rule. The compiler reports
    offsets in bytes, while the rule editor highlights characters. Accounting for multibyte
    characters keeps an error underline on the right word even after accented text.
*/

inline constexpr std::string_view ruleChunkName = "rule";

ScriptDiagnostic diagnosticAt     (std::string_view source, const Luau::Location& location, const std::string& message, ScriptDiagnostic::Severity severity);
ScriptDiagnostic runtimeDiagnostic(std::string_view message);
