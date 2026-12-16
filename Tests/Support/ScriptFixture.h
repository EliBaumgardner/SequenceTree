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
    ScriptFixture supplies a small graph and the traversal state needed to call a compiled Luau
    rule directly. The scriptWith function wraps the functions under test in a traversal rule.
    ScriptFixture::context supplies the state that ScriptRun would normally receive during
    playback.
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
