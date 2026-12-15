#include "ScriptTypeChecker.h"

#include "ScriptBindings.h"
#include "ScriptDeclarations.h"
#include "Luau/BuiltinDefinitions.h"
#include "Luau/ConfigResolver.h"
#include "Luau/Error.h"
#include "Luau/Frontend.h"
#include "Luau/LinterConfig.h"
#include "Luau/Scope.h"
#include "Luau/Type.h"
#include "Luau/TypeArena.h"

#include <array>
#include <exception>

ScriptTypeChecker::ScriptTypeChecker(const std::string& scriptSource)
    : source(scriptSource)
{
}

std::optional<Luau::SourceCode> ScriptTypeChecker::readSource(const Luau::ModuleName& name)
{
    return Luau::SourceCode { source, Luau::SourceCode::Module };
}

static void removeClosedLibraries(Luau::GlobalTypes& globals)
{
    const Luau::TypeId mathType  = Luau::getGlobalBinding(globals, "math");
    const Luau::TypeId debugType = Luau::getGlobalBinding(globals, "debug");

    if (Luau::TableType* const debugTable = Luau::getMutable<Luau::TableType>(debugType)) {
        debugTable->props.erase("info");
    }

    for (const char* const library : ScriptBindings::closedLibraries) {
        const Luau::AstName libraryName = globals.globalNames.names->get(library);

        globals.globalScope->bindings.erase(libraryName);
    }

    if (Luau::TableType* const mathTable = Luau::getMutable<Luau::TableType>(mathType)) {
        for (const char* const function : ScriptBindings::closedMathFunctions) {
            mathTable->props.erase(function);
        }
    }
}

static constexpr std::array<Luau::LintWarning::Code, 2> reportedLintCodes {
    Luau::LintWarning::Code_DuplicateCondition,
    Luau::LintWarning::Code_UnreachableCode
};

static ScriptDiagnostic warningAt(const Luau::Location& location, const std::string& message)
{
    const int line   = static_cast<int>(location.begin.line) + 1;
    const int column = static_cast<int>(location.begin.column) + 1;
    const int width  = static_cast<int>(location.end.column) - static_cast<int>(location.begin.column);

    ScriptDiagnostic warning { message, line, column, 1, ScriptDiagnostic::Severity::Warning };

    if (location.end.line == location.begin.line && width > 0) {
        warning.length = width;
    }

    return warning;
}

void ScriptTypeChecker::check(const Luau::AstStatBlock& root, std::vector<ScriptDiagnostic>& diagnostics)
{
    for (Luau::AstStat* const statement : root.body) {
        const auto* function = statement->as<Luau::AstStatFunction>();

        if (function == nullptr) {
            continue;
        }

        const auto* name = function->name->as<Luau::AstExprIndexName>();

        if (name != nullptr && std::string_view(name->index.value) == "advance") {
            function->func->body->visit(this);
        }
    }

    diagnostics.insert(diagnostics.end(), capturedWrites.begin(), capturedWrites.end());

    const std::string declarationsName = "@sequencetree";
    const std::string checkedName      = std::string(moduleName);

    Luau::NullConfigResolver configResolver;

    Luau::LintOptions lintOptions;

    configResolver.defaultConfig.mode = Luau::Mode::Strict;

    for (const Luau::LintWarning::Code code : reportedLintCodes) {
        lintOptions.enableWarning(code);
    }

    try {
        Luau::Frontend frontend(Luau::SolverMode::Old, this, &configResolver);

        frontend.options.runLintChecks       = true;
        frontend.options.enabledLintWarnings = lintOptions;

        Luau::registerBuiltinGlobals(frontend, frontend.globals);

        removeClosedLibraries(frontend.globals);

        frontend.loadDefinitionFile(frontend.globals, frontend.globals.globalScope, scriptDeclarations, declarationsName, false);

        Luau::freeze(frontend.globals.globalTypes);

        const Luau::CheckResult result = frontend.check(checkedName);

        for (const Luau::TypeError& error : result.errors) {
            const std::string message = Luau::toString(error);

            diagnostics.push_back(warningAt(error.location, message));
        }

        for (const Luau::LintWarning& lint : result.lintResult.warnings) {
            diagnostics.push_back(warningAt(lint.location, lint.text));
        }
    }
    catch (const std::exception&) {
        return;
    }
}

static constexpr const char* capturedWriteWarning = "Trial calls to advance cannot undo writes to a captured variable. Store this value directly on self or shared.";

bool ScriptTypeChecker::visit(Luau::AstStatAssign* statement)
{
    for (Luau::AstExpr* const target : statement->vars) {
        const auto* local = target->as<Luau::AstExprLocal>();

        if (local != nullptr && local->upvalue) {
            capturedWrites.push_back(warningAt(target->location, capturedWriteWarning));
        }
    }

    return true;
}

bool ScriptTypeChecker::visit(Luau::AstStatCompoundAssign* statement)
{
    const auto* local = statement->var->as<Luau::AstExprLocal>();

    if (local != nullptr && local->upvalue) {
        capturedWrites.push_back(warningAt(statement->var->location, capturedWriteWarning));
    }

    return true;
}
