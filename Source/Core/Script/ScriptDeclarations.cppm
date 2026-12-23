export module SequenceTree.Core:ScriptDeclarations;

import std;

/*
    ScriptDeclarations describes the Luau environment available to traversal scripts.
    ScriptTypeChecker loads the Luau definitions before playback. ScriptBindings matches
    property names to ScriptName values when a script runs.

    Both use the same lists of disabled libraries and math functions so the checker can
    flag calls that would be unavailable during playback.

    Its contents never change while the program runs, so any thread may read them.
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
