module;

#include "Luau/Location.h"

#include <cstddef>
#include <string>

module SequenceTree.Core:ScriptDiagnostics;

import :ScriptCompiler;

/*
    The script compiler and ScriptTypeChecker use diagnosticAt to report errors and warnings
    in traversal rules. Luau counts lines and columns from zero. diagnosticAt adds one to each
    so ErrorLogPane can display the position as the user sees it in the rule editor.

    ScriptDiagnostic records the length of a single-line span. For an empty span or one that
    crosses a line break, diagnosticAt records one character at the start.
*/

ScriptDiagnostic diagnosticAt(const Luau::Location& location, const std::string& message, ScriptDiagnostic::Severity severity);
