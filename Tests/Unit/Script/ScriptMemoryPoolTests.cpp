#include <catch2/catch_test_macros.hpp>

#include "Core/Script/ScriptMemoryPool.h"

#include <cstddef>
#include <vector>

TEST_CASE("a call past its memory cap is refused, and the same request passes once the call is over", "[script][memory]")
{
    constexpr std::size_t overCap = ScriptMemoryPool::callCapBytes + 1;

    ScriptMemoryPool pool;

    pool.callBytes = 0;
    pool.capsCall  = true;

    void* const refused = ScriptMemoryPool::reallocate(&pool, nullptr, 0, overCap);

    pool.capsCall = false;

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

    pool.callBytes = 0;
    pool.capsCall  = true;

    void* const first  = ScriptMemoryPool::reallocate(&pool, nullptr, 0, half);
    void* const grown  = ScriptMemoryPool::reallocate(&pool, first, half, grownLength);
    void* const second = ScriptMemoryPool::reallocate(&pool, nullptr, 0, half);

    CHECK(grown != nullptr);
    CHECK(second == nullptr);

    pool.capsCall = false;

    ScriptMemoryPool::reallocate(&pool, grown, grownLength, 0);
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
