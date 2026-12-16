#pragma once

#include <string_view>

/*
    scriptDeclarations describes the node properties, functions and global values available to a
    Luau traversal script. ScriptTypeChecker loads these declarations to check scripts before
    playback. The declarations must match the names and types that ScriptBindings installs when a
    script runs.
*/

constexpr std::string_view scriptDeclarations = R"luau(
declare extern type Node with
    id: number
    pitch: number
    velocity: number
    duration: number
    count: number
    switchCount: number
    triggerCount: number
    subLoopCount: number
    countLimit: number
    limit: number
    triggerLimit: number
    switchLimit: number
    subLoopLimit: number
    ["repeat"]: number
    probability: number
    childCount: number
    lastChild: Node?
    parent: Node?
    eligible: number
    traversalId: number
end

declare current: Node
declare shared: { [any]: any }
declare traversal: { id: number, instance: number, random: number }
declare core: { random: (value: number, spread: number) -> number }

declare function advance(steps: number): Node?
declare function playNote(node: Node | nil, pitch: number, duration: number, velocity: number): ()
declare function children(node: Node | nil): ((Node | nil, number) -> (number?, Node?), Node?, number)
)luau";
