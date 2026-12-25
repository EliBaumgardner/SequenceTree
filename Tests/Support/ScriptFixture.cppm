export module SequenceTree.CoreTestSupport:ScriptFixture;

import SequenceTree.Core;
import std;

/*
    ScriptFixture gives each Luau rule test a small playback graph and independent branch
    counters. Tests can run a compiled rule directly, then inspect which changes to the voice's
    history survived a real or predicted step.
*/

export constexpr int testRowCapacity = 1024;

export std::string scriptWith(const std::string& body);

export GraphSnapshot::NodeMap twoNodeGraph();

export std::shared_ptr<ScriptProgram> compileProgram(const std::string& source);

export struct ScriptFixture
{
    ScriptFixture();

    ScriptRunContext context(ScriptProgram& program, ScriptWrites writes, ScriptHost* host);

    GraphSnapshot::NodeMap nodes = twoNodeGraph();
    NodeRowSlab            rows  { testRowCapacity };
    NodeStateTable         nodeState;

    std::int64_t safepointsTaken = 0;
};
