#include "ScriptParser.h"

ClassDeclaration Parser::run()
{
    ClassDeclaration declaration;

    arena = &declaration.arena;

    skipTerminators();

    if (! parseImports(declaration)) {
        return declaration;
    }

    parseGlobals(declaration);

    if (! parseClassHeader(declaration)) {
        return declaration;
    }

    parseClassBody(declaration);

    skipTerminators();

    parseGlobals(declaration);

    if (current().kind != TokenKind::End) {
        diagnostics.push_back({ "only variables may follow the class, such as 'int hits = 0;'", current().line, current().column, current().length });
    }

    return declaration;
}

ParseStatus Parser::parseImports(ClassDeclaration& declaration)
{
    while (match(TokenKind::KeywordImport)) {
        const Parsed<const Token*> library = expect(TokenKind::Identifier, "a library name after 'import', such as 'core'");

        if (! library) {
            return std::unexpected(library.error());
        }

        const Token& libraryToken = **library;

        if (libraryToken.text != "core") {
            diagnostics.push_back({ "there is no library '" + std::string(libraryToken.text) + "'; the only library is 'core'",
                                    libraryToken.line, libraryToken.column, libraryToken.length });

            return std::unexpected(ParseFailure{});
        }

        const ParseStatus ended = endStatement();

        if (! ended) {
            return ended;
        }

        skipTerminators();

        declaration.imports.push_back(std::string(libraryToken.text));
    }

    return {};
}

ParseStatus Parser::parseGlobal(ClassDeclaration& declaration)
{
    const Parsed<ValueType> type = parseType();

    if (! type) {
        return std::unexpected(type.error());
    }

    const Parsed<const Token*> nameToken = expect(TokenKind::Identifier, "a variable name");

    if (! nameToken) {
        return std::unexpected(nameToken.error());
    }

    if (current().kind == TokenKind::LeftParen) {
        return fail("a function belongs inside the class");
    }

    Parsed<MemberDeclaration> variable = parseVariable(*type, **nameToken);

    if (! variable) {
        return std::unexpected(variable.error());
    }

    declaration.globals.push_back(std::move(*variable));

    return {};
}

ParseStatus Parser::parseClassHeader(ClassDeclaration& declaration)
{
    if (current().kind != TokenKind::KeywordClass) {
        return fail("a traversal script is a class, such as 'class Traversal : defaultTraversal { ... };'");
    }

    ++position;

    const Parsed<const Token*> className = expect(TokenKind::Identifier, "a class name");

    if (! className) {
        return std::unexpected(className.error());
    }

    declaration.name = std::string((*className)->text);

    if (match(TokenKind::Colon)) {
        const Parsed<const Token*> base = expect(TokenKind::Identifier, "'defaultTraversal' after ':'");

        if (! base) {
            return std::unexpected(base.error());
        }

        if ((*base)->text != "defaultTraversal") {
            diagnostics.push_back({ "a traversal can only build on 'defaultTraversal'",
                                    (*base)->line, (*base)->column, (*base)->length });

            return std::unexpected(ParseFailure{});
        }
    }

    const Parsed<const Token*> brace = expect(TokenKind::LeftBrace, "'{' to open the class");

    if (! brace) {
        return std::unexpected(brace.error());
    }

    return {};
}

ParseStatus Parser::parseClassMember(ClassDeclaration& declaration)
{
    ValueType type = ValueType::Void;

    if (match(TokenKind::KeywordPublic)) {
        const Parsed<const Token*> colon = expect(TokenKind::Colon, "':' after 'public'");

        if (! colon) {
            return std::unexpected(colon.error());
        }

        return {};
    }

    if (current().kind == TokenKind::Identifier) {
        const std::string word(current().text);

        return fail("give '" + word + "' a type, such as 'Node " + word + ";' or 'int " + word + ";'");
    }

    if (!match(TokenKind::KeywordVoid)) {
        const Parsed<ValueType> parsedType = parseType();

        if (! parsedType) {
            return std::unexpected(parsedType.error());
        }

        type = *parsedType;
    }

    const Parsed<const Token*> nameToken = expect(TokenKind::Identifier, "a name");

    if (! nameToken) {
        return std::unexpected(nameToken.error());
    }

    if (current().kind == TokenKind::LeftParen) {
        return parseFunction(declaration, type, **nameToken);
    }

    if (type == ValueType::Void) {
        return fail("only a function can be 'void'");
    }

    Parsed<MemberDeclaration> member = parseVariable(type, **nameToken);

    if (! member) {
        return std::unexpected(member.error());
    }

    declaration.members.push_back(std::move(*member));

    return {};
}

