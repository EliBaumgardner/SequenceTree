#include <catch2/catch_test_macros.hpp>

import SequenceTree.Core;
import SequenceTree.CoreTestSupport;
import std;

class ConsoleHost : public ScriptHost
{
public:

    AdvanceResult advance(int steps) noexcept override
    {
        return NodeInfo::Id { 2 };
    }

    double noteDuration(NodeInfo::Id nodeId) noexcept override
    {
        return 0;
    }

    void playNote(const ScriptNote& note) noexcept override {}

    void logConsole(const ScriptConsoleEvent& event) noexcept override
    {
        kinds.push_back(event.kind);
        lines.emplace_back(event.text);
    }

    void reportFault(const ScriptFault& fault) noexcept override
    {
        faults.push_back(fault);
    }

    std::vector<ScriptPrintKind> kinds;
    std::vector<std::string>     lines;
    std::vector<ScriptFault>     faults;
};

TEST_CASE("print sends one line of its values joined by spaces, with a node written as its id", "[script][console]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith("function Traversal.main(self) print('pitch', 60, 0.5, true, nil, current) end\n"));

    ScriptFixture fixture;

    ConsoleHost host;

    ScriptRun(fixture.context(*program, ScriptWrites::Commit, &host)).call(program->mainRef, {});

    REQUIRE(host.lines.size() == 1);

    CHECK(host.kinds.front() == ScriptPrintKind::Line);
    CHECK(host.lines.front() == "pitch 60 0.5 true nil node #1");
}

TEST_CASE("a trial run prints nothing", "[script][console]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith("function Traversal.advance(self, numSteps) print('looking ahead') return current end\n"));

    ScriptFixture fixture;

    ConsoleHost host;

    const std::array<int, 1> arguments { 1 };

    ScriptRunContext context = fixture.context(*program, ScriptWrites::Trial, &host);

    CHECK(ScriptRun(context).call(program->advanceRef, arguments) == NodeInfo::Id { 1 });
    CHECK(host.lines.empty());
}

TEST_CASE("a call prints a fixed number of lines and then says once that it stopped printing", "[script][console]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith("function Traversal.main(self) for line = 1, 40 do print(line) end end\n"));

    ScriptFixture fixture;

    ConsoleHost host;

    ScriptRun(fixture.context(*program, ScriptWrites::Commit, &host)).call(program->mainRef, {});

    REQUIRE(host.kinds.size() == ScriptProgram::maxPrintsPerCall + 1);

    CHECK(host.lines[ScriptProgram::maxPrintsPerCall - 1] == "16");
    CHECK(host.kinds.back() == ScriptPrintKind::Throttled);
}

TEST_CASE("a fault reports its message and the function and line of each call out to main", "[script][console]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "local function inner()\n"
        "    local missing = nil\n"
        "    return missing.pitch\n"
        "end\n"
        "local function middle()\n"
        "    return inner() + 1\n"
        "end\n"
        "function Traversal.main(self)\n"
        "    middle()\n"
        "end\n"));

    ScriptFixture fixture;

    ConsoleHost host;

    ScriptRun(fixture.context(*program, ScriptWrites::Commit, &host)).call(program->mainRef, {});

    REQUIRE(host.faults.size() == 1);

    const ScriptFault& fault = host.faults.front();

    const std::string message(fault.message.data());

    REQUIRE(fault.frameCount == 3);

    CHECK(fault.kind == ScriptFaultKind::RuntimeError);
    CHECK(fault.scriptGeneration == program->generation);
    CHECK(message.find("attempt to index nil") != std::string::npos);
    CHECK(std::string(fault.frames[0].function.data()) == "inner");
    CHECK(std::string(fault.frames[1].function.data()) == "middle");
    CHECK(std::string(fault.frames[2].function.data()) == "main");
    CHECK(fault.frames[0].line == 4);
    CHECK(fault.frames[1].line == 7);
    CHECK(fault.frames[2].line == 10);
}

TEST_CASE("an error that is not text is reported in words", "[script][console]")
{
    const std::shared_ptr<ScriptProgram> tableProgram  = compileProgram(scriptWith("function Traversal.main(self) error({ code = 1 }) end\n"));
    const std::shared_ptr<ScriptProgram> numberProgram = compileProgram(scriptWith("function Traversal.main(self) error(42, 0) end\n"));

    ScriptFixture fixture;

    ConsoleHost tableHost;
    ConsoleHost numberHost;

    ScriptRun(fixture.context(*tableProgram, ScriptWrites::Commit, &tableHost)).call(tableProgram->mainRef, {});
    ScriptRun(fixture.context(*numberProgram, ScriptWrites::Commit, &numberHost)).call(numberProgram->mainRef, {});

    REQUIRE(tableHost.faults.size() == 1);
    REQUIRE(numberHost.faults.size() == 1);

    const ScriptFault& tableFault  = tableHost.faults.front();
    const ScriptFault& numberFault = numberHost.faults.front();

    const std::string tableMessage(tableFault.message.data());
    const std::string numberMessage(numberFault.message.data());

    CHECK(tableFault.kind == ScriptFaultKind::RuntimeError);
    CHECK(tableMessage.starts_with("table"));
    CHECK(numberMessage == "42");
}

