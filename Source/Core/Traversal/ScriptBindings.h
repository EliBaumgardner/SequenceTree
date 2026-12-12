#pragma once

#include "Core/Script/ScriptProgram.h"

#include <array>
#include <cstdint>
#include <string_view>
#include <utility>

/*
    What a traversal script can call and read beyond the Luau language: moving the walk, playing a
    note, a node's children and properties, printing to the rules window, a random spread and which
    traversal is running. A node reaches the script as its id in a tagged value, so passing nodes
    takes no memory and a table keyed by nodes plays back in the same order every time.

    Each function finds the run calling the script through the Luau state and asks that run's host
    for anything with an effect outside the script. Errors leave a function by jumping out of it, so
    none holds anything that needs cleaning up. The compiler installs them into every program it
    builds, with the environment the script reads its globals from, and takes away the clock,
    coroutines and the library's own random numbers.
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
    void install(ScriptProgram& program);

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
