#pragma once

#include <expected>
#include <string>
#include <vector>

#include "Core/Script/ScriptSyntaxTree.h"
#include "ScriptCodeWriter.h"
#include "ScriptSymbols.h"


/*
    The part of the compiler that writes a value: a number, a name, a node's property, a call, or an
    arithmetic, comparison or logic operation, as instructions that leave the value on the audio
    thread's stack. It checks what the grammar alone cannot: that a name is declared, a property
    exists, a call has the right arguments and the types agree, converting between number types
    where that is allowed. An error is recorded against the text it concerns and the value is given
    up, so the statement holding it is dropped.

    What the language offers by name - a node's properties, what the running traversal tells a
    script, the built-in functions and the reserved words - is held in tables, so adding one is a
    row. The way every part of the emitter records an error sits here too, since every part reads
    this file.

    Emitter owns one beside the StatementEmitter, which asks it for each value a statement needs;
    both write through the same CodeWriter and read names from the same Symbols.
*/

enum class FieldAccess   { ReadOnly, Writable };
enum class InsideAdvance { Allowed, Refused };
enum class NameUse       { Member, Value, Assignment, Property };

struct FieldEntry
{
    const char* name;

    ScriptField field;
    ValueType   type;
    FieldAccess access;
};

struct ContextEntry
{
    const char* name;

    ScriptContextValue value;
};

struct BuiltinEntry
{
    const char* scope;
    const char* name;

    std::vector<ValueType> parameterTypes;

    ValueType returnType;

    ScriptOpcode opcode;

    InsideAdvance insideAdvance;
};

struct StorageOpcodes
{
    Storage storage;

    ScriptOpcode load;
    ScriptOpcode store;
};

struct ReservedUse
{
    NameUse use;

    const char* name;
    const char* message;
};

struct EmitFailure {};

template <typename Value>
using Emitted = std::expected<Value, EmitFailure>;

using EmitStatus = Emitted<void>;

inline constexpr StorageOpcodes storageOpcodeTable[] = {
    { Storage::Local,  ScriptOpcode::PushLocal,  ScriptOpcode::StoreLocal },
    { Storage::Member, ScriptOpcode::PushMember, ScriptOpcode::StoreMember },
    { Storage::Global, ScriptOpcode::PushGlobal, ScriptOpcode::StoreGlobal }
};

[[nodiscard]] std::unexpected<EmitFailure> fail(std::vector<ScriptDiagnostic>& diagnostics, const std::string& message, const Expression& expression);
[[nodiscard]] std::unexpected<EmitFailure> fail(std::vector<ScriptDiagnostic>& diagnostics, const std::string& message, const Statement& statement);

class ExpressionEmitter
{
public:

    ExpressionEmitter(CodeWriter& writer, const Symbols& names, std::vector<ScriptDiagnostic>& diagnosticList, std::vector<double>& constantList)
        : code       (writer),
          diagnostics(diagnosticList),
          constants  (constantList),
          symbols    (names) {}

    [[nodiscard]] Emitted<ValueType> emitExpression(const Expression& expression);

    [[nodiscard]] Emitted<const FieldEntry*> nodeField(const Expression& expression);

    [[nodiscard]] bool emitConversion(ValueType from, ValueType to);

    static const char* reservedMessage(const std::string& name, NameUse use);

    std::vector<std::string> imports;

private:

    [[nodiscard]] Emitted<ValueType> emitName (const Expression& expression);
    [[nodiscard]] Emitted<ValueType> emitField(const Expression& expression);
    [[nodiscard]] Emitted<ValueType> emitCall (const Expression& expression);

    [[nodiscard]] Emitted<ValueType> emitUnary  (const Expression& expression);
    [[nodiscard]] Emitted<ValueType> emitBinary (const Expression& expression);
    [[nodiscard]] Emitted<ValueType> emitLogical(const Expression& expression);

    [[nodiscard]] Emitted<ScriptOpcode> binaryOpcode(const Expression& expression);
    EmitStatus                          emitArguments(const std::vector<ValueType>& parameterTypes, const Expression& expression);

    CodeWriter&                    code;
    std::vector<ScriptDiagnostic>& diagnostics;
    std::vector<double>&           constants;

    const Symbols& symbols;
};