ParseStatus Parser::parseFunction(ClassDeclaration& declaration, ValueType returnType, const Token& nameToken)
{
    FunctionDeclaration function;

    function.returnType = returnType;
    function.name       = std::string(nameToken.text);
    function.line       = nameToken.line;
    function.column     = nameToken.column;
    function.length     = nameToken.length;

    const ParseStatus parameters = parseParameters(function);

    if (! parameters) {
        return parameters;
    }

    Parsed<std::vector<StatementPtr>> body = parseBlock();

    if (! body) {
        return std::unexpected(body.error());
    }

    function.body = std::move(*body);

    declaration.functions.push_back(std::move(function));

    return {};
}

ParseStatus Parser::parseParameters(FunctionDeclaration& function)
{
    const Parsed<const Token*> openParen = expect(TokenKind::LeftParen, "'('");

    if (! openParen) {
        return std::unexpected(openParen.error());
    }

    if (current().kind != TokenKind::RightParen) {
        do {
            const ParseStatus parameter = parseParameter(function);

            if (! parameter) {
                return parameter;
            }
        } while (match(TokenKind::Comma));
    }

    const Parsed<const Token*> closeParen = expect(TokenKind::RightParen, "')' after the parameters");

    if (! closeParen) {
        return std::unexpected(closeParen.error());
    }

    return {};
}

ParseStatus Parser::parseParameter(FunctionDeclaration& function)
{
    Parameter parameter;

    parameter.line   = current().line;
    parameter.column = current().column;

    const Parsed<ValueType> parameterType = parseType();

    if (! parameterType) {
        return std::unexpected(parameterType.error());
    }

    const Parsed<const Token*> parameterName = expect(TokenKind::Identifier, "a parameter name");

    if (! parameterName) {
        return std::unexpected(parameterName.error());
    }

    parameter.type   = *parameterType;
    parameter.name   = std::string((*parameterName)->text);
    parameter.length = tokens[position - 1].column + tokens[position - 1].length - parameter.column;

    function.parameters.push_back(parameter);

    return {};
}

ParseStatus Parser::parseArguments(ExpressionPtr expression)
{
    if (current().kind != TokenKind::RightParen) {
        do {
            Parsed<ExpressionPtr> argument = parseExpression();

            if (! argument) {
                return std::unexpected(argument.error());
            }

            expression->arguments.push_back(std::move(*argument));
        } while (match(TokenKind::Comma));
    }

    return {};
}

ParseStatus Parser::endStatement()
{
    const Parsed<const Token*> terminator = expect(TokenKind::Terminator, "';' after a statement");

    if (! terminator) {
        return std::unexpected(terminator.error());
    }

    return {};
}

void Parser::parseGlobals(ClassDeclaration& declaration)
{
    while (true) {
        switch (current().kind) {
            case TokenKind::KeywordInt:
            case TokenKind::KeywordFloat:
            case TokenKind::KeywordDouble:
            case TokenKind::KeywordBool:
            case TokenKind::KeywordNode: break;
            default:                     return;
        }

        if (! parseGlobal(declaration)) {
            recover();
        }

        skipTerminators();
    }
}

void Parser::parseClassBody(ClassDeclaration& declaration)
{
    skipTerminators();

    while (current().kind != TokenKind::RightBrace) {
        if (current().kind == TokenKind::End) {
            diagnostics.push_back({ "expected '}' to close the class",
                                    current().line, current().column, current().length });
            return;
        }

        const ParseStatus member = parseClassMember(declaration);

        if (! member) {
            recover();

            if (member.error().unclosedBlock) {
                return;
            }
        }

        skipTerminators();
    }

    ++position;
}

void Parser::skipTerminators()
{
    while (current().kind == TokenKind::Terminator) {
        ++position;
    }
}

void Parser::recover()
{
    int depth = 0;

    while (current().kind != TokenKind::End) {
        if (current().kind == TokenKind::LeftBrace) {
            ++depth;
        }

        if (current().kind == TokenKind::RightBrace) {
            if (depth == 0) {
                return;
            }

            --depth;

            if (depth == 0) {
                ++position;
                return;
            }
        }

        if (current().kind == TokenKind::Terminator && depth == 0) {
            ++position;
            return;
        }

        ++position;
    }
}

