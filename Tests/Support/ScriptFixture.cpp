module;

#include <catch2/catch_test_macros.hpp>

module SequenceTree.CoreTestSupport;

import SequenceTree.Core;
import std;

std::string scriptWith(const std::string& body)
{
    return "local Traversal = {}\n" + body + "\nreturn Traversal\n";
}

GraphSnapshot::NodeMap twoNodeGraph()
{
    GraphSnapshot::Connection connection;

    GraphSnapshot::Note note;

    GraphSnapshot::Node parent;
    GraphSnapshot::Node child;

    connection.childId = NodeInfo::Id { 2 };
    connection.duration = 500;
    note.pitch          = 60;
    note.velocity       = 100;
    parent.nodeID = NodeInfo::Id { 1 };
    child.nodeID = NodeInfo::Id { 2 };
    child.parentId = NodeInfo::Id { 1 };
    child.countLimit    = 1;

    parent.connections.push_back(connection);
    child.notes.push_back(note);

    return GraphSnapshot::NodeMap { { std::make_shared<const GraphSnapshot::Node>(parent), std::make_shared<const GraphSnapshot::Node>(child) } };
}

std::shared_ptr<ScriptProgram> compileProgram(const std::string& source)
{
    ScriptCompileResult compiled = compileTraversalScript(source);

    for (const ScriptDiagnostic& diagnostic : compiled.diagnostics) {
        UNSCOPED_INFO(diagnostic.line << ": " << diagnostic.message);
    }

    REQUIRE(compiled.succeeded());

    return compiled.program;
}

ScriptFixture::ScriptFixture()
{
    nodeState.bind(rows, 0);
}

ScriptRunContext ScriptFixture::context(ScriptProgram& program, ScriptWrites writes, ScriptHost* host)
{
    return { program, nodes, nodeState, TraversalInfo::Key {}, 0, NodeInfo::Id { 1 }, NodeStateSlot::Count,
             [] (NodeInfo::Kind) noexcept [[clang::nonblocking]] { return true; }, writes, host, 0, 0, &safepointsTaken };
}
