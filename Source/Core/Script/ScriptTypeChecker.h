#pragma once

#include "Luau/Ast.h"
#include "Luau/FileResolver.h"
#include "ScriptCompiler.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

/*
    Luau's type checker run over one traversal script, in strict mode, with the types of
    everything the bindings offer loaded from the declarations file, so a misspelt node property
    or a value of the wrong kind is found while the script is written. What it finds comes back as
    warnings: they are shown where the script is edited but never stop a script from playing, since
    strict checking also questions scripts that play correctly. It hands the checker the script's
    text itself, as the only file the checker can read. The libraries the bindings take away are
    taken from the checker too, so a script that reaches for one is warned before it plays. Two of
    Luau's lint checks run beside it, a condition tested twice and code that can never run, because
    they point at a script that does something other than its author meant; the checks that flag
    every unused or reused name are left off, since a short script keeps such names on purpose.

    It also warns when advance changes a captured local, since a trial call cannot undo that
    assignment. The compiler runs one on every check, after the grammar has read without errors.
*/

class ScriptTypeChecker : public Luau::FileResolver, private Luau::AstVisitor
{
public:

    explicit ScriptTypeChecker(const std::string& scriptSource);

    std::optional<Luau::SourceCode> readSource(const Luau::ModuleName& name) override;

    void check(const Luau::AstStatBlock& root, std::vector<ScriptDiagnostic>& diagnostics);

    static constexpr std::string_view moduleName = "rule";

    std::string source;

private:

    bool visit(Luau::AstStatAssign* statement) override;
    bool visit(Luau::AstStatCompoundAssign* statement) override;

    std::vector<ScriptDiagnostic> capturedWrites;
};