std::unexpected<ParseFailure> Parser::fail(const std::string& message)
{
    diagnostics.push_back({ message, current().line, current().column, current().length });

    return std::unexpected(ParseFailure{});
}

const Token& Parser::current() const { return tokens[position]; }

Parsed<const Token*> Parser::expect(TokenKind kind, const char* description)
{
    if (current().kind != kind) {
        return fail(std::string("expected ") + description);
    }

    return &tokens[position++];
}

bool Parser::match(TokenKind kind)
{
    if (current().kind != kind) {
        return false;
    }

    ++position;
    return true;
}

Parsed<ValueType> Parser::parseType()
{
    if (match(TokenKind::KeywordInt)) {
        return ValueType::Int;
    }

    if (match(TokenKind::KeywordFloat)) {
        return ValueType::Float;
    }

    if (match(TokenKind::KeywordDouble)) {
        return ValueType::Double;
    }

    if (match(TokenKind::KeywordBool)) {
        return ValueType::Bool;
    }

    if (match(TokenKind::KeywordNode)) {
        return ValueType::Node;
    }

    return fail("expected a type, 'int', 'float', 'double', 'bool' or 'Node'");
}

Parsed<MemberDeclaration> Parser::parseVariable(ValueType type, const Token& nameToken)
{
    MemberDeclaration variable { type, std::string(nameToken.text), nullptr, nameToken.line, nameToken.column, nameToken.length };

    if (match(TokenKind::Assign)) {
        Parsed<ExpressionPtr> value = parseExpression();

        if (! value) {
            return std::unexpected(value.error());
        }

        variable.value = std::move(*value);
    }

    const Parsed<const Token*> terminator = expect(TokenKind::Terminator, "';' after a variable");

    if (! terminator) {
        return std::unexpected(terminator.error());
    }

    return variable;
}

Parsed<std::vector<StatementPtr>> Parser::parseBlock()
{
    const Parsed<const Token*> openBrace = expect(TokenKind::LeftBrace, "'{'");

    if (! openBrace) {
        return std::unexpected(openBrace.error());
    }

    std::vector<StatementPtr> body;

    skipTerminators();

    while (current().kind != TokenKind::RightBrace) {
        if (current().kind == TokenKind::End) {
            std::unexpected<ParseFailure> unclosed = fail("expected '}'");

            unclosed.error().unclosedBlock = true;

            return unclosed;
        }

        Parsed<StatementPtr> statement = parseStatement();

        if (statement) {
            body.push_back(std::move(*statement));
        }
        else {
            recover();
        }

        skipTerminators();
    }

    ++position;

    return body;
}

Parsed<StatementPtr> Parser::parseStatement()
{
    switch (current().kind) {
        case TokenKind::KeywordLet:
        case TokenKind::KeywordInt:
        case TokenKind::KeywordFloat:
        case TokenKind::KeywordDouble:
        case TokenKind::KeywordBool:
        case TokenKind::KeywordNode:     return parseDeclaration();
        case TokenKind::KeywordIf:       return parseIf();
        case TokenKind::KeywordFor:      return parseFor();
        case TokenKind::KeywordWhile:    return parseWhile();
        case TokenKind::KeywordBreak:    return parseSimple(StatementKind::Break);
        case TokenKind::KeywordContinue: return parseSimple(StatementKind::Continue);
        case TokenKind::KeywordReturn:   return parseReturn();
        case TokenKind::Identifier:      return parseAssignOrCall();
        default:                         break;
    }

    return fail("expected a statement");
}

Parsed<StatementPtr> Parser::parseDeclaration()
{
    StatementPtr statement = makeStatement(StatementKind::Declare, current());

    if (match(TokenKind::KeywordLet)) {
        statement->declaredType = ValueType::Inferred;
    }
    else {
        const Parsed<ValueType> declaredType = parseType();

        if (! declaredType) {
            return std::unexpected(declaredType.error());
        }

        statement->declaredType = *declaredType;
    }

    const Parsed<const Token*> name = expect(TokenKind::Identifier, "a variable name");

    if (! name) {
        return std::unexpected(name.error());
    }

    statement->name = std::string((*name)->text);

    if (statement->declaredType == ValueType::Inferred) {
        const Parsed<const Token*> assign = expect(TokenKind::Assign, "'=' after a variable name");

        if (! assign) {
            return std::unexpected(assign.error());
        }
    }

    if (statement->declaredType == ValueType::Inferred || match(TokenKind::Assign)) {
        Parsed<ExpressionPtr> value = parseExpression();

        if (! value) {
            return std::unexpected(value.error());
        }

        statement->value = std::move(*value);
    }

    const ParseStatus ended = endStatement();

    if (! ended) {
        return std::unexpected(ended.error());
    }

    return statement;
}

