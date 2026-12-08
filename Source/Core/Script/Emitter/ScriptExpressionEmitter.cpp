#include "ScriptExpressionEmitter.h"

#include "ScriptTypes.h"

#include <algorithm>
#include <cstddef>

std::unexpected<EmitFailure> fail(std::vector<ScriptDiagnostic>& diagnostics, const std::string& message, const Expression& expression)
{
    diagnostics.push_back({ message, expression.line, expression.column, expression.length });

    return std::unexpected(EmitFailure{});
}

std::unexpected<EmitFailure> fail(std::vector<ScriptDiagnostic>& diagnostics, const std::string& message, const Statement& statement)
{
    diagnostics.push_back({ message, statement.line, statement.column, statement.length });

    return std::unexpected(EmitFailure{});
}

Emitted<ValueType> ExpressionEmitter::emitExpression(const Expression& expression)
{
    switch (expression.kind) {
        case ExpressionKind::Literal: {
            code.emit(ScriptOpcode::PushInt, expression.value);
            return ValueType::Int;
        }

        case ExpressionKind::Decimal: {
            code.emit(ScriptOpcode::PushReal, constants.size());
            constants.push_back(expression.decimalValue);
            return ValueType::Double;
        }

        case ExpressionKind::Boolean: {
            code.emit(ScriptOpcode::PushInt, expression.value);
            return ValueType::Bool;
        }

        case ExpressionKind::None: {
            code.emit(ScriptOpcode::PushInt, -1);
            return ValueType::Node;
        }

        case ExpressionKind::Text:
            return fail(diagnostics, "quoted text can only be printed, as in print(\"" + expression.name + "\")", expression);

        case ExpressionKind::Name:   return emitName(expression);
        case ExpressionKind::Field:  return emitField(expression);
        case ExpressionKind::Call:   return emitCall(expression);
        case ExpressionKind::Unary:  return emitUnary(expression);
        case ExpressionKind::Binary: return emitBinary(expression);
    }

    return fail(diagnostics, "expected a value", expression);
}

const FieldEntry nodeFieldTable[] = {
    { "id",           ScriptField::Id,           ValueType::Int,  FieldAccess::ReadOnly },
    { "pitch",        ScriptField::Pitch,        ValueType::Int,  FieldAccess::ReadOnly },
    { "velocity",     ScriptField::Velocity,     ValueType::Int,  FieldAccess::ReadOnly },
    { "duration",     ScriptField::Duration,     ValueType::Int,  FieldAccess::ReadOnly },
    { "count",        ScriptField::Count,        ValueType::Int,  FieldAccess::Writable },
    { "switchCount",  ScriptField::SwitchCount,  ValueType::Int,  FieldAccess::Writable },
    { "triggerCount", ScriptField::TriggerCount, ValueType::Int,  FieldAccess::Writable },
    { "subLoopCount", ScriptField::SubLoopCount, ValueType::Int,  FieldAccess::Writable },
    { "limit",        ScriptField::CountLimit,   ValueType::Int,  FieldAccess::ReadOnly },
    { "countLimit",   ScriptField::CountLimit,   ValueType::Int,  FieldAccess::ReadOnly },
    { "triggerLimit", ScriptField::TriggerLimit, ValueType::Int,  FieldAccess::ReadOnly },
    { "switchLimit",  ScriptField::SwitchLimit,  ValueType::Int,  FieldAccess::ReadOnly },
    { "subLoopLimit", ScriptField::SubLoopLimit, ValueType::Int,  FieldAccess::ReadOnly },
    { "repeat",       ScriptField::Repeat,       ValueType::Int,  FieldAccess::ReadOnly },
    { "probability",  ScriptField::Probability,  ValueType::Int,  FieldAccess::ReadOnly },
    { "childCount",   ScriptField::ChildCount,   ValueType::Int,  FieldAccess::ReadOnly },
    { "lastChild",    ScriptField::LastChild,    ValueType::Node, FieldAccess::ReadOnly },
    { "parent",       ScriptField::Parent,       ValueType::Node, FieldAccess::ReadOnly },
    { "eligible",     ScriptField::Eligible,     ValueType::Bool, FieldAccess::ReadOnly },
    { "traversalId",  ScriptField::TraversalId,  ValueType::Int,  FieldAccess::ReadOnly }
};

