module;

#include "tlsf.h"

#include <cstddef>
#include <memory>

#if ! defined(_WIN32)
#include <sys/mman.h>
#endif

module SequenceTree.Core;

ScriptMemoryPool::ScriptMemoryPool()
    : memory(std::make_unique<std::byte[]>(poolBytes))
{
#if ! defined(_WIN32)
    lockFailed = mlock(memory.get(), poolBytes) != 0;
#endif

    allocator = tlsf_create_with_pool(memory.get(), poolBytes);
}

ScriptMemoryPool::~ScriptMemoryPool()
{
#if ! defined(_WIN32)
    if (!lockFailed) {
        munlock(memory.get(), poolBytes);
    }
#endif
}

void* ScriptMemoryPool::reallocate(void* poolAddress, void* block, std::size_t oldSize, std::size_t newSize) noexcept
{
    ScriptMemoryPool& pool = *static_cast<ScriptMemoryPool*>(poolAddress);

    std::size_t previousBytes = 0;
    std::size_t growth        = 0;

    void* moved = nullptr;

    if (pool.allocator == nullptr) {
        return nullptr;
    }

    if (block != nullptr) {
        previousBytes = tlsf_block_size(block);
    }

    if (newSize == 0) {
        pool.bytesInUse -= previousBytes;

        tlsf_free(pool.allocator, block);

        return nullptr;
    }

    if (newSize > previousBytes) {
        growth = newSize - previousBytes;
    }

    if (pool.capsCall && pool.callBytes + growth > callCapBytes) {
        return nullptr;
    }

    moved = tlsf_realloc(pool.allocator, block, newSize);

    if (moved == nullptr) {
        return nullptr;
    }

    pool.bytesInUse = pool.bytesInUse - previousBytes + tlsf_block_size(moved);
    pool.callBytes    += growth;
    pool.cleanupBytes += growth;

    return moved;
}
