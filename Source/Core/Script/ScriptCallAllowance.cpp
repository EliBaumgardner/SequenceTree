module SequenceTree.Core;

ScriptCallAllowance::ScriptCallAllowance(ScriptMemoryPool& chargedPool, Scope scope) noexcept [[clang::nonblocking]]
    : pool           (chargedPool),
      enclosingBytes (chargedPool.callBytes),
      enclosingCap   (chargedPool.capsCall),
      startsAllowance(scope == Scope::Own || ! chargedPool.capsCall)
{
    if (startsAllowance) {
        pool.callBytes = 0;
        pool.capsCall  = true;
    }
}

ScriptCallAllowance::~ScriptCallAllowance() noexcept [[clang::nonblocking]]
{
    if (startsAllowance) {
        pool.callBytes = enclosingBytes;
        pool.capsCall  = enclosingCap;
    }
}