Parsed<StatementPtr> Parser::parseAssignOrCall()
{
    StatementPtr statement = makeStatement(StatementKind::Assign, current());

    Parsed<ExpressionPtr> parsedTarget = parsePostfix();

    if (! parsedTarget) {
        return std::unexpected(parsedTarget.error());
    }

    ExpressionPtr target = std::move(*parsedTarget);

    const TokenKind assignKind = current().kind;

    if (assignKind != TokenKind::Assign
        && assignKind != TokenKind::PlusAssign
        && assignKind != TokenKind::MinusAssign) {
        return parseCallStatement(target, statement);
    }

    if (target->kind != ExpressionKind::Name && target->kind != ExpressionKind::Field) {
        return fail("only a variable or a node property can be assigned");
    }

    statement->op     = assignKind;
    statement->target = std::move(target);
    ++position;

    Parsed<ExpressionPtr> value = parseExpression();

    if (! value) {
        return std::unexpected(value.error());
    }

    statement->value = std::move(*value);

    const ParseStatus ended = endStatement();

    if (! ended) {
        return std::unexpected(ended.error());
    }

    return statement;
}

Parsed<StatementPtr> Parser::parseSimple(StatementKind kind)
{
    StatementPtr statement = makeStatement(kind, current());
    ++position;

    const ParseStatus ended = endStatement();

    if (! ended) {
        return std::unexpected(ended.error());
    }

    return statement;
}

Parsed<StatementPtr> Parser::parseReturn()
{
    StatementPtr statement = makeStatement(StatementKind::Return, current());
    ++position;

    if (current().kind != TokenKind::Terminator) {
        Parsed<ExpressionPtr> value = parseExpression();

        if (! value) {
            return std::unexpected(value.error());
        }

        statement->value = std::move(*value);
    }

    const ParseStatus ended = endStatement();

    if (! ended) {
        return std::unexpected(ended.error());
    }

    return statement;
}

Parsed<StatementPtr> Parser::parseIf()
{
    StatementPtr statement = makeStatement(StatementKind::If, current());
    ++position;

    Parsed<ExpressionPtr> condition = parseExpression();

    if (! condition) {
        return std::unexpected(condition.error());
    }

    statement->value = std::move(*condition);

    Parsed<std::vector<StatementPtr>> body = parseBlock();

    if (! body) {
        return std::unexpected(body.error());
    }

    statement->body = std::move(*body);

    if (match(TokenKind::KeywordElse)) {
        statement->hasElse = true;

        if (current().kind == TokenKind::KeywordIf) {
            Parsed<StatementPtr> chained = parseIf();

            if (! chained) {
                return std::unexpected(chained.error());
            }

            statement->elseBody.push_back(std::move(*chained));

            return statement;
        }

        Parsed<std::vector<StatementPtr>> elseBody = parseBlock();

        if (! elseBody) {
            return std::unexpected(elseBody.error());
        }

        statement->elseBody = std::move(*elseBody);
    }

    return statement;
}

Parsed<StatementPtr> Parser::parseFor()
{
    StatementPtr statement = makeStatement(StatementKind::For, current());
    ++position;

    const Parsed<const Token*> variable = expect(TokenKind::Identifier, "a loop variable name");

    if (! variable) {
        return std::unexpected(variable.error());
    }

    statement->name = std::string((*variable)->text);

    const Parsed<const Token*> inKeyword = expect(TokenKind::KeywordIn, "'in' after a loop variable name");

    if (! inKeyword) {
        return std::unexpected(inKeyword.error());
    }

    Parsed<ExpressionPtr> parsedIterable = parsePostfix();

    if (! parsedIterable) {
        return std::unexpected(parsedIterable.error());
    }

    ExpressionPtr iterable = std::move(*parsedIterable);

    if (iterable->kind == ExpressionKind::Field && iterable->name == "children") {
        statement->target = std::move(iterable->left);
    }
    else if (iterable->kind != ExpressionKind::Name || iterable->name != "children") {
        diagnostics.push_back({ "only children can be iterated, such as 'children' or 'node.children'",
                                iterable->line, iterable->column, iterable->length });

        return std::unexpected(ParseFailure{});
    }

    Parsed<std::vector<StatementPtr>> body = parseBlock();

    if (! body) {
        return std::unexpected(body.error());
    }

    statement->body = std::move(*body);

    return statement;
}

