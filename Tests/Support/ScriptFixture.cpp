#include "Support/ScriptFixture.h"

#include <catch2/catch_test_macros.hpp>

#include "Core/Script/ScriptCompiler.h"

std::string classWith(const std::string& body)
{
    return "class Traversal : defaultTraversal {\npublic:\n" + body + "\n};\n";
}

GraphSnapshot::NodeMap twoNodeGraph()
{
    GraphSnapshot::Connection connection;

    GraphSnapshot::Note note;

    GraphSnapshot::Node parent;
    GraphSnapshot::Node child;

    connection.childId  = 2;
    connection.duration = 500;
    note.pitch          = 60;
    note.velocity       = 100;
    parent.nodeID       = 1;
    child.nodeID        = 2;
    child.parentId      = 1;
    child.countLimit    = 1;

    parent.connections.push_back(connection);
    child.notes.push_back(note);

    return GraphSnapshot::NodeMap { { std::make_shared<const GraphSnapshot::Node>(parent), std::make_shared<const GraphSnapshot::Node>(child) } };
}

int runFirstFunction(const std::string& body)
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(body));

    ScriptFixture fixture;

    REQUIRE(compiled.succeeded());

    ScriptRun run(fixture.context(compiled.script, ScriptWrites::Commit, nullptr));

    return run.call(0, {});
}

ScriptFixture::ScriptFixture()
{
    nodeState.bind(rows, 0);
}

ScriptRunContext ScriptFixture::context(const RTScript& script, ScriptWrites writes, ScriptHost* host)
{
    return { script, nodes, nodeState, members, TraversalInfo::Key {}, 0, 1, NodeStateSlot::Count,
             [] (NodeInfo::Kind) noexcept [[clang::nonblocking]] { return true; }, writes, host, &globals, &runs };
}
