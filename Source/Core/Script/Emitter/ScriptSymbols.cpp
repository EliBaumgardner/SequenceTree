#include "ScriptSymbols.h"

#include <algorithm>

const LocalBinding* Symbols::find(const std::string& name) const
{
    const auto member = std::ranges::find(members, name, &LocalBinding::name);
    const auto global = std::ranges::find(globals, name, &LocalBinding::name);

    for (std::size_t index = function.locals.size(); index > 0; --index) {
        if (function.locals[index - 1].name == name) {
            return &function.locals[index - 1];
        }
    }

    if (member != members.end()) {
        return &*member;
    }

    if (global != globals.end()) {
        return &*global;
    }

    return nullptr;
}

const LocalBinding* Symbols::findScopeLocal(const std::string& name) const
{
    for (std::size_t index = function.locals.size(); index > function.scopeStart; --index) {
        if (function.locals[index - 1].name == name) {
            return &function.locals[index - 1];
        }
    }

    return nullptr;
}

const FunctionSignature* Symbols::findFunction(const std::string& name) const
{
    for (const FunctionSignature& signature : functions) {
        if (signature.name == name) {
            return &signature;
        }
    }

    return nullptr;
}

ScopeMark Symbols::openScope()
{
    const ScopeMark outer { function.scopeStart, function.locals.size(), function.nextSlot };

    function.scopeStart = function.locals.size();

    return outer;
}

void Symbols::restore(const ScopeMark& mark)
{
    function.locals.resize(mark.localCount);

    function.scopeStart = mark.scopeStart;
    function.nextSlot   = mark.nextSlot;
}

int Symbols::declareLocal(const std::string& name, ValueType type)
{
    const int slot = allocateSlot();

    function.locals.push_back({ name, slot, type, Storage::Local });

    return slot;
}

int Symbols::allocateSlot()
{
    const int slot = function.nextSlot++;

    if (function.nextSlot > function.highWaterSlot) {
        function.highWaterSlot = function.nextSlot;
    }

    return slot;
}
