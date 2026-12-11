#include "ScriptTypeChecker.h"

#include "Core/Traversal/ScriptDeclarations.h"
#include "Luau/BuiltinDefinitions.h"
#include "Luau/ConfigResolver.h"
#include "Luau/Error.h"
#include "Luau/Frontend.h"
#include "Luau/TypeArena.h"

#include <exception>

ScriptTypeChecker::ScriptTypeChecker(const std::string& scriptSource)
    : source(scriptSource)
{
}

std::optional<Luau::SourceCode> ScriptTypeChecker::readSource(const Luau::ModuleName& name)
{
    return Luau::SourceCode { source, Luau::SourceCode::Module };
}

void ScriptTypeChecker::check(std::vector<ScriptDiagnostic>& diagnostics)
{
    const std::string declarationsName = "@sequencetree";
    const std::string checkedName      = std::string(moduleName);

    Luau::NullConfigResolver configResolver;

    configResolver.defaultConfig.mode = Luau::Mode::Strict;

    try {
        Luau::Frontend frontend(Luau::SolverMode::Old, this, &configResolver);

        Luau::registerBuiltinGlobals(frontend, frontend.globals);

        frontend.loadDefinitionFile(frontend.globals, frontend.globals.globalScope, scriptDeclarations, declarationsName, false);

        Luau::freeze(frontend.globals.globalTypes);

        const Luau::CheckResult result = frontend.check(checkedName);

        for (const Luau::TypeError& error : result.errors) {
            const Luau::Location& location = error.location;

            const int line   = static_cast<int>(location.begin.line) + 1;
            const int column = static_cast<int>(location.begin.column) + 1;
            const int width  = static_cast<int>(location.end.column) - static_cast<int>(location.begin.column);

            ScriptDiagnostic warning { Luau::toString(error), line, column, 1, ScriptDiagnostic::Severity::Warning };

            if (location.end.line == location.begin.line && width > 0) {
                warning.length = width;
            }

            diagnostics.push_back(warning);
        }
    }
    catch (const std::exception&) {
        return;
    }
}
