module;

#include "tlsf.h"

#include <cstddef>
#include <memory>

export module SequenceTree.Core:ScriptMemoryPool;

/*
    ScriptMemoryPool supplies the memory for one ScriptProgram. The compiler reserves the storage
    before playback so the Luau interpreter can create tables and strings without asking the
    operating system for memory on the audio thread.

    ScriptRun::call limits how much memory each call may request (callCapBytes), and
    compileTraversalScript holds the top level of the script to the same allowance. Exhausting
    either the call allowance or the pool makes the Luau call fail with a memory error, which
    ScriptRun reports as a fault of that call and the compiler reports as a diagnostic.
*/

export class ScriptMemoryPool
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
