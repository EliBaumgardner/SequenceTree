#pragma once

#include "Core/Model/GraphSnapshot.h"
#include "Core/Script/RTScript.h"
#include "Core/Traversal/NodeRowSlab.h"
#include "Core/Traversal/NodeStateTable.h"
#include "Core/Traversal/ScriptRun.h"

#include <string>

/*
    What a script test runs a compiled script against: a two-node graph, the row table and state
    that a traversal would own, and the members, globals and run stack a script keeps between
    calls, so a test can call one of the script's functions directly and read what it did.

    A script body under test is wrapped in the class every traversal script must be, so a test
    writes only the members and functions it is about.
*/

constexpr int testRowCapacity = 1024;

std::string classWith(const std::string& body);

GraphSnapshot::NodeMap twoNodeGraph();

int runFirstFunction(const std::string& body);

struct ScriptFixture
{
    ScriptFixture();

    ScriptRunContext context(const RTScript& script, ScriptWrites writes, ScriptHost* host);

    GraphSnapshot::NodeMap nodes = twoNodeGraph();
    NodeRowSlab            rows  { testRowCapacity };
    NodeStateTable         nodeState;
    ScriptMembers          members {};
    ScriptGlobals          globals;
    ScriptRunStack         runs;
};
