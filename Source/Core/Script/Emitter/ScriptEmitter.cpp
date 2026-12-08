#include "ScriptEmitter.h"

#include "ScriptTypes.h"

#include <algorithm>
#include <cstddef>

void Emitter::run(const ClassDeclaration& declaration)
{
    expressions.imports = declaration.imports;

    declareMembers(declaration.globals, symbols.globals, script.globalDefaults, Storage::Global);
    declareMembers(declaration.members, symbols.members, script.memberDefaults, Storage::Member);

    declareFunctions(declaration);

    for (const FunctionSignature& signature : symbols.functions) {
        emitFunction(declaration.functions[static_cast<std::size_t>(signature.declaration)], signature);
    }

    script.globalInitFunction = emitInitializer(declaration.globals, symbols.globals, ScriptOpcode::StoreGlobal);
    script.memberInitFunction = emitInitializer(declaration.members, symbols.members, ScriptOpcode::StoreMember);

    script.debugInfo = makeDebugInfo();
}

void Emitter::declareMembers(std::span<const MemberDeclaration> declarations, std::vector<LocalBinding>& bindings,
                             std::vector<double>& defaults, Storage storage)
{
    for (const MemberDeclaration& member : declarations) {
        const char* const reserved = ExpressionEmitter::reservedMessage(member.name, NameUse::Member);

        int defaultValue = 0;

        if (symbols.find(member.name) != nullptr) {
            diagnostics.push_back({ "'" + member.name + "' is already declared",
                                    member.line, member.column, member.length });

            continue;
        }

        if (reserved != nullptr) {
            diagnostics.push_back({ reserved, member.line, member.column, member.length });

            continue;
        }

        if (static_cast<int>(bindings.size()) >= RTScript::maxMembers) {
            diagnostics.push_back({ "too many variables outside the functions",
                                    member.line, member.column, member.length });

            continue;
        }

        if (member.type == ValueType::Node) {
            defaultValue = -1;
        }

        bindings.push_back({ member.name, static_cast<int>(bindings.size()), member.type, storage });
        defaults.push_back(defaultValue);
    }
}

void Emitter::declareFunctions(const ClassDeclaration& declaration)
{
    for (std::size_t index = 0; index < declaration.functions.size(); ++index) {
        const FunctionDeclaration& function = declaration.functions[index];

        const int functionIndex = static_cast<int>(symbols.functions.size());

        const bool isMain         = function.name == "main";
        const bool isAdvance      = function.name == "advance";
        const bool takesOneInt    = function.parameters.size() == 1 && function.parameters.front().type == ValueType::Int;
        const bool mainMatches    = function.returnType == ValueType::Void && function.parameters.empty();
        const bool advanceMatches = function.returnType == ValueType::Node && takesOneInt;

        FunctionSignature signature { function.name, function.returnType, {}, functionIndex,
                                      static_cast<int>(index) };

        if (symbols.findFunction(function.name) != nullptr) {
            diagnostics.push_back({ "'" + function.name + "' is already a function", function.line, function.column, function.length });
            continue;
        }

        if (function.name == "playNote" || function.name == "print") {
            diagnostics.push_back({ "'" + function.name + "' is built in and cannot be redefined", function.line, function.column, function.length });
            continue;
        }

        if (isMain && !mainMatches) {
            diagnostics.push_back({ "main is written 'void main()'", function.line, function.column, function.length });
            continue;
        }

        if (isAdvance && !advanceMatches) {
            diagnostics.push_back({ "advance is written 'Node advance(int numSteps)'", function.line, function.column, function.length });
            continue;
        }

        if (isMain) {
            script.mainFunction = functionIndex;
        }

        if (isAdvance) {
            script.advanceFunction = functionIndex;
        }

        for (const Parameter& parameter : function.parameters) {
            signature.parameterTypes.push_back(parameter.type);
        }

        symbols.functions.push_back(signature);
    }

    script.functions.resize(symbols.functions.size());
}

