export module SequenceTree.Core:ScriptDeclarations;

import std;

/*
    ScriptDeclarations describes the node properties and functions a Luau traversal rule can use.
    The editor checks scripts against these declarations. The runtime uses the same property names
    and library restrictions so a rule sees the interface the editor checked.
*/

export enum class ScriptName : std::int16_t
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

export struct ScriptDeclarations
{
    static const std::string_view source;

    static const std::array<std::pair<std::string_view, ScriptName>, 22> names;

    static const std::array<const char*, 2> closedLibraries;
    static const std::array<const char*, 2> closedMathFunctions;
};
