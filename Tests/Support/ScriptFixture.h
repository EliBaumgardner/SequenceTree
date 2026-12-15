#pragma once

#include "Core/Model/GraphSnapshot.h"
#include "Core/Script/ScriptProgram.h"
#include "Core/Traversal/Choice/NodeRowSlab.h"
#include "Core/Traversal/Choice/NodeStateTable.h"
#include "Core/Script/ScriptRun.h"

#include <cstdint>
#include <memory>
#include <string>

/*
    What a script test runs a compiled script against: a two-node graph, and the row table and
    state a traversal would own, so a test can call one of the script's functions directly, as the
    traversal it names, and read what it did.

    A script body under test is wrapped in the table every traversal script returns, so a test
    writes only the functions it is about, as Traversal.name.
*/

constexpr int testRowCapacity = 1024;

std::string scriptWith(const std::string& body);

GraphSnapshot::NodeMap twoNodeGraph();

std::shared_ptr<ScriptProgram> compileProgram(const std::string& source);

struct ScriptFixture
{
    ScriptFixture();

    ScriptRunContext context(ScriptProgram& program, ScriptWrites writes, ScriptHost* host);

    GraphSnapshot::NodeMap nodes = twoNodeGraph();
    NodeRowSlab            rows  { testRowCapacity };
    NodeStateTable         nodeState;

    std::int64_t safepointsTaken = 0;
};