Emitted<const FieldEntry*> ExpressionEmitter::nodeField(const Expression& expression)
{
    const char* const reserved = reservedMessage(expression.name, NameUse::Property);

    for (const FieldEntry& entry : nodeFieldTable) {
        if (expression.name == entry.name) {
            return &entry;
        }
    }

    if (reserved != nullptr) {
        return fail(diagnostics, reserved, expression);
    }

    return fail(diagnostics, "a Node has no property '" + expression.name + "'", expression);
}

bool ExpressionEmitter::emitConversion(ValueType from, ValueType to)
{
    if (from == to) {
        return true;
    }

    if (ScriptTypes::commonType(from, to) == ValueType::Void) {
        return false;
    }

    if (to != ValueType::Double) {
        code.emit(ScriptOpcode::Convert, ScriptTypes::numberKind(to));
    }

    return true;
}

const ReservedUse reservedUseTable[] = {
    { NameUse::Member,     "current",   "'current' is the node the walk is on and cannot be a member" },
    { NameUse::Assignment, "current",   "'current' is where the walk is; move it by returning a node from advance" },
    { NameUse::Member,     "traversal", "'traversal' is the running traversal and cannot be a member" },
    { NameUse::Value,      "traversal", "'traversal' needs a property, such as 'traversal.random'" },
    { NameUse::Value,      "children",  "'children' can only be walked, as in 'for child in children { }'" },
    { NameUse::Property,   "children",  "'children' can only be walked, as in 'for child in node.children { }'" }
};

const char* ExpressionEmitter::reservedMessage(const std::string& name, NameUse use)
{
    for (const ReservedUse& entry : reservedUseTable) {
        if (name == entry.name && use == entry.use) {
            return entry.message;
        }
    }

    return nullptr;
}

Emitted<ValueType> ExpressionEmitter::emitName(const Expression& expression)
{
    const LocalBinding* const binding  = symbols.find(expression.name);
    const char*         const reserved = reservedMessage(expression.name, NameUse::Value);

    if (binding != nullptr) {
        const StorageOpcodes* const opcodes = std::ranges::find(storageOpcodeTable, binding->storage, &StorageOpcodes::storage);

        code.emit(opcodes->load, binding->slot);

        return binding->type;
    }

    if (expression.name == "current") {
        code.emit(ScriptOpcode::PushContext, ScriptContextValue::Current);

        return ValueType::Node;
    }

    if (reserved != nullptr) {
        return fail(diagnostics, reserved, expression);
    }

    return fail(diagnostics, "'" + expression.name + "' is not declared", expression);
}

const ContextEntry traversalContextTable[] = {
    { "id",       ScriptContextValue::TraversalId },
    { "random",   ScriptContextValue::TraversalRandom },
    { "instance", ScriptContextValue::TraversalInstance }
};

Emitted<ValueType> ExpressionEmitter::emitField(const Expression& expression)
{
    const Expression& object = *expression.left;

    const bool namesTraversal = object.kind == ExpressionKind::Name && object.name == "traversal" && symbols.find(object.name) == nullptr;

    if (namesTraversal) {
        for (const ContextEntry& entry : traversalContextTable) {
            if (expression.name == entry.name) {
                code.emit(ScriptOpcode::PushContext, entry.value);

                return ValueType::Int;
            }
        }

        return fail(diagnostics, "the traversal has no property '" + expression.name + "'", expression);
    }

    const Emitted<const FieldEntry*> field = nodeField(expression);

    if (! field) {
        return std::unexpected(field.error());
    }

    const Emitted<ValueType> objectType = emitExpression(object);

    if (! objectType) {
        return std::unexpected(objectType.error());
    }

    if (*objectType != ValueType::Node) {
        return fail(diagnostics, "only a Node has properties", object);
    }

    code.emit(ScriptOpcode::PushNodeField, (*field)->field);

    return (*field)->type;
}

