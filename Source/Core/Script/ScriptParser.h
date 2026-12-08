#pragma once

#include <cstddef>
#include <expected>
#include <span>
#include <string>
#include <vector>

#include "ScriptLexer.h"
#include "ScriptSyntaxTree.h"


/*
    The compiler's second phase: it checks that the tokens follow the language's grammar and builds
    the syntax tree they describe - the imports, the global variables, the class with its variables
    and functions, and inside each function its statements and expressions, with operators read in
    their order of precedence. When the grammar breaks it records an error, skips to the end of the
    broken statement or member and carries on, so one compile can list several errors. Whether names
    exist and types agree is left to the emitter.

    Each compile makes one and discards it.
*/

struct ParseFailure
{
    bool unclosedBlock = false;
};

template <typename Value>
using Parsed = std::expected<Value, ParseFailure>;

using ParseStatus = Parsed<void>;

class Parser
{
public:

    Parser(std::span<const Token> tokenList, std::vector<ScriptDiagnostic>& diagnosticList)
        : tokens     (tokenList),
          diagnostics(diagnosticList) {}

    ClassDeclaration run();

private:

    [[nodiscard]] ParseStatus parseImports    (ClassDeclaration& declaration);
    [[nodiscard]] ParseStatus parseGlobal     (ClassDeclaration& declaration);
    [[nodiscard]] ParseStatus parseClassHeader(ClassDeclaration& declaration);
    [[nodiscard]] ParseStatus parseClassMember(ClassDeclaration& declaration);
    [[nodiscard]] ParseStatus parseFunction   (ClassDeclaration& declaration, ValueType returnType, const Token& nameToken);
    [[nodiscard]] ParseStatus parseParameters (FunctionDeclaration& function);
    [[nodiscard]] ParseStatus parseParameter  (FunctionDeclaration& function);
    [[nodiscard]] ParseStatus parseArguments  (ExpressionPtr expression);
    [[nodiscard]] ParseStatus endStatement    ();

    void parseGlobals  (ClassDeclaration& declaration);
    void parseClassBody(ClassDeclaration& declaration);

    void skipTerminators();
    void recover        ();

    [[nodiscard]] std::unexpected<ParseFailure> fail(const std::string& message);

    [[nodiscard]] const Token& current() const;

    [[nodiscard]] Parsed<const Token*> expect(TokenKind kind, const char* description);

    bool match(TokenKind kind);

    [[nodiscard]] Parsed<ValueType> parseType();

    [[nodiscard]] Parsed<MemberDeclaration> parseVariable(ValueType type, const Token& nameToken);

    [[nodiscard]] Parsed<std::vector<StatementPtr>> parseBlock();

    [[nodiscard]] Parsed<StatementPtr> parseStatement   ();
    [[nodiscard]] Parsed<StatementPtr> parseDeclaration ();
    [[nodiscard]] Parsed<StatementPtr> parseAssignOrCall();
    [[nodiscard]] Parsed<StatementPtr> parseSimple      (StatementKind kind);
    [[nodiscard]] Parsed<StatementPtr> parseReturn      ();

    [[nodiscard]] Parsed<StatementPtr> parseIf   ();
    [[nodiscard]] Parsed<StatementPtr> parseFor  ();
    [[nodiscard]] Parsed<StatementPtr> parseWhile();

    StatementPtr makeStatement(StatementKind kind, const Token& token);

    [[nodiscard]] Parsed<ExpressionPtr> parseExpression       ();
    [[nodiscard]] Parsed<ExpressionPtr> parseBinary           (int minimumPrecedence);
    [[nodiscard]] Parsed<ExpressionPtr> parseUnary            ();
    [[nodiscard]] Parsed<ExpressionPtr> parsePostfix          ();
    [[nodiscard]] Parsed<ExpressionPtr> parsePrimary          ();
    [[nodiscard]] Parsed<ExpressionPtr> parseIdentifier       (const Token& token);
    [[nodiscard]] Parsed<ExpressionPtr> parseGroupedExpression();
    [[nodiscard]] Parsed<ExpressionPtr> parseCall             (const Token& token, const Token* nameToken, const std::string& scope);

    ExpressionPtr makeExpression(ExpressionKind kind, const Token& token);

    static int precedenceOf(TokenKind kind);
    Parsed<StatementPtr> parseCallStatement(ExpressionPtr& target, StatementPtr& statement);

    std::span<const Token> tokens;

    std::vector<ScriptDiagnostic>& diagnostics;

    SyntaxArena* arena = nullptr;

    std::size_t position = 0;
};
