#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <vector>

import SequenceTree.Core;
import SequenceTree.CoreTestSupport;

TEST_CASE("a call that never ends is stopped by its safepoint budget", "[script]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith("function Traversal.main(self) while true do end end\n"));

    ScriptFixture fixture;

    ScriptRun run(fixture.context(*program, ScriptWrites::Commit, nullptr));

    run.call(program->mainRef, {});

    CHECK(run.fault.kind == ScriptFaultKind::StepBudgetExceeded);
    CHECK(fixture.safepointsTaken == ScriptProgram::safepointBudget);
}

TEST_CASE("endless recursion faults and the next call runs", "[script]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "local function deeper(depth) return deeper(depth + 1) + 1 end\n"
        "function Traversal.main(self) deeper(0) end\n"
        "function Traversal.advance(self, numSteps) return current end\n"));

    ScriptFixture fixture;

    const std::array<int, 1> arguments { 1 };

    const ScriptRunContext context = fixture.context(*program, ScriptWrites::Commit, nullptr);

    ScriptRun recursing(context);

    recursing.call(program->mainRef, {});

    CHECK(recursing.fault.kind != ScriptFaultKind::None);
    CHECK(ScriptRun(context).call(program->advanceRef, arguments) == 1);
}

TEST_CASE("a script whose top level keeps more memory than one call may take does not compile", "[script]")
{
    const ScriptCompileResult result = compileTraversalScript(scriptWith("local kept = string.rep('a', 300000)\n"));

    CHECK(result.program == nullptr);
    CHECK_FALSE(result.diagnostics.empty());
}

TEST_CASE("a call that takes more memory than its cap faults and the next call runs", "[script]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "function Traversal.main(self)\n"
        "    local items = table.create(100000, 0)\n"
        "end\n"
        "function Traversal.advance(self, numSteps) return current end\n"));

    ScriptFixture fixture;

    const std::array<int, 1> arguments { 1 };

    const ScriptRunContext context = fixture.context(*program, ScriptWrites::Commit, nullptr);

    ScriptRun growing(context);

    growing.call(program->mainRef, {});

    CHECK(growing.fault.kind == ScriptFaultKind::MemoryExceeded);
    CHECK(ScriptRun(context).call(program->advanceRef, arguments) == 1);
}

TEST_CASE("sorting in table.sort's own order counts against the budget", "[script]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "function Traversal.main(self)\n"
        "    local items = table.create(10000, 1)\n"
        "    table.sort(items)\n"
        "end\n"));

    ScriptFixture fixture;

    ScriptRun run(fixture.context(*program, ScriptWrites::Commit, nullptr));

    run.call(program->mainRef, {});

    CHECK(run.fault.kind == ScriptFaultKind::StepBudgetExceeded);
}
