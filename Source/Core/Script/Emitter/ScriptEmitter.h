#pragma once

#include <span>
#include <vector>

#include "Core/Script/ScriptSyntaxTree.h"
#include "ScriptCodeWriter.h"
#include "ScriptExpressionEmitter.h"
#include "ScriptStatementEmitter.h"
#include "ScriptSymbols.h"

/*
    The compiler's last phase: it walks the syntax tree and writes the instructions the audio thread
    runs. It is also where a script's meaning is checked, which the grammar alone cannot do. It
    declares the variables outside the class, the class's members and its functions, then writes
    each function, handing the body to the StatementEmitter, which asks the ExpressionEmitter for
    every value, and last the functions that give the variables their starting values. Each error
    is recorded against the text it concerns and writing goes on, so one compile reports several
    errors. It also measures the deepest stack and most variables each function needs, and rejects
    a script that would exceed what the audio thread allows. Last it gives the script its debug
    table: the printed text, the line each instruction came from and each function's name and
    first instruction.

    It owns the Symbols that keep the names in scope and the CodeWriter that writes the
    instructions and counts the stack, and both halves share them. Each compile makes one and
    discards it.
*/

class Emitter
{
public:

    Emitter(RTScript& target, std::vector<ScriptDiagnostic>& diagnosticList)
        : script     (target),
          diagnostics(diagnosticList),
          code       (target.instructions),
          expressions(code, symbols, diagnosticList, target.constants),
          statements (expressions, code, symbols, diagnosticList) {}

    void run(const ClassDeclaration& declaration);

private:

    void declareMembers  (std::span<const MemberDeclaration> declarations, std::vector<LocalBinding>& bindings, std::vector<double>& defaults, Storage storage);
    void declareFunctions(const ClassDeclaration& declaration);

    void emitFunction     (const FunctionDeclaration& declaration, const FunctionSignature& signature);
    void emitInitialValues(std::span<const MemberDeclaration> declarations, std::span<const LocalBinding> bindings, ScriptOpcode storeOpcode);

    [[nodiscard]] int emitInitializer(std::span<const MemberDeclaration> declarations, std::span<const LocalBinding> bindings, ScriptOpcode storeOpcode);

    [[nodiscard]] EmitStatus emitInitialValue(const MemberDeclaration& variable, int slot, ScriptOpcode storeOpcode);

    [[nodiscard]] std::shared_ptr<const RTScript::DebugInfo> makeDebugInfo() const;

    static constexpr const char* initializerName = "starting values";

    RTScript&                      script;
    std::vector<ScriptDiagnostic>& diagnostics;

    CodeWriter code;
    Symbols    symbols;

    ExpressionEmitter expressions;
    StatementEmitter  statements;
};
