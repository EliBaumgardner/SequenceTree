export module SequenceTree.Core:ScriptCallAllowance;

import std;

import :ScriptMemoryPool;

/*
    ScriptCallAllowance accounts for the memory a playback rule allocates during one call. Nested
    calls share the limit. Predicting a branch gets a separate allowance so copying the rule's
    state for the prediction leaves the original budget available for the actual move.
*/

export class ScriptCallAllowance
{
public:

    enum class Scope { Own, Enclosing };

    ScriptCallAllowance (ScriptMemoryPool& chargedPool, Scope scope) noexcept [[clang::nonblocking]];
    ~ScriptCallAllowance()                                           noexcept [[clang::nonblocking]];

    ScriptCallAllowance           (const ScriptCallAllowance&) = delete;
    ScriptCallAllowance& operator=(const ScriptCallAllowance&) = delete;

private:

    ScriptMemoryPool& pool;

    const std::size_t enclosingBytes;

    const bool enclosingCap;
    const bool startsAllowance;
};
