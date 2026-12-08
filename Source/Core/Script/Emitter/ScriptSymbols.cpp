#include "ScriptSymbols.h"

const LocalBinding* Symbols::find(const std::string& name) const
{
    for (std::size_t index = function.locals.size(); index > 0; --index) {
        if (function.locals[index - 1].name == name) {
            return &function.locals[index - 1];
        }
    }

    for (const LocalBinding& member : members) {
        if (member.name == name) {
            return &member;
        }
    }

    for (const LocalBinding& global : globals) {
        if (global.name == name) {
            return &global;
        }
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
