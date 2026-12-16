#pragma once

#include "ScriptProgram.h"

#include <array>
#include <cstdint>
#include <string_view>
#include <utility>

/*
    ScriptBindings::install makes SequenceTree's node properties and playback commands available
    to Luau traversal scripts. Each node passed to a script carries its identifier in the graph.

    When the rule's main function calls playNote, ScriptBindings uses the current ScriptRun to
    find the ScriptHost handling the call. During playback, TraversalStepper records which note
    the script chose.
*/

enum class ScriptName : std::int16_t
{
    Id,
    Pitch,
    Velocity,
    Duration,

    Count,
    SwitchCount,
    TriggerCount,
    SubLoopCount,

    CountLimit,
    Limit,
    TriggerLimit,
    SwitchLimit,
    SubLoopLimit,

    Repeat,
    Probability,
    ChildCount,
    LastChild,
    Parent,
    Eligible,
    TraversalId,

    Instance,
    Random
};

namespace ScriptBindings
{
    bool install(ScriptProgram& program);

    void pushNode (lua_State* state, int nodeId) noexcept;
    int  nodeIdAt (lua_State* state, int index)  noexcept;

    constexpr int nodeTag = 1;

    constexpr std::array<std::pair<std::string_view, ScriptName>, 22> names { {
        { "id", ScriptName::Id },
        { "pitch", ScriptName::Pitch },
        { "velocity", ScriptName::Velocity },
        { "duration", ScriptName::Duration },
        { "count", ScriptName::Count },
        { "switchCount", ScriptName::SwitchCount },
        { "triggerCount", ScriptName::TriggerCount },
        { "subLoopCount", ScriptName::SubLoopCount },
        { "countLimit", ScriptName::CountLimit },
        { "limit", ScriptName::Limit },
        { "triggerLimit", ScriptName::TriggerLimit },
        { "switchLimit", ScriptName::SwitchLimit },
        { "subLoopLimit", ScriptName::SubLoopLimit },
        { "repeat", ScriptName::Repeat },
        { "probability", ScriptName::Probability },
        { "childCount", ScriptName::ChildCount },
        { "lastChild", ScriptName::LastChild },
        { "parent", ScriptName::Parent },
        { "eligible", ScriptName::Eligible },
        { "traversalId", ScriptName::TraversalId },
        { "instance", ScriptName::Instance },
        { "random", ScriptName::Random },
    } };

    constexpr std::array<const char*, 2> closedLibraries     { "os", "coroutine" };
    constexpr std::array<const char*, 2> closedMathFunctions { "random", "randomseed" };
}
