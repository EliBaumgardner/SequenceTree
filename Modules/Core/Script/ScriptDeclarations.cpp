module;

#include <string_view>

module SequenceTree.Core;

constinit const std::string_view ScriptDeclarations::source = R"luau(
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

constinit decltype(ScriptDeclarations::names) ScriptDeclarations::names { {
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

constinit decltype(ScriptDeclarations::closedLibraries)     ScriptDeclarations::closedLibraries     { "os", "coroutine" };
constinit decltype(ScriptDeclarations::closedMathFunctions) ScriptDeclarations::closedMathFunctions { "random", "randomseed" };
