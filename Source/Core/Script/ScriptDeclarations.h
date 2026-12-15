#pragma once

#include <string_view>

/*
    The types of what ScriptBindings offers a traversal script, written as a Luau definitions file
    so the compiler's type checker knows them: the properties of a node, the values a script reads
    as globals, and the functions it calls. A property is quoted where its name is a word of the
    language. It has to name exactly what ScriptBindings installs, and a test compares the two, so
    something new for a script to call is one line here beside its binding.

    The compiler loads it into the checker on every check.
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
