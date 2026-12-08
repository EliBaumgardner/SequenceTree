#pragma once

#include <span>
#include <vector>

#include "Core/Script/ScriptSyntaxTree.h"
#include "ScriptCodeWriter.h"
#include "ScriptExpressionEmitter.h"
#include "ScriptSymbols.h"


/*
    The part of the compiler that writes a function's body, one statement at a time, as instructions
    for the audio thread. It declares a block's variables and gives their slots back when the block
    closes, stores into variables and node properties, and writes the jumps of conditions and
    loops, filling in each loop's break and continue once the loop's end is known. A print writes
    one instruction per piece, its quoted text kept once each in the script's text table, and one
    that ends the line. A statement that fails is dropped together with the variables it declared,
    and writing goes on with the next, so one compile reports several errors.

    Emitter owns one and hands it each function's body. It asks the ExpressionEmitter for every
    value a statement needs, and both write through the same CodeWriter and keep names in the same
    Symbols.
*/

class StatementEmitter
{
public:

    StatementEmitter(ExpressionEmitter& expressionEmitter, CodeWriter& writer, Symbols& names, std::vector<ScriptDiagnostic>& diagnosticList)
        : expressions(expressionEmitter),
          code       (writer),
          symbols    (names),
          diagnostics(diagnosticList) {}

    void emitSequence(std::span<const StatementPtr> statements);

    std::vector<std::string> stringLiterals;

private:

    void emitBlock(std::span<const StatementPtr> body);

    [[nodiscard]] EmitStatus emitStatement  (const Statement& statement);
    [[nodiscard]] EmitStatus emitDeclare    (const Statement& statement);
    [[nodiscard]] EmitStatus emitAssign     (const Statement& statement);
    [[nodiscard]] EmitStatus emitAssignField(const Statement& statement);

    [[nodiscard]] EmitStatus emitIf   (const Statement& statement);
    [[nodiscard]] EmitStatus emitFor  (const Statement& statement);
    [[nodiscard]] EmitStatus emitWhile(const Statement& statement);

    [[nodiscard]] EmitStatus emitBreak   (const Statement& statement);
    [[nodiscard]] EmitStatus emitContinue(const Statement& statement);
    [[nodiscard]] EmitStatus emitReturn  (const Statement& statement);

    [[nodiscard]] EmitStatus emitPrint        (const Statement& statement);
    [[nodiscard]] EmitStatus emitPrintArgument(const Expression& argument);

    EmitStatus emitForTarget(const Statement& statement);
    EmitStatus emitDeclaredValue(const Statement& statement, ValueType& type);

    ExpressionEmitter&             expressions;
    CodeWriter&                    code;
    Symbols&                       symbols;
    std::vector<ScriptDiagnostic>& diagnostics;

    std::vector<LoopFrame> loopStack;
};