const BuiltinEntry builtinTable[] = {
    { "",     "advance",  { ValueType::Int },                                                  ValueType::Node,   ScriptOpcode::Advance,    InsideAdvance::Refused },
    { "",     "playNote", { ValueType::Node, ValueType::Int, ValueType::Int, ValueType::Int }, ValueType::Void,   ScriptOpcode::PlayNote,   InsideAdvance::Refused },
    { "core", "random",   { ValueType::Double, ValueType::Double },                            ValueType::Double, ScriptOpcode::CoreRandom, InsideAdvance::Allowed }
};

Emitted<ValueType> ExpressionEmitter::emitCall(const Expression& expression)
{
    const FunctionSignature* const signature = symbols.findFunction(expression.name);
    const FunctionSignature* const emitting  = symbols.function.signature;

    const BuiltinEntry* const builtin = std::ranges::find_if(builtinTable, [&expression] (const BuiltinEntry& entry) {
        return expression.scope == entry.scope && expression.name == entry.name;
    });

    const bool isBuiltin       = builtin != std::ranges::end(builtinTable);
    const bool isScoped        = !expression.scope.empty();
    const bool isImported      = std::find(imports.begin(), imports.end(), expression.scope) != imports.end();
    const bool emittingAdvance = emitting != nullptr && emitting->name == "advance";

    const int argumentCount = static_cast<int>(expression.arguments.size());

    std::vector<ValueType> parameterTypes;

    ValueType returnType = ValueType::Void;

    if (isScoped && !isImported) {
        return fail(diagnostics, "add 'import " + expression.scope + ";' at the top of the script to use '" + expression.scope + "::" + expression.name + "'", expression);
    }

    if (isBuiltin) {
        parameterTypes = builtin->parameterTypes;
        returnType     = builtin->returnType;
    }
    else if (isScoped) {
        return fail(diagnostics, "'" + expression.scope + "' has no function '" + expression.name + "'", expression);
    }
    else if (signature != nullptr) {
        parameterTypes = signature->parameterTypes;
        returnType     = signature->returnType;
    }
    else {
        return fail(diagnostics, "'" + expression.name + "' is not a function", expression);
    }

    if (isBuiltin && builtin->insideAdvance == InsideAdvance::Refused && emittingAdvance) {
        return fail(diagnostics, "advance only chooses where the walk goes; call '" + expression.name + "' from main", expression);
    }

    if (expression.arguments.size() != parameterTypes.size()) {
        return fail(diagnostics, "'" + expression.name + "' takes " + std::to_string(parameterTypes.size()) + " values", expression);
    }

    const EmitStatus arguments = emitArguments(parameterTypes, expression);

    if (! arguments) {
        return std::unexpected(arguments.error());
    }

    if (isBuiltin) {
        code.emit(builtin->opcode, 0, argumentCount);
    }
    else {
        code.emit(ScriptOpcode::Call, signature->index, argumentCount);
    }

    return returnType;
}

Emitted<ValueType> ExpressionEmitter::emitUnary(const Expression& expression)
{
    const Emitted<ValueType> operandType = emitExpression(*expression.left);

    if (! operandType) {
        return operandType;
    }

    const ValueType numberType = ScriptTypes::commonType(*operandType, *operandType);

    if (numberType == ValueType::Void) {
        return fail(diagnostics, "this needs a number", *expression.left);
    }

    if (expression.op == TokenKind::Minus) {
        code.emit(ScriptOpcode::Negate, ScriptTypes::numberKind(numberType));

        return numberType;
    }

    code.emit(ScriptOpcode::LogicalNot, ScriptTypes::numberKind(numberType));

    return ValueType::Bool;
}

