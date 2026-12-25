export module SequenceTree.Core:ScriptFault;

export import "JuceKit/InlineVector.h";
import std;

import :NodeInfo;

/*
    ScriptFault records a Luau playback error for the rule editor. The audio thread captures a
    message and a short call history without allocating memory. The error identifies the compiled
    version that failed so the editor can match it to the right rule even after the user switches
    tabs.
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

    JuceKit::InlineVector<ScriptFaultFrame, maxFrames> frames;

    std::array<char, messageCapacity> message {};

    std::optional<NodeInfo::Id> nodeId {};
};