void Emitter::emitFunction(const FunctionDeclaration& declaration, const FunctionSignature& signature)
{
    ScriptFunction& function = script.functions[static_cast<std::size_t>(signature.index)];

    int defaultReturn = 0;

    symbols.function           = {};
    code.stack                 = {};
    code.line                  = declaration.line;
    symbols.function.signature = &signature;
    function.entry             = code.here();
    function.parameterCount    = static_cast<int>(declaration.parameters.size());

    for (const Parameter& parameter : declaration.parameters) {
        if (symbols.findScopeLocal(parameter.name) != nullptr) {
            diagnostics.push_back({ "'" + parameter.name + "' is already a parameter",
                                    parameter.line, parameter.column, parameter.length });
        }

        symbols.declareLocal(parameter.name, parameter.type);
    }

    statements.emitSequence(declaration.body);

    code.line = declaration.line;

    if (signature.returnType == ValueType::Node) {
        defaultReturn = -1;
    }

    code.emit(ScriptOpcode::PushInt, defaultReturn);
    code.emit(ScriptOpcode::Return);

    function.localCount = symbols.function.highWaterSlot;

    if (code.stack.highWater > RTScript::maxStack) {
        diagnostics.push_back({ "expression nesting is too deep for the traversal stack",
                                declaration.line, declaration.column, declaration.length });
    }

    if (symbols.function.highWaterSlot > RTScript::maxLocals) {
        diagnostics.push_back({ "too many variables for the traversal stack",
                                declaration.line, declaration.column, declaration.length });
    }

    symbols.function.signature = nullptr;
}

void Emitter::emitInitialValues(std::span<const MemberDeclaration> declarations, std::span<const LocalBinding> bindings, ScriptOpcode storeOpcode)
{
    for (const MemberDeclaration& variable : declarations) {
        const auto binding = std::ranges::find(bindings, variable.name, &LocalBinding::name);

        if (variable.value == nullptr || binding == bindings.end()) {
            continue;
        }

        code.line = variable.line;

        if (! emitInitialValue(variable, binding->slot, storeOpcode)) {
            code.stack = {};
        }
    }
}

int Emitter::emitInitializer(std::span<const MemberDeclaration> declarations, std::span<const LocalBinding> bindings,
                             ScriptOpcode storeOpcode)
{
    const int functionIndex = static_cast<int>(script.functions.size());

    const FunctionSignature signature { "initializer", ValueType::Void, {}, functionIndex, -1 };

    const bool anyInitialValue = std::ranges::any_of(declarations, [] (const MemberDeclaration& variable) { return variable.value != nullptr; });

    ScriptFunction function;

    if (!anyInitialValue) {
        return -1;
    }

    symbols.function           = {};
    code.stack                 = {};
    symbols.function.signature = &signature;
    function.entry             = code.here();

    emitInitialValues(declarations, bindings, storeOpcode);

    code.emit(ScriptOpcode::PushInt, 0);
    code.emit(ScriptOpcode::Return);

    function.localCount        = symbols.function.highWaterSlot;
    symbols.function.signature = nullptr;

    script.functions.push_back(function);

    return functionIndex;
}

EmitStatus Emitter::emitInitialValue(const MemberDeclaration& variable, int slot, ScriptOpcode storeOpcode)
{
    const Emitted<ValueType> valueType = expressions.emitExpression(*variable.value);

    if (! valueType) {
        return std::unexpected(valueType.error());
    }

    if (*valueType == ValueType::Void) {
        return fail(diagnostics, "this gives no value to store in '" + variable.name + "'", *variable.value);
    }

    if (!expressions.emitConversion(*valueType, variable.type)) {
        return fail(diagnostics, "'" + variable.name + "' holds " + ScriptTypes::typeName(variable.type) + ", but this is " + ScriptTypes::typeName(*valueType), *variable.value);
    }

    code.emit(storeOpcode, slot);

    if (code.stack.highWater > RTScript::maxStack || symbols.function.highWaterSlot > RTScript::maxLocals) {
        return fail(diagnostics, "this value is nested too deeply for the traversal stack", *variable.value);
    }

    return {};
}

std::shared_ptr<const RTScript::DebugInfo> Emitter::makeDebugInfo() const
{
    const std::size_t functionCount = script.functions.size();

    std::shared_ptr<RTScript::DebugInfo> debugInfo = std::make_shared<RTScript::DebugInfo>();

    debugInfo->stringLiterals   = statements.stringLiterals;
    debugInfo->instructionLines = code.lines;

    for (const FunctionSignature& signature : symbols.functions) {
        debugInfo->functionNames.push_back(signature.name);
    }

    debugInfo->functionNames.resize(functionCount, initializerName);

    for (const ScriptFunction& function : script.functions) {
        debugInfo->functionEntries.push_back(function.entry);
    }

    return debugInfo;
}