Emitted<ValueType> ExpressionEmitter::emitBinary(const Expression& expression)
{
    const bool isLogical         = expression.op == TokenKind::And || expression.op == TokenKind::Or;
    const bool comparesIdentity  = expression.op == TokenKind::EqualEqual || expression.op == TokenKind::NotEqual;

    const bool producesNumber    = expression.op == TokenKind::Plus || expression.op == TokenKind::Minus
                                || expression.op == TokenKind::Star || expression.op == TokenKind::Slash
                                || expression.op == TokenKind::Percent;

    if (isLogical) {
        return emitLogical(expression);
    }

    const Emitted<ValueType> leftType = emitExpression(*expression.left);

    if (! leftType) {
        return leftType;
    }

    const Emitted<ValueType> rightType = emitExpression(*expression.right);

    if (! rightType) {
        return rightType;
    }

    const ValueType numberType = ScriptTypes::commonType(*leftType, *rightType);

    const bool comparesNodes = comparesIdentity && *leftType == ValueType::Node && *rightType == ValueType::Node;

    if (comparesIdentity && !comparesNodes && numberType == ValueType::Void) {
        return fail(diagnostics, "'==' and '!=' compare two numbers or two Nodes", expression);
    }

    if (!comparesIdentity && numberType == ValueType::Void) {
        return fail(diagnostics, "this operator works on numbers; read a number from a Node, such as 'node.count'", expression);
    }

    if (expression.op == TokenKind::Percent && numberType != ValueType::Int) {
        return fail(diagnostics, "'%' works on ints; store the value in an int first", expression);
    }

    const Emitted<ScriptOpcode> opcode = binaryOpcode(expression);

    if (! opcode) {
        return std::unexpected(opcode.error());
    }

    code.emit(*opcode, ScriptTypes::numberKind(numberType));

    if (producesNumber) {
        return numberType;
    }

    return ValueType::Bool;
}

Emitted<ValueType> ExpressionEmitter::emitLogical(const Expression& expression)
{
    const bool isAnd = expression.op == TokenKind::And;

    ScriptOpcode jumpOpcode = ScriptOpcode::JumpIfTrue;

    int shortCircuitValue = 1;

    const Emitted<ValueType> leftType = emitExpression(*expression.left);

    if (isAnd) {
        jumpOpcode        = ScriptOpcode::JumpIfFalse;
        shortCircuitValue = 0;
    }

    if (! leftType) {
        return leftType;
    }

    if (ScriptTypes::commonType(*leftType, *leftType) == ValueType::Void) {
        return fail(diagnostics, "this operator works on numbers; read a number from a Node, such as 'node.count'", expression);
    }

    const int shortCircuitJump = code.emit(jumpOpcode);

    const Emitted<ValueType> rightType = emitExpression(*expression.right);

    if (! rightType) {
        return rightType;
    }

    if (! emitConversion(*rightType, ValueType::Bool)) {
        return fail(diagnostics, "this operator works on numbers; read a number from a Node, such as 'node.count'", expression);
    }

    const int endJump = code.emit(ScriptOpcode::Jump);

    code.patch(shortCircuitJump, code.here());

    --code.stack.depth;

    code.emit(ScriptOpcode::PushInt, shortCircuitValue);

    code.patch(endJump, code.here());

    return ValueType::Bool;
}

Emitted<ScriptOpcode> ExpressionEmitter::binaryOpcode(const Expression& expression)
{
    switch (expression.op) {
        case TokenKind::Plus:           return ScriptOpcode::Add;
        case TokenKind::Minus:          return ScriptOpcode::Subtract;
        case TokenKind::Star:           return ScriptOpcode::Multiply;
        case TokenKind::Slash:          return ScriptOpcode::Divide;
        case TokenKind::Percent:        return ScriptOpcode::Modulo;
        case TokenKind::EqualEqual:     return ScriptOpcode::Equal;
        case TokenKind::NotEqual:       return ScriptOpcode::NotEqual;
        case TokenKind::Less:           return ScriptOpcode::Less;
        case TokenKind::LessOrEqual:    return ScriptOpcode::LessOrEqual;
        case TokenKind::Greater:        return ScriptOpcode::Greater;
        case TokenKind::GreaterOrEqual: return ScriptOpcode::GreaterOrEqual;
        default:                        break;
    }

    return fail(diagnostics, "this operator cannot be used between two values", expression);
}

EmitStatus ExpressionEmitter::emitArguments(const std::vector<ValueType>& parameterTypes, const Expression& expression)
{
    for (std::size_t index = 0; index < parameterTypes.size(); ++index) {
        const Expression& argument = *expression.arguments[index];

        const Emitted<ValueType> argumentType = emitExpression(argument);

        if (! argumentType) {
            return std::unexpected(argumentType.error());
        }

        if (! emitConversion(*argumentType, parameterTypes[index])) {
            return fail(diagnostics, "this should be " + std::string(ScriptTypes::typeName(parameterTypes[index])), argument);
        }
    }

    return {};
}
