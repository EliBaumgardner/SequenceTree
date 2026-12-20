export module SequenceTree.Core:ScriptFault;

import std;

import :NodeInfo;

/*
    ScriptFault records why a traversal script stopped and which functions and source lines led to
    the error. ScriptRun fills this fixed-size record on the audio thread so ScriptReporter can
    forward the fault to ErrorLogPane through AudioUIBridge without allocating memory.

    ScriptPrintKind distinguishes the kinds of output a script can send to the console: a line, the
    note that a call printed too many lines, and the note that a line was dropped because the
    console's text ring was full.
*/

export enum class ScriptFaultKind
{
    None,
    StepBudgetExceeded,
    MemoryExceeded,
    RuntimeError
};

export enum class ScriptPrintKind
{
    Line,
    Throttled,
    Dropped
};

export struct ScriptFaultFrame
{
    static constexpr int nameCapacity = 32;

    std::array<char, nameCapacity> function {};

    int line = 0;
};

export struct ScriptFault
{
    static constexpr int maxFrames       = 8;
    static constexpr int messageCapacity = 160;

    ScriptFaultKind kind = ScriptFaultKind::None;

    std::uint64_t scriptGeneration = 0;

    std::array<ScriptFaultFrame, maxFrames> frames {};
    std::array<char, messageCapacity>       message {};

    std::optional<NodeInfo::Id> nodeId {};

    int frameCount = 0;
};
