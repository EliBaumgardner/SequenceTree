import "JuceKit/Catch2.h";
import SequenceTree.Core;
import std;

TEST_CASE("a call past its memory cap is refused, and the same request passes once the call is over", "[script][memory]")
{
    constexpr std::size_t overCap = ScriptMemoryPool::callCapBytes + 1;

    ScriptMemoryPool pool;

    void* refused = nullptr;

    {
        const ScriptCallAllowance allowance(pool, ScriptCallAllowance::Scope::Own);

        refused = ScriptMemoryPool::reallocate(&pool, nullptr, 0, overCap);
    }

    void* const allowed = ScriptMemoryPool::reallocate(&pool, nullptr, 0, overCap);

    CHECK(refused == nullptr);
    CHECK(allowed != nullptr);

    ScriptMemoryPool::reallocate(&pool, allowed, overCap, 0);
}

TEST_CASE("growing a block counts only the growth toward the call's cap", "[script][memory]")
{
    constexpr std::size_t half        = ScriptMemoryPool::callCapBytes / 2;
    constexpr std::size_t grownLength = half + 64;

    ScriptMemoryPool pool;

    const ScriptCallAllowance allowance(pool, ScriptCallAllowance::Scope::Own);

    void* const first  = ScriptMemoryPool::reallocate(&pool, nullptr, 0, half);
    void* const grown  = ScriptMemoryPool::reallocate(&pool, first, half, grownLength);
    void* const second = ScriptMemoryPool::reallocate(&pool, nullptr, 0, half);

    CHECK(grown != nullptr);
    CHECK(second == nullptr);

    ScriptMemoryPool::reallocate(&pool, grown, grownLength, 0);
}

TEST_CASE("a look-ahead's memory is not charged to the call it runs in, and a nested call's is", "[script][memory]")
{
    constexpr std::size_t half = ScriptMemoryPool::callCapBytes / 2;

    using Scope = ScriptCallAllowance::Scope;

    ScriptMemoryPool pool;

    const ScriptCallAllowance outer(pool, Scope::Own);

    {
        const ScriptCallAllowance lookAhead(pool, Scope::Own);

        CHECK(ScriptMemoryPool::reallocate(&pool, nullptr, 0, half) != nullptr);
    }

    {
        const ScriptCallAllowance nested(pool, Scope::Enclosing);

        CHECK(ScriptMemoryPool::reallocate(&pool, nullptr, 0, half) != nullptr);
    }

    CHECK(ScriptMemoryPool::reallocate(&pool, nullptr, 0, half + 1) == nullptr);
}

TEST_CASE("memory given back can be taken again once the pool has filled", "[script][memory]")
{
    constexpr std::size_t blockBytes = 64 * 1024;

    ScriptMemoryPool pool;

    std::vector<void*> blocks;

    for (void* block = ScriptMemoryPool::reallocate(&pool, nullptr, 0, blockBytes); block != nullptr;
         block = ScriptMemoryPool::reallocate(&pool, nullptr, 0, blockBytes)) {
        blocks.push_back(block);
    }

    const std::size_t blocksHeld = blocks.size();

    for (void* const block : blocks) {
        ScriptMemoryPool::reallocate(&pool, block, blockBytes, 0);
    }

    void* const again = ScriptMemoryPool::reallocate(&pool, nullptr, 0, blockBytes);

    CHECK(blocksHeld > 0);
    CHECK(blocksHeld * blockBytes <= ScriptMemoryPool::poolBytes);
    CHECK(again != nullptr);

    ScriptMemoryPool::reallocate(&pool, again, blockBytes, 0);

    CHECK(pool.bytesInUse == 0);
}
