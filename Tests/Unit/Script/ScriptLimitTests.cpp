import "JuceKit/Catch2.h";
import SequenceTree.Core;
import SequenceTree.CoreTestSupport;
import std;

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
    CHECK(ScriptRun(context).call(program->advanceRef, arguments) == NodeInfo::Id { 1 });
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
    CHECK(ScriptRun(context).call(program->advanceRef, arguments) == NodeInfo::Id { 1 });
}

TEST_CASE("a library call pays for the size of its input, so one line cannot hold up the audio thread", "[script]")
{
    const std::vector<std::string> costlyLines {
        "local s = string.rep('a', 100000) string.find(s, string.rep('a', 50000) .. 'b', 1, true)",
        "local s = string.rep('a', 100000) for i = 1, 2000 do string.find(s, 'b', 1, true) end",
        "local s = string.rep('(', 20000) string.match(s, '%b()')",
        "local s = string.rep('1', 100000) for i = 1, 2000 do tonumber(s) end",
        "local s = string.rep('a', 100000) for i = 1, 2000 do local same = string.sub(s, 1, 100000) end",
        "local t = table.create(10000, 0) for i = 1, 2000 do table.find(t, 1) end",
        "local t = table.create(10000, 0) for i = 1, 2000 do table.insert(t, 1, table.remove(t, 1)) end",
        "table.move({}, 1, 1000000000, 2)"
    };

    for (const std::string& line : costlyLines) {
        const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith("function Traversal.main(self) " + line + " end\n"));

        ScriptFixture fixture;

        ScriptRun run(fixture.context(*program, ScriptWrites::Commit, nullptr));

        run.call(program->mainRef, {});

        INFO(line);

        CHECK(run.fault.kind == ScriptFaultKind::StepBudgetExceeded);
    }
}

TEST_CASE("ordinary text and table work stays far inside a call's budget", "[script]")
{
    constexpr int smallShare = ScriptProgram::safepointBudget / 8;

    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "function Traversal.main(self)\n"
        "    local words = string.split('60 62 64 65 67 69 71 72', ' ')\n"
        "    local pitches = {}\n"
        "    for _, word in words do table.insert(pitches, 1, tonumber(word)) end\n"
        "    table.sort(pitches)\n"
        "    assert(table.concat(pitches, ','):find('64,65') == 7)\n"
        "    assert(select('#', table.unpack(pitches)) == 8)\n"
        "    assert(('step 12'):match('%d+') == '12')\n"
        "end\n"));

    ScriptFixture fixture;

    ScriptRun run(fixture.context(*program, ScriptWrites::Commit, nullptr));

    run.call(program->mainRef, {});

    INFO(run.fault.message.data());

    CHECK(run.fault.kind == ScriptFaultKind::None);
    CHECK(fixture.safepointsTaken < smallShare);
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
