module SequenceTree.Core:ScriptTypeChecker;

import "Libraries/Scripting.h";
import std;

import :ScriptCompiler;

/*
    ScriptTypeChecker warns rule authors about mistakes that valid Luau syntax can hide. It checks
    the rule against SequenceTree's scripting interface and flags writes to variables captured by
    the branch selection function. Playback can call that function to predict a branch and again
    to take it, advancing a captured counter twice.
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

    void collectCapturedWrites(const Luau::AstStatBlock& root);

    bool visit(Luau::AstStatAssign* statement) override;
    bool visit(Luau::AstStatCompoundAssign* statement) override;

    std::vector<ScriptDiagnostic> capturedWrites;
};
