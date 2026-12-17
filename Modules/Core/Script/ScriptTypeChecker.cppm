module;

#include "Luau/Ast.h"
#include "Luau/FileResolver.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

module SequenceTree.Core:ScriptTypeChecker;

import :ScriptCompiler;

/*
    ScriptTypeChecker checks a traversal script against the Luau types in
    ScriptDeclarations::source. The rule editor can warn about a misspelled node property
    or an argument of the wrong type before the user starts playback.

    checkTraversalScript reports these findings as warnings. A type warning alone does not prevent
    playback.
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
