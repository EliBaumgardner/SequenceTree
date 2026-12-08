#include "ScriptLexer.h"
#include <limits>

#include <cctype>
#include <cmath>
#include <cstdlib>

std::vector<Token> Lexer::run()
{
    std::vector<Token> tokens;

    while (position < source.size()) {
        const char current = source[position];

        const unsigned char currentByte = static_cast<unsigned char>(current);

        if (current == ' ' || current == '\t' || current == '\r' || current == '\n') {
            advance();
            continue;
        }

        if (current == '/' && peek(1) == '/') {
            advance(2);

            while (position < source.size() && source[position] != '\n') {
                if (source[position] == '/' && peek(1) == '/') {
                    advance(2);
                    break;
                }

                advance();
            }

            continue;
        }

        if (std::isdigit(currentByte) != 0) {
            tokens.push_back(readNumber());
            continue;
        }

        if (std::isalpha(currentByte) != 0 || current == '_') {
            tokens.push_back(readIdentifier());
            continue;
        }

        if (current == '"') {
            tokens.push_back(readString());
            continue;
        }

        const Token punctuation = readPunctuation();

        if (punctuation.kind == TokenKind::Invalid) {
            return {};
        }

        tokens.push_back(punctuation);
    }

    Token end = makeToken(TokenKind::End, 0);
    tokens.push_back(end);

    return tokens;
}

void Lexer::advance(int count)
{
    for (int i = 0; i < count; ++i) {
        if (source[position] == '\n') {
            ++line;
            column = 1;
        } else {
            ++column;
        }

        ++position;
    }
}

void Lexer::report(const std::string& message, const Token& token)
{
    diagnostics.push_back({ message, token.line, token.column, token.length });
}

char Lexer::peek(std::size_t offset) const
{
    const std::size_t index = position + offset;
    return index < source.size() ? source[index] : '\0';
}

Token Lexer::readNumber()
{
    constexpr int decimalBase = 10;

    constexpr long long largestInt = std::numeric_limits<int>::max();

    Token token = makeToken(TokenKind::Number, 0);

    const std::size_t start = position;

    long long accumulated = 0;
    bool      overflowed  = false;

    while (position < source.size() && std::isdigit(static_cast<unsigned char>(source[position])) != 0) {
        accumulated = accumulated * decimalBase + (source[position] - '0');

        if (accumulated > largestInt) {
            overflowed  = true;
            accumulated = largestInt;
        }

        advance();
    }

    if (peek(0) == '.' && std::isdigit(static_cast<unsigned char>(peek(1))) != 0) {
        token.kind = TokenKind::Decimal;
        overflowed = false;

        advance();

        while (position < source.size() && std::isdigit(static_cast<unsigned char>(source[position])) != 0) {
            advance();
        }
    }

    token.text   = std::string_view(source).substr(start, position - start);
    token.length = static_cast<int>(token.text.size());
    token.value  = static_cast<int>(accumulated);

    if (token.kind == TokenKind::Decimal) {
        token.decimalValue = std::strtod(std::string(token.text).c_str(), nullptr);
        overflowed         = std::isinf(token.decimalValue);
    }

    if (overflowed) {
        report("number is too large", token);
    }

    return token;
}

const KeywordEntry keywordTable[] = {
    { "let",      TokenKind::KeywordLet },
    { "if",       TokenKind::KeywordIf },
    { "else",     TokenKind::KeywordElse },
    { "for",      TokenKind::KeywordFor },
    { "in",       TokenKind::KeywordIn },
    { "while",    TokenKind::KeywordWhile },
    { "break",    TokenKind::KeywordBreak },
    { "continue", TokenKind::KeywordContinue },
    { "return",   TokenKind::KeywordReturn },
    { "class",    TokenKind::KeywordClass },
    { "public",   TokenKind::KeywordPublic },
    { "void",     TokenKind::KeywordVoid },
    { "int",      TokenKind::KeywordInt },
    { "float",    TokenKind::KeywordFloat },
    { "double",   TokenKind::KeywordDouble },
    { "bool",     TokenKind::KeywordBool },
    { "Node",     TokenKind::KeywordNode },
    { "none",     TokenKind::KeywordNone },
    { "true",     TokenKind::KeywordTrue },
    { "false",    TokenKind::KeywordFalse },
    { "import",   TokenKind::KeywordImport },
    { "and",      TokenKind::And },
    { "or",       TokenKind::Or },
    { "not",      TokenKind::Not }
};

