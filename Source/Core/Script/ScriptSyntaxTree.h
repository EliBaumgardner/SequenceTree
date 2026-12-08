#pragma once

#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "ScriptLexer.h"

/*
    The tree a script is parsed into, which the parser builds and the emitter reads. A script is one
    class holding its imports, its global and class variables and its functions; functions hold
    statements and statements hold expressions, each remembering where in the text it came from so
    the emitter can point at errors the grammar could not see. A variable is a number, a boolean or
    a node, or takes the type of the value it is given. Quoted text is a value only print takes,
    and a call to print is a statement of its own.

    Every element of a tree is stored in one block that the class owns, so the whole tree is freed
    in one step. It is a header of its own so the emitter does not need the parser.
*/

enum class ValueType
{
    Int,
    Float,
    Double,
    Bool,
    Node,
    Void,
    Inferred
};

enum class ExpressionKind
{
    Literal,
    Decimal,
    Text,
    Boolean,
    None,
    Name,
    Field,
    Call,
    Unary,
    Binary
};

struct Expression;
using ExpressionPtr = Expression*;

struct Expression
{
    ExpressionKind kind = ExpressionKind::Literal;

    int    value        = 0;
    double decimalValue = 0.0;

    std::string name;
    std::string scope;

    TokenKind op = TokenKind::Null;

    ExpressionPtr left  = nullptr;
    ExpressionPtr right = nullptr;

    std::vector<ExpressionPtr> arguments;

    int line   = 1;
    int column = 1;
    int length = 1;
};

enum class StatementKind
{
    Declare,
    Assign,
    Call,
    Print,
    If,
    For,
    While,
    Break,
    Continue,
    Return
};

struct Statement;
using StatementPtr = Statement*;

struct Statement
{
    StatementKind kind = StatementKind::Return;

    ValueType   declaredType = ValueType::Inferred;
    std::string name;
    TokenKind   op = TokenKind::Assign;

    ExpressionPtr target = nullptr;
    ExpressionPtr value  = nullptr;

    std::vector<StatementPtr> body;
    std::vector<StatementPtr> elseBody;

    bool hasElse = false;

    int line   = 1;
    int column = 1;
    int length = 1;
};

struct Parameter
{
    ValueType   type = ValueType::Int;
    std::string name;

    int line   = 1;
    int column = 1;
    int length = 1;
};

struct FunctionDeclaration
{
    ValueType   returnType = ValueType::Void;
    std::string name;

    std::vector<Parameter>    parameters;
    std::vector<StatementPtr> body;

    int line   = 1;
    int column = 1;
    int length = 1;
};

struct MemberDeclaration
{
    ValueType   type = ValueType::Int;
    std::string name;

    ExpressionPtr value = nullptr;

    int line   = 1;
    int column = 1;
    int length = 1;
};

struct SyntaxArena
{
    std::deque<Expression> expressions;
    std::deque<Statement>  statements;
};

struct ClassDeclaration
{
    SyntaxArena arena;

    std::string name;

    std::vector<std::string> imports;

    std::vector<MemberDeclaration>   globals;
    std::vector<MemberDeclaration>   members;
    std::vector<FunctionDeclaration> functions;
};
