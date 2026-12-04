#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "Core/Script/ScriptSyntaxTree.h"

/*
    The table of names a script declares, and where each one's value is kept, while the emitter
    writes the script. It holds the variables outside the class and the class's members, which every
    function sees, the functions themselves, and the function being written with its variables. A
    name resolves the way the language reads it: the function's own variables first, the innermost
    block before the blocks around it, then the members, then the variables outside the class.

    A function's variables live in numbered slots of its own storage. Opening a block marks where
    its names and slots begin, and closing it, or abandoning a statement that failed, gives back
    everything after the mark; the most slots in use at once is how much storage the function asks
    for. Emitter owns one for the whole script, which its statement and expression halves share,
    and starts the function's part afresh for each function.
*/

enum class Storage { Local, Member, Global };

struct LocalBinding
{
    std::string name;

    int slot = 0;

    ValueType type = ValueType::Int;

    Storage storage = Storage::Local;
};

struct FunctionSignature
{
    std::string name;

    ValueType returnType = ValueType::Void;

    std::vector<ValueType> parameterTypes;

    int index       = 0;
    int declaration = 0;
};

struct ScopeMark
{
    std::size_t scopeStart = 0;
    std::size_t localCount = 0;

    int nextSlot = 0;
};

class Symbols
{
public:

    [[nodiscard]] const LocalBinding*      find          (const std::string& name) const;
    [[nodiscard]] const LocalBinding*      findScopeLocal(const std::string& name) const;
    [[nodiscard]] const FunctionSignature* findFunction  (const std::string& name) const;

    [[nodiscard]] ScopeMark openScope ();

    void restore(const ScopeMark& mark);

    int declareLocal(const std::string& name, ValueType type);

    [[nodiscard]] int allocateSlot ();

    struct FunctionScope
    {
        const FunctionSignature* signature = nullptr;

        std::vector<LocalBinding> locals;

        std::size_t scopeStart = 0;

        int nextSlot      = 0;
        int highWaterSlot = 0;
    };

    std::vector<LocalBinding>      members;
    std::vector<LocalBinding>      globals;
    std::vector<FunctionSignature> functions;

    FunctionScope function;
};