Parsed<StatementPtr> Parser::parseWhile()
{
    StatementPtr statement = makeStatement(StatementKind::While, current());
    ++position;

    Parsed<ExpressionPtr> condition = parseExpression();

    if (! condition) {
        return std::unexpected(condition.error());
    }

    statement->value = std::move(*condition);

    Parsed<std::vector<StatementPtr>> body = parseBlock();

    if (! body) {
        return std::unexpected(body.error());
    }

    statement->body = std::move(*body);

    return statement;
}

StatementPtr Parser::makeStatement(StatementKind kind, const Token& token)
{
    StatementPtr statement = &arena->statements.emplace_back();

    statement->kind   = kind;
    statement->line   = token.line;
    statement->column = token.column;
    statement->length = token.length;

    return statement;
}

Parsed<ExpressionPtr> Parser::parseExpression() { return parseBinary(0); }

Parsed<ExpressionPtr> Parser::parseBinary(int minimumPrecedence)
{
    Parsed<ExpressionPtr> parsedLeft = parseUnary();

    if (! parsedLeft) {
        return parsedLeft;
    }

    ExpressionPtr left = std::move(*parsedLeft);

    while (true) {
        const int precedence = precedenceOf(current().kind);

        if (precedence == 0 || precedence <= minimumPrecedence) {
            break;
        }

        const Token& operatorToken = current();
        ++position;

        Parsed<ExpressionPtr> right = parseBinary(precedence);

        if (! right) {
            return right;
        }

        ExpressionPtr combined = makeExpression(ExpressionKind::Binary, operatorToken);

        combined->op    = operatorToken.kind;
        combined->left  = std::move(left);
        combined->right = std::move(*right);

        left = std::move(combined);
    }

    return left;
}

Parsed<ExpressionPtr> Parser::parseUnary()
{
    if (current().kind == TokenKind::Not || current().kind == TokenKind::Minus) {
        const Token& operatorToken = current();
        ++position;

        Parsed<ExpressionPtr> parsedOperand = parseUnary();

        if (! parsedOperand) {
            return parsedOperand;
        }

        ExpressionPtr operand = std::move(*parsedOperand);

        if (operatorToken.kind == TokenKind::Minus
            && (operand->kind == ExpressionKind::Literal || operand->kind == ExpressionKind::Decimal)) {
            operand->value        = -operand->value;
            operand->decimalValue = -operand->decimalValue;
            return operand;
        }

        ExpressionPtr expression = makeExpression(ExpressionKind::Unary, operatorToken);

        expression->op   = operatorToken.kind;
        expression->left = std::move(operand);

        return expression;
    }

    return parsePostfix();
}

Parsed<ExpressionPtr> Parser::parsePostfix()
{
    Parsed<ExpressionPtr> parsedExpression = parsePrimary();

    if (! parsedExpression) {
        return parsedExpression;
    }

    ExpressionPtr expression = std::move(*parsedExpression);

    while (match(TokenKind::Dot)) {
        const Parsed<const Token*> member = expect(TokenKind::Identifier, "a property name");

        if (! member) {
            return std::unexpected(member.error());
        }

        const Token& memberToken = **member;

        ExpressionPtr field = makeExpression(ExpressionKind::Field, memberToken);

        field->name   = std::string(memberToken.text);
        field->line   = expression->line;
        field->column = expression->column;
        field->length = expression->length;

        if (memberToken.line == expression->line) {
            field->length = memberToken.column + memberToken.length - expression->column;
        }

        field->left = std::move(expression);
        expression  = std::move(field);
    }

    return expression;
}

