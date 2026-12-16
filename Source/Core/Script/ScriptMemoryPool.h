#pragma once

#include "tlsf.h"

#include <cstddef>
#include <memory>

/*
    ScriptMemoryPool supplies the memory for one ScriptProgram. The compiler reserves the storage
    before playback so the Luau interpreter can create tables and strings without asking the
    operating system for memory on the audio thread.

    ScriptRun limits how much memory each call may request. Exhausting either the call allowance
    or the pool causes a script memory error.
*/

class ScriptMemoryPool
{
public:

    ScriptMemoryPool ();
    ~ScriptMemoryPool();

    ScriptMemoryPool           (const ScriptMemoryPool&) = delete;
    ScriptMemoryPool& operator=(const ScriptMemoryPool&) = delete;

    static void* reallocate(void* poolAddress, void* block, std::size_t oldSize, std::size_t newSize) noexcept;

    static constexpr std::size_t poolBytes    = 4u << 20;
    static constexpr std::size_t callCapBytes = 256u << 10;

    std::size_t bytesInUse   = 0;
    std::size_t callBytes    = 0;
    std::size_t cleanupBytes = 0;

    bool capsCall   = false;
    bool lockFailed = false;

private:

    std::unique_ptr<std::byte[]> memory;

    tlsf_t allocator = nullptr;
};