TEST_CASE("a fault message cut to fit ends on a whole character", "[script][console]")
{
    const std::size_t asciiLength    = 150;
    const std::size_t characterWidth = 2;
    const std::size_t characterCount = 10;

    const std::string asciiCount     = std::to_string(asciiLength);
    const std::string characterTotal = std::to_string(characterCount);

    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith("function Traversal.main(self) error(string.rep('a', " + asciiCount + ") .. string.rep('\\195\\182', " + characterTotal + "), 0) end\n"));

    ScriptFixture fixture;

    ConsoleHost host;

    ScriptRun(fixture.context(*program, ScriptWrites::Commit, &host)).call(program->mainRef, {});

    REQUIRE(host.faults.size() == 1);

    const ScriptFault& fault = host.faults.front();

    const std::size_t messageRoom     = fault.message.size() - 1;
    const std::size_t wholeCharacters = (messageRoom - asciiLength) / characterWidth;
    const std::size_t expectedLength  = asciiLength + wholeCharacters * characterWidth;

    const std::string message(fault.message.data());

    CHECK(message.size() == expectedLength);
}

TEST_CASE("a printed line cut to fit ends on a whole character", "[script][console]")
{
    const std::size_t asciiLength    = 151;
    const std::size_t lineCapacity   = 256;
    const std::size_t characterWidth = 2;

    const std::string asciiCount = std::to_string(asciiLength);

    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith("function Traversal.main(self) print(string.rep('a', " + asciiCount + ") .. string.rep('\\195\\182', 100), 'after') end\n"));

    ScriptFixture fixture;

    ConsoleHost host;

    ScriptRun(fixture.context(*program, ScriptWrites::Commit, &host)).call(program->mainRef, {});

    REQUIRE(host.lines.size() == 1);

    const std::size_t wholeCharacters = (lineCapacity - asciiLength) / characterWidth;

    CHECK(host.lines.front().size() == asciiLength + wholeCharacters * characterWidth);
}

TEST_CASE("an error in a table.sort comparator is reported on the comparator's line, inside the function that sorted", "[script][console]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "local function comesBefore(first, second)\n"
        "    local missing = nil\n"
        "    return missing.pitch < second\n"
        "end\n"
        "function Traversal.main(self)\n"
        "    local values = { 3, 1, 2 }\n"
        "    table.sort(values, comesBefore)\n"
        "end\n"));

    ScriptFixture fixture;

    ConsoleHost host;

    ScriptRun(fixture.context(*program, ScriptWrites::Commit, &host)).call(program->mainRef, {});

    REQUIRE(host.faults.size() == 1);

    const ScriptFault& fault = host.faults.front();

    REQUIRE(fault.frameCount == 2);

    CHECK(std::string(fault.frames[0].function.data()) == "comesBefore");
    CHECK(std::string(fault.frames[1].function.data()) == "main");
    CHECK(fault.frames[0].line == 4);
    CHECK(fault.frames[1].line == 8);
}

TEST_CASE("a call stopped by its budget reports the line it stopped on", "[script][console]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "function Traversal.main(self)\n"
        "    local spins = 0\n"
        "    while true do\n"
        "        spins += 1\n"
        "    end\n"
        "end\n"));

    ScriptFixture fixture;

    ConsoleHost host;

    ScriptRun(fixture.context(*program, ScriptWrites::Commit, &host)).call(program->mainRef, {});

    REQUIRE(host.faults.size() == 1);
    REQUIRE(host.faults.front().frameCount >= 1);

    CHECK(host.faults.front().kind == ScriptFaultKind::StepBudgetExceeded);
    CHECK(host.faults.front().frames[0].line >= 4);
    CHECK(host.faults.front().frames[0].line <= 6);
}

TEST_CASE("a fault in a trial run is not reported", "[script][console]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith("function Traversal.advance(self, numSteps) while true do end end\n"));

    ScriptFixture fixture;

    ConsoleHost host;

    const std::array<int, 1> arguments { 1 };

    CHECK(ScriptRun(fixture.context(*program, ScriptWrites::Trial, &host)).call(program->advanceRef, arguments) == std::nullopt);
    CHECK(host.faults.empty());
}
