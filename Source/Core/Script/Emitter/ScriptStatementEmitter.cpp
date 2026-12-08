#include "ScriptStatementEmitter.h"

#include "ScriptTypes.h"

#include <algorithm>
#include <utility>

void StatementEmitter::emitSequence(std::span<const StatementPtr> statements)
{
    for (const StatementPtr& statement : statements) {
        const ScopeMark mark { symbols.function.scopeStart, symbols.function.locals.size(), symbols.function.nextSlot };

        if (! emitStatement(*statement)) {
            symbols.restore(mark);

            code.stack.depth = 0;
        }
    }
}

void StatementEmitter::emitBlock(std::span<const StatementPtr> body)
{
    const ScopeMark outer = symbols.openScope();

    emitSequence(body);

    symbols.restore(outer);
}

EmitStatus StatementEmitter::emitStatement(const Statement& statement)
{
    code.line = statement.line;

    switch (statement.kind) {
        case StatementKind::Declare:  return emitDeclare(statement);
        case StatementKind::Assign:   return emitAssign(statement);
        case StatementKind::Print:    return emitPrint(statement);
        case StatementKind::If:       return emitIf(statement);
        case StatementKind::For:      return emitFor(statement);
        case StatementKind::While:    return emitWhile(statement);
        case StatementKind::Break:    return emitBreak(statement);
        case StatementKind::Continue: return emitContinue(statement);
        case StatementKind::Return:   return emitReturn(statement);

        case StatementKind::Call: {
            const Emitted<ValueType> calledType = expressions.emitExpression(*statement.value);

            if (! calledType) {
                return std::unexpected(calledType.error());
            }

            code.emit(ScriptOpcode::Pop);

            return {};
        }
    }

    return {};
}

EmitStatus StatementEmitter::emitDeclare(const Statement& statement)
{
    ValueType type = statement.declaredType;

    int defaultValue = 0;

    if (symbols.findScopeLocal(statement.name) != nullptr) {
        return fail(diagnostics, "'" + statement.name + "' is already declared", statement);
    }

    if (statement.value == nullptr) {
        if (type == ValueType::Node) {
            defaultValue = -1;
        }

        code.emit(ScriptOpcode::PushInt, defaultValue);
    }
    else {
        const EmitStatus declaredValue = emitDeclaredValue(statement, type);

        if (! declaredValue) {
            return declaredValue;
        }
    }

    code.emit(ScriptOpcode::StoreLocal, symbols.declareLocal(statement.name, type));

    return {};
}

EmitStatus StatementEmitter::emitAssign(const Statement& statement)
{
    const Expression& target = *statement.target;

    if (target.kind == ExpressionKind::Field) {
        return emitAssignField(statement);
    }

    const LocalBinding* const binding  = symbols.find(target.name);
    const char*         const reserved = ExpressionEmitter::reservedMessage(target.name, NameUse::Assignment);

    if (binding == nullptr && reserved != nullptr) {
        return fail(diagnostics, reserved, target);
    }

    if (binding == nullptr) {
        return fail(diagnostics, "'" + target.name + "' is not declared; declare it with 'int " + target.name + " = ...;'", target);
    }

    const StorageOpcodes* const opcodes = std::ranges::find(storageOpcodeTable, binding->storage, &StorageOpcodes::storage);

    const int slot = binding->slot;

    const ValueType type = binding->type;

    if (statement.op != TokenKind::Assign) {
        if (ScriptTypes::commonType(type, type) == ValueType::Void) {
            return fail(diagnostics, "only a number can be added to or taken from", target);
        }

        code.emit(opcodes->load, slot);
    }

    const Emitted<ValueType> emittedType = expressions.emitExpression(*statement.value);

    if (! emittedType) {
        return std::unexpected(emittedType.error());
    }

    ValueType valueType = *emittedType;

    if (statement.op != TokenKind::Assign) {
        valueType = ScriptTypes::commonType(type, valueType);

        if (valueType == ValueType::Void) {
            return fail(diagnostics, "only a number can be added to or taken from", *statement.value);
        }
    }

    if (statement.op == TokenKind::PlusAssign) {
        code.emit(ScriptOpcode::Add, ScriptTypes::numberKind(valueType));
    }

    if (statement.op == TokenKind::MinusAssign) {
        code.emit(ScriptOpcode::Subtract, ScriptTypes::numberKind(valueType));
    }

    if (!expressions.emitConversion(valueType, type)) {
        return fail(diagnostics, "'" + target.name + "' holds " + ScriptTypes::typeName(type) + ", but this is " + ScriptTypes::typeName(valueType), *statement.value);
    }

    code.emit(opcodes->store, slot);

    return {};
}

