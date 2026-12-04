#include "ScriptTypes.h"

ValueType ScriptTypes::commonType(ValueType left, ValueType right)
{
    const bool leftIsNumber  = left == ValueType::Int || left == ValueType::Float || left == ValueType::Double || left == ValueType::Bool;
    const bool rightIsNumber = right == ValueType::Int || right == ValueType::Float || right == ValueType::Double || right == ValueType::Bool;

    if (!leftIsNumber || !rightIsNumber) {
        return ValueType::Void;
    }

    if (left == ValueType::Double || right == ValueType::Double) {
        return ValueType::Double;
    }

    if (left == ValueType::Float || right == ValueType::Float) {
        return ValueType::Float;
    }

    return ValueType::Int;
}

ScriptNumber ScriptTypes::numberKind(ValueType type)
{
    switch (type) {
        case ValueType::Float:  return ScriptNumber::Float;
        case ValueType::Double: return ScriptNumber::Double;
        case ValueType::Bool:   return ScriptNumber::Bool;
        default:                return ScriptNumber::Int;
    }
}

const char* ScriptTypes::typeName(ValueType type)
{
    switch (type) {
        case ValueType::Int:    return "an int";
        case ValueType::Float:  return "a float";
        case ValueType::Double: return "a double";
        case ValueType::Bool:   return "a bool";
        case ValueType::Node:   return "a Node";
        default:                return "no value";
    }
}
