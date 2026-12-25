export module SequenceTree.Core:ScriptMemoryPool;

import "Libraries/Scripting.h";
import std;

/*
    ScriptMemoryPool reserves memory for one Luau program before playback so running the rule
    never needs the system allocator on the audio thread. A separate limit on memory growth per
    call prevents a single step from consuming the entire reserve.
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
