#pragma once

#include "tlsf.h"

#include <cstddef>
#include <memory>

/*
    The memory a compiled script lives in. It reserves one block when it is made, on the message
    thread, asks the system to keep it in RAM to avoid page faults, and hands it
    out to the script's Luau state through an allocator made for real-time use, so a script that
    builds tables or text while playback runs never calls the system allocator. It also counts what
    one call takes: past a fixed cap, or when the block is full, it refuses, which Luau turns into a
    memory fault, so a single call can neither take the whole block nor leave the next one short.

    ScriptProgram owns one and builds its Luau state on it; ScriptRun opens and closes the count
    around each call.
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
