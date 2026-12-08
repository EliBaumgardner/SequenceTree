#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "ScriptCompiler.h"

/*
    The compiler's first phase: it splits a script's text into tokens, the words, numbers and
    symbols the grammar is read from, each remembering where in the text it came from so an error
    can point at it. Whitespace and comments are dropped. Text in double quotes, which only print
    takes, becomes one token holding the text with its escapes (\n, \t, \" and \\) worked out. A
    character the language does not use stops the compile, and a number too large or text with no
    closing quote is reported as an error.

    Each compile makes one and discards it; the parser reads its tokens.
*/

enum class TokenKind
{
    Null,
    Invalid,
    End,
    Terminator,
    Identifier,
    Number,
    Decimal,
    StringLiteral,

    KeywordLet,
    KeywordIf,
    KeywordElse,
    KeywordFor,
    KeywordIn,
    KeywordWhile,
    KeywordBreak,
    KeywordContinue,
    KeywordReturn,
    KeywordClass,
    KeywordPublic,
    KeywordVoid,
    KeywordInt,
    KeywordFloat,
    KeywordDouble,
    KeywordBool,
    KeywordNode,
    KeywordNone,
    KeywordTrue,
    KeywordFalse,
    KeywordImport,

    LeftBrace,
    RightBrace,
    LeftParen,
    RightParen,
    Dot,
    Colon,
    Scope,
    Comma,

    Assign,
    PlusAssign,
    MinusAssign,

    Plus,
    Minus,
    Star,
    Slash,
    Percent,

    EqualEqual,
    NotEqual,
    Less,
    LessOrEqual,
    Greater,
    GreaterOrEqual,

    And,
    Or,
    Not
};

struct Token
{
    TokenKind        kind         = TokenKind::Null;
    std::string_view text;

    std::string      stringValue;

    int              value        = 0;
    double           decimalValue = 0.0;

    int              line         = 1;
    int              column       = 1;
    int              length       = 1;
};

struct KeywordEntry
{
    const char* name;
    TokenKind   kind;
};

struct EscapeEntry
{
    char written;
    char meaning;
};

class Lexer
{
public:

    Lexer(const std::string& sourceText, std::vector<ScriptDiagnostic>& diagnosticList)
        : source     (sourceText),
          diagnostics(diagnosticList) {}

    std::vector<Token> run();

private:

    void advance(int count = 1);
    void report (const std::string& message, const Token& token);

    [[nodiscard]] char peek(std::size_t offset) const;

    [[nodiscard]] Token readNumber     ();
    [[nodiscard]] Token readIdentifier ();
    [[nodiscard]] Token readString     ();
    [[nodiscard]] Token readPunctuation();

    [[nodiscard]] Token readFixed(TokenKind kind, int length);
    [[nodiscard]] Token makeToken(TokenKind kind, int length) const;

    static bool isIdentifierPart(char c);

    const std::string&             source;
    std::vector<ScriptDiagnostic>& diagnostics;

    std::size_t position = 0;
    int         line     = 1;
    int         column   = 1;
};
