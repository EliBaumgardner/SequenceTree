#pragma once

#include <array>
#include <cstdint>

/*
    What a script run sends back besides its choices: the fault that stopped it and the kind of line
    it printed. A fault says why the run stopped, the error's own words and, from the function that
    faulted out through each caller, the function's name and the line it was on, in fixed-size
    fields so it can be filled on the audio thread and sent through a lock-free queue without
    allocating.

    ScriptRun fills them, the playback reporter sends them on, and the rules window shows them.
*/

enum class ScriptFaultKind
{
    None,
    StepBudgetExceeded,
    MemoryExceeded,
    RuntimeError
};

enum class ScriptPrintKind
{
    Line,
    Throttled
};

struct ScriptFaultFrame
{
    static constexpr int nameCapacity = 32;

    std::array<char, nameCapacity> function {};

    int line = 0;
};

struct ScriptFault
{
    static constexpr int maxFrames       = 8;
    static constexpr int messageCapacity = 160;

    ScriptFaultKind kind = ScriptFaultKind::None;

    std::uint64_t scriptGeneration = 0;

    std::array<ScriptFaultFrame, maxFrames> frames {};
    std::array<char, messageCapacity>       message {};

    int frameCount = 0;
    int nodeId     = -1;
};
