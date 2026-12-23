module SequenceTree.Core:ScriptBindings;

import "Libraries/Scripting.h";
import std;

import :NodeInfo;
import :ScriptProgram;

/*
    ScriptBindings::install makes SequenceTree's node properties and playback commands available
    to Luau traversal scripts. Each node passed to a script carries its identifier in the graph.

    When the rule's main function calls playNote, ScriptBindings uses the current ScriptRun to
    find the ScriptHost handling the call. During playback, TraversalStepper records which note
    the script chose.

    ScriptBindings::install runs on the thread that compiles the rule. The functions it installs
    run on the audio thread whenever the playing script calls them, so none of them may wait for
    another thread.
*/

namespace ScriptBindings
{
    void install(ScriptProgram& program);

    void pushNode(lua_State* state, std::optional<NodeInfo::Id> nodeId) noexcept;

    std::optional<NodeInfo::Id> nodeIdAt(lua_State* state, int index) noexcept;

    constexpr int nodeTag = 1;
}