EmitStatus StatementEmitter::emitAssignField(const Statement& statement)
{
    const Expression& target = *statement.target;

    const Emitted<const FieldEntry*> fieldEntry = expressions.nodeField(target);

    if (! fieldEntry) {
        return std::unexpected(fieldEntry.error());
    }

    const FieldEntry& field = **fieldEntry;

    if (field.access == FieldAccess::ReadOnly) {
        return fail(diagnostics, "'" + target.name + "' can only be read; a played note's values are passed to playNote", target);
    }

    const Emitted<ValueType> objectType = expressions.emitExpression(*target.left);

    if (! objectType) {
        return std::unexpected(objectType.error());
    }

    if (*objectType != ValueType::Node) {
        return fail(diagnostics, "only a Node has properties", *target.left);
    }

    const ScopeMark outer = symbols.openScope();

    const int nodeSlot = symbols.allocateSlot();

    code.emit(ScriptOpcode::StoreLocal, nodeSlot);
    code.emit(ScriptOpcode::PushLocal, nodeSlot);

    if (statement.op != TokenKind::Assign) {
        code.emit(ScriptOpcode::PushLocal, nodeSlot);
        code.emit(ScriptOpcode::PushNodeField, field.field);
    }

    symbols.restore(outer);

    const Emitted<ValueType> emittedType = expressions.emitExpression(*statement.value);

    if (! emittedType) {
        return std::unexpected(emittedType.error());
    }

    ValueType valueType = *emittedType;

    if (statement.op != TokenKind::Assign) {
        valueType = ScriptTypes::commonType(field.type, valueType);
    }

    if (statement.op == TokenKind::PlusAssign) {
        code.emit(ScriptOpcode::Add, ScriptTypes::numberKind(valueType));
    }

    if (statement.op == TokenKind::MinusAssign) {
        code.emit(ScriptOpcode::Subtract, ScriptTypes::numberKind(valueType));
    }

    if (!expressions.emitConversion(valueType, field.type)) {
        return fail(diagnostics, "'" + target.name + "' holds " + ScriptTypes::typeName(field.type), *statement.value);
    }

    code.emit(ScriptOpcode::StoreNodeField, field.field);

    return {};
}

EmitStatus StatementEmitter::emitIf(const Statement& statement)
{
    const Emitted<ValueType> conditionType = expressions.emitExpression(*statement.value);

    if (! conditionType) {
        return std::unexpected(conditionType.error());
    }

    if (ScriptTypes::commonType(*conditionType, *conditionType) == ValueType::Void) {
        return fail(diagnostics, "a condition must be a bool or a number; compare a Node with '==' or '!='", *statement.value);
    }

    const int falseJump = code.emit(ScriptOpcode::JumpIfFalse);

    emitBlock(statement.body);

    if (!statement.hasElse) {
        code.patch(falseJump, code.here());

        return {};
    }

    const int endJump = code.emit(ScriptOpcode::Jump);

    code.patch(falseJump, code.here());

    emitBlock(statement.elseBody);

    code.patch(endJump, code.here());

    return {};
}

EmitStatus StatementEmitter::emitFor(const Statement& statement)
{
    const EmitStatus target = emitForTarget(statement);

    if (! target) {
        return target;
    }

    const ScopeMark outer = symbols.openScope();

    const int parentSlot = symbols.allocateSlot();
    const int indexSlot  = symbols.allocateSlot();

    code.emit(ScriptOpcode::StoreLocal, parentSlot);
    code.emit(ScriptOpcode::PushInt, 0);
    code.emit(ScriptOpcode::StoreLocal, indexSlot);

    const int loopTop = code.here();

    code.emit(ScriptOpcode::PushLocal, indexSlot);
    code.emit(ScriptOpcode::PushLocal, parentSlot);
    code.emit(ScriptOpcode::PushNodeField, ScriptField::ChildCount);
    code.emit(ScriptOpcode::Less);

    const int exitJump = code.emit(ScriptOpcode::JumpIfFalse);

    code.emit(ScriptOpcode::PushLocal, parentSlot);
    code.emit(ScriptOpcode::PushLocal, indexSlot);
    code.emit(ScriptOpcode::ChildAt);
    code.emit(ScriptOpcode::StoreLocal, symbols.declareLocal(statement.name, ValueType::Node));

    loopStack.push_back({});

    emitBlock(statement.body);

    LoopFrame frame = std::move(loopStack.back());

    loopStack.pop_back();

    const int continueTarget = code.here();

    code.emit(ScriptOpcode::PushLocal, indexSlot);
    code.emit(ScriptOpcode::PushInt, 1);
    code.emit(ScriptOpcode::Add);
    code.emit(ScriptOpcode::StoreLocal, indexSlot);
    code.emit(ScriptOpcode::Jump, loopTop);

    const int exitTarget = code.here();

    code.patch(exitJump, exitTarget);

    symbols.restore(outer);

    code.patchLoopFrame(frame, continueTarget, exitTarget);

    return {};
}

