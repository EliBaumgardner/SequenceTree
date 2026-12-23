export module SequenceTree.Core:ScriptCallAllowance;

import std;

import :ScriptMemoryPool;

/*
    ScriptCallAllowance limits how much memory one script call may request from a
    ScriptMemoryPool. The limit (ScriptMemoryPool::callCapBytes) applies for as long as the
    ScriptCallAllowance exists. ScriptRun::call holds one during playback, and loadRule holds one
    while the top level of the script runs.

    A call made inside another call shares the enclosing allowance. A look-ahead takes an
    allowance of its own (Scope::Own), so what it copies is not charged to the call that asked
    for it. When the allowance ends, the enclosing call continues with the amount it had used.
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
