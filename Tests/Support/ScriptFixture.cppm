module;

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

export module SequenceTree.CoreTestSupport:ScriptFixture;

import SequenceTree.Core;

/*
    ScriptFixture supplies a small graph and the traversal state needed to call a compiled Luau
    rule directly. The scriptWith function wraps the functions under test in a traversal rule.
    ScriptFixture::context supplies the state that ScriptRun would normally receive during
    playback.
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