EmitStatus StatementEmitter::emitWhile(const Statement& statement)
{
    const int loopTop = code.here();

    const Emitted<ValueType> conditionType = expressions.emitExpression(*statement.value);

    if (! conditionType) {
        return std::unexpected(conditionType.error());
    }

    if (ScriptTypes::commonType(*conditionType, *conditionType) == ValueType::Void) {
        return fail(diagnostics, "a condition must be a bool or a number; compare a Node with '==' or '!='", *statement.value);
    }

    const int exitJump = code.emit(ScriptOpcode::JumpIfFalse);

    loopStack.push_back({});

    emitBlock(statement.body);

    LoopFrame frame = std::move(loopStack.back());

    loopStack.pop_back();

    code.emit(ScriptOpcode::Jump, loopTop);

    const int exitTarget = code.here();

    code.patch(exitJump, exitTarget);

    code.patchLoopFrame(frame, loopTop, exitTarget);

    return {};
}

EmitStatus StatementEmitter::emitBreak(const Statement& statement)
{
    if (loopStack.empty()) {
        return fail(diagnostics, "'break' is only valid inside a loop", statement);
    }

    loopStack.back().breakJumps.push_back(code.emit(ScriptOpcode::Jump));

    return {};
}

EmitStatus StatementEmitter::emitContinue(const Statement& statement)
{
    if (loopStack.empty()) {
        return fail(diagnostics, "'continue' is only valid inside a loop", statement);
    }

    loopStack.back().continueJumps.push_back(code.emit(ScriptOpcode::Jump));

    return {};
}

EmitStatus StatementEmitter::emitReturn(const Statement& statement)
{
    const FunctionSignature& signature = *symbols.function.signature;

    const ValueType returnType = signature.returnType;

    if (statement.value == nullptr) {
        if (returnType != ValueType::Void) {
            return fail(diagnostics, "'" + signature.name + "' must return " + ScriptTypes::typeName(returnType), statement);
        }

        code.emit(ScriptOpcode::PushInt, 0);
        code.emit(ScriptOpcode::Return);

        return {};
    }

    if (returnType == ValueType::Void) {
        return fail(diagnostics, "'" + signature.name + "' gives no value; use 'return;'", *statement.value);
    }

    const Emitted<ValueType> returnedType = expressions.emitExpression(*statement.value);

    if (! returnedType) {
        return std::unexpected(returnedType.error());
    }

    if (!expressions.emitConversion(*returnedType, returnType)) {
        return fail(diagnostics, "'" + signature.name + "' must return " + ScriptTypes::typeName(returnType), *statement.value);
    }

    code.emit(ScriptOpcode::Return);

    return {};
}

EmitStatus StatementEmitter::emitPrint(const Statement& statement)
{
    for (const ExpressionPtr& argument : statement.value->arguments) {
        const EmitStatus printed = emitPrintArgument(*argument);

        if (! printed) {
            return printed;
        }
    }

    code.emit(ScriptOpcode::PrintFlush);

    return {};
}

EmitStatus StatementEmitter::emitPrintArgument(const Expression& argument)
{
    if (argument.kind == ExpressionKind::Text) {
        const auto literal = std::ranges::find(stringLiterals, argument.name);

        const int literalIndex = static_cast<int>(std::distance(stringLiterals.begin(), literal));

        if (literal == stringLiterals.end()) {
            stringLiterals.push_back(argument.name);
        }

        code.emit(ScriptOpcode::PrintString, literalIndex);

        return {};
    }

    const Emitted<ValueType> printedType = expressions.emitExpression(argument);

    if (! printedType) {
        return std::unexpected(printedType.error());
    }

    switch (*printedType) {
        case ValueType::Int:    code.emit(ScriptOpcode::PrintInt);  return {};
        case ValueType::Float:
        case ValueType::Double: code.emit(ScriptOpcode::PrintReal); return {};
        case ValueType::Bool:   code.emit(ScriptOpcode::PrintBool); return {};
        case ValueType::Node:   code.emit(ScriptOpcode::PrintNode); return {};
        default:                break;
    }

    return fail(diagnostics, "this gives no value to print", argument);
}

EmitStatus StatementEmitter::emitForTarget(const Statement& statement)
{
    if (statement.target == nullptr) {
        code.emit(ScriptOpcode::PushContext, ScriptContextValue::Current);
    }
    else {
        const Emitted<ValueType> targetType = expressions.emitExpression(*statement.target);

        if (! targetType) {
            return std::unexpected(targetType.error());
        }

        if (*targetType != ValueType::Node) {
            return fail(diagnostics, "only a Node has children", *statement.target);
        }
    }

    return {};
}

EmitStatus StatementEmitter::emitDeclaredValue(const Statement& statement, ValueType& type)
{
    const Emitted<ValueType> valueType = expressions.emitExpression(*statement.value);

    if (! valueType) {
        return std::unexpected(valueType.error());
    }

    if (*valueType == ValueType::Void) {
        return fail(diagnostics, "this gives no value to store in '" + statement.name + "'", *statement.value);
    }

    if (type == ValueType::Inferred) {
        type = *valueType;
    }

    if (! expressions.emitConversion(*valueType, type)) {
        return fail(diagnostics, "'" + statement.name + "' holds " + ScriptTypes::typeName(type) + ", but this is " + ScriptTypes::typeName(*valueType), *statement.value);
    }

    return {};
}