TokenKind keywordKind(std::string_view word)
{
    for (const KeywordEntry& entry : keywordTable) {
        if (word == entry.name) {
            return entry.kind;
        }
    }

    return TokenKind::Identifier;
}

Token Lexer::readIdentifier()
{
    Token token = makeToken(TokenKind::Identifier, 0);

    const std::size_t start = position;

    while (position < source.size() && isIdentifierPart(source[position])) {
        advance();
    }

    token.text   = std::string_view(source).substr(start, position - start);
    token.length = static_cast<int>(token.text.size());
    token.kind   = keywordKind(token.text);

    return token;
}

const EscapeEntry escapeTable[] = {
    { 'n',  '\n' },
    { 't',  '\t' },
    { '"',  '"' },
    { '\\', '\\' }
};

char escapedCharacter(char written)
{
    for (const EscapeEntry& entry : escapeTable) {
        if (written == entry.written) {
            return entry.meaning;
        }
    }

    return written;
}

Token Lexer::readString()
{
    Token token = makeToken(TokenKind::StringLiteral, 0);

    const std::size_t start = position;

    bool closed = false;

    advance();

    while (position < source.size() && source[position] != '\n' && ! closed) {
        const char current = source[position];

        if (current == '"') {
            closed = true;
        }
        else if (current == '\\' && position + 1 < source.size()) {
            token.stringValue += escapedCharacter(peek(1));

            advance();
        }
        else {
            token.stringValue += current;
        }

        advance();
    }

    token.text   = std::string_view(source).substr(start, position - start);
    token.length = static_cast<int>(token.text.size());

    if (! closed) {
        report("this text has no closing '\"'", token);
    }

    return token;
}

Token Lexer::readPunctuation()
{
    const char current = source[position];
    const char next    = peek(1);

    if (current == '=' && next == '=') { return readFixed(TokenKind::EqualEqual, 2); }
    if (current == '!' && next == '=') { return readFixed(TokenKind::NotEqual, 2); }
    if (current == '<' && next == '=') { return readFixed(TokenKind::LessOrEqual, 2); }
    if (current == '>' && next == '=') { return readFixed(TokenKind::GreaterOrEqual, 2); }
    if (current == '&' && next == '&') { return readFixed(TokenKind::And, 2); }
    if (current == '|' && next == '|') { return readFixed(TokenKind::Or, 2); }
    if (current == '+' && next == '=') { return readFixed(TokenKind::PlusAssign, 2); }
    if (current == '-' && next == '=') { return readFixed(TokenKind::MinusAssign, 2); }
    if (current == ':' && next == ':') { return readFixed(TokenKind::Scope, 2); }

    switch (current) {
        case ';': return readFixed(TokenKind::Terminator, 1);
        case '{': return readFixed(TokenKind::LeftBrace, 1);
        case '}': return readFixed(TokenKind::RightBrace, 1);
        case '(': return readFixed(TokenKind::LeftParen, 1);
        case ')': return readFixed(TokenKind::RightParen, 1);
        case '.': return readFixed(TokenKind::Dot, 1);
        case ':': return readFixed(TokenKind::Colon, 1);
        case ',': return readFixed(TokenKind::Comma, 1);
        case '=': return readFixed(TokenKind::Assign, 1);
        case '+': return readFixed(TokenKind::Plus, 1);
        case '-': return readFixed(TokenKind::Minus, 1);
        case '*': return readFixed(TokenKind::Star, 1);
        case '/': return readFixed(TokenKind::Slash, 1);
        case '%': return readFixed(TokenKind::Percent, 1);
        case '<': return readFixed(TokenKind::Less, 1);
        case '>': return readFixed(TokenKind::Greater, 1);
        case '!': return readFixed(TokenKind::Not, 1);
        default:  break;
    }

    Token unexpected = makeToken(TokenKind::Invalid, 1);
    unexpected.text = std::string_view(source).substr(position, 1);

    report(std::string("unexpected character '") + current + "'", unexpected);

    return unexpected;
}

Token Lexer::readFixed(TokenKind kind, int length)
{
    Token token = makeToken(kind, length);

    token.text = std::string_view(source).substr(position, static_cast<std::size_t>(length));

    advance(length);

    return token;
}

Token Lexer::makeToken(TokenKind kind, int length) const
{
    Token token;
    token.kind   = kind;
    token.line   = line;
    token.column = column;
    token.length = length;
    return token;
}

bool Lexer::isIdentifierPart(char c)
{
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}