Parsed<ExpressionPtr> Parser::parsePrimary()
{
    const Token& token = current();

    if (token.kind == TokenKind::Number) {
        ExpressionPtr expression = makeExpression(ExpressionKind::Literal, token);
        expression->value = token.value;
        ++position;
        return expression;
    }

    if (token.kind == TokenKind::Decimal) {
        ExpressionPtr expression = makeExpression(ExpressionKind::Decimal, token);
        expression->decimalValue = token.decimalValue;
        ++position;
        return expression;
    }

    if (token.kind == TokenKind::StringLiteral) {
        ExpressionPtr expression = makeExpression(ExpressionKind::Text, token);

        expression->name = token.stringValue;

        ++position;

        return expression;
    }

    if (token.kind == TokenKind::KeywordTrue || token.kind == TokenKind::KeywordFalse) {
        ExpressionPtr expression = makeExpression(ExpressionKind::Boolean, token);

        expression->value = static_cast<int>(token.kind == TokenKind::KeywordTrue);

        ++position;

        return expression;
    }

    if (token.kind == TokenKind::LeftParen) {
        return parseGroupedExpression();
    }

    if (token.kind == TokenKind::KeywordNone) {
        ++position;
        return makeExpression(ExpressionKind::None, token);
    }

    if (token.kind == TokenKind::Identifier) {
        return parseIdentifier(token);
    }

    return fail("expected a value");
}

Parsed<ExpressionPtr> Parser::parseIdentifier(const Token& token)
{
    const Token* nameToken = &token;

    std::string scope;

    ++position;

    if (match(TokenKind::Scope)) {
        scope = std::string(token.text);

        const Parsed<const Token*> scopedName = expect(TokenKind::Identifier, "a function name after '::'");

        if (! scopedName) {
            return std::unexpected(scopedName.error());
        }

        nameToken = *scopedName;

        if (current().kind != TokenKind::LeftParen) {
            return fail("'" + scope + "::" + std::string(nameToken->text) + "' is a function; call it with '( )'");
        }
    }

    if (match(TokenKind::LeftParen)) {
        return parseCall(token, nameToken, scope);
    }

    ExpressionPtr expression = makeExpression(ExpressionKind::Name, token);
    expression->name         = std::string(token.text);

    return expression;
}

Parsed<ExpressionPtr> Parser::parseGroupedExpression()
{
    ++position;

    Parsed<ExpressionPtr> expression = parseExpression();

    if (! expression) {
        return expression;
    }

    const Parsed<const Token*> closeParen = expect(TokenKind::RightParen, "')'");

    if (! closeParen) {
        return std::unexpected(closeParen.error());
    }

    return expression;
}

Parsed<ExpressionPtr> Parser::parseCall(const Token& token, const Token* nameToken, const std::string& scope)
{
    ExpressionPtr expression = makeExpression(ExpressionKind::Call, token);
    expression->name         = std::string(nameToken->text);
    expression->scope        = scope;

    const ParseStatus arguments = parseArguments(expression);

    if (! arguments) {
        return std::unexpected(arguments.error());
    }

    const Parsed<const Token*> closing = expect(TokenKind::RightParen, "')' after the arguments");

    if (! closing) {
        return std::unexpected(closing.error());
    }

    if ((*closing)->line == token.line) {
        expression->length = (*closing)->column + (*closing)->length - token.column;
    }

    return expression;
}

ExpressionPtr Parser::makeExpression(ExpressionKind kind, const Token& token)
{
    ExpressionPtr expression = &arena->expressions.emplace_back();

    expression->kind   = kind;
    expression->line   = token.line;
    expression->column = token.column;
    expression->length = token.length;

    return expression;
}

int Parser::precedenceOf(TokenKind kind)
{
    switch (kind) {
        case TokenKind::Or:             return 1;
        case TokenKind::And:            return 2;
        case TokenKind::EqualEqual:
        case TokenKind::NotEqual:       return 3;
        case TokenKind::Less:
        case TokenKind::LessOrEqual:
        case TokenKind::Greater:
        case TokenKind::GreaterOrEqual: return 4;
        case TokenKind::Plus:
        case TokenKind::Minus:          return 5;
        case TokenKind::Star:
        case TokenKind::Slash:
        case TokenKind::Percent:        return 6;
        default:                        return 0;
    }
}

Parsed<StatementPtr> Parser::parseCallStatement(ExpressionPtr& target, StatementPtr& statement)
{
    if (target->kind != ExpressionKind::Call) {
        return fail("expected '=', '+=' or '-='");
    }

    statement->kind  = StatementKind::Call;
    statement->value = std::move(target);

    if (statement->value->name == "print" && statement->value->scope.empty()) {
        statement->kind = StatementKind::Print;
    }

    const ParseStatus ended = endStatement();

    if (! ended) {
        return std::unexpected(ended.error());
    }

    return statement;
}
