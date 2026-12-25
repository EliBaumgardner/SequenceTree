module SequenceTree.Core:ScriptBindings;

import "Libraries/Scripting.h";
import std;

import :NodeInfo;
import :ScriptProgram;

/*
    ScriptBindings lets a Luau rule inspect the graph and direct a voice through it. The bindings
    show the rule which branches the voice can take from its current node and translate the
    returned node into a destination for playback. The rule can request a different pitch for that
    step without changing the note other voices read.
*/

namespace ScriptBindings
{
    void install(ScriptProgram& program);

    void pushNode(lua_State* state, std::optional<NodeInfo::Id> nodeId) noexcept;

    std::optional<NodeInfo::Id> nodeIdAt(lua_State* state, int index) noexcept;

    constexpr int nodeTag = 1;
}
