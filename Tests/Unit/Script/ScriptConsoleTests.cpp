#include <catch2/catch_test_macros.hpp>

#include "Core/Script/ScriptCompiler.h"
#include "Core/Traversal/ScriptRun.h"
#include "Support/ScriptFixture.h"

#include <cstddef>
#include <vector>

class ConsoleHost : public ScriptHost
{
public:

    int advance(int steps) noexcept override
    {
        return 2;
    }

    int noteDuration(int nodeId) noexcept override
    {
        return 0;
    }

    void playNote(const ScriptNote& note) noexcept override {}

    void logConsole(const ScriptConsoleEvent& event) noexcept override
    {
        events.push_back(event);
    }

    void reportFault(const ScriptFault& fault) noexcept override
    {
        faults.push_back(fault);
    }

    std::vector<ScriptConsoleEvent> events;
    std::vector<ScriptFault>        faults;
};

static int lineOf(const RTScript& script, int programCounter)
{
    const std::size_t instructionIndex = static_cast<std::size_t>(programCounter);

    return script.debugInfo->instructionLines.at(instructionIndex);
}

TEST_CASE("print sends each piece to the host and ends the line, with its text in the debug table", "[script][console]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "Node selectedNode;\n"
        "void main() {\n"
        "    selectedNode = advance(1);\n"
        "    print(\"pitch\", 7, 2.5, true, selectedNode, \"pitch\");\n"
        "}\n"));

    ScriptFixture fixture;

    ConsoleHost host;

    REQUIRE(compiled.succeeded());
    REQUIRE(compiled.script.debugInfo != nullptr);

    ScriptRun run(fixture.context(compiled.script, ScriptWrites::Commit, &host));

    run.call(compiled.script.mainFunction, {});

    REQUIRE(host.events.size() == 7);

    CHECK(host.events[0].kind == ScriptPrintKind::Text);
    CHECK(host.events[0].intValue == 0);
    CHECK(host.events[1].kind == ScriptPrintKind::Int);
    CHECK(host.events[1].intValue == 7);
    CHECK(host.events[2].kind == ScriptPrintKind::Real);
    CHECK(host.events[2].realValue == 2.5);
    CHECK(host.events[3].kind == ScriptPrintKind::Bool);
    CHECK(host.events[3].intValue == 1);
    CHECK(host.events[4].kind == ScriptPrintKind::Node);
    CHECK(host.events[4].intValue == 2);
    CHECK(host.events[5].kind == ScriptPrintKind::Text);
    CHECK(host.events[5].intValue == 0);
    CHECK(host.events[6].kind == ScriptPrintKind::LineEnd);
    CHECK(host.events[6].scriptGeneration == compiled.script.generation);
    CHECK(compiled.script.debugInfo->stringLiterals == std::vector<std::string> { "pitch" });
}

TEST_CASE("quoted text keeps its escapes worked out", "[script][console]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "void main() {\n"
        "    print(\"a\\tb\\\"c\\\\d\\ne\");\n"
        "}\n"));

    REQUIRE(compiled.succeeded());

    CHECK(compiled.script.debugInfo->stringLiterals == std::vector<std::string> { "a\tb\"c\\d\ne" });
}

TEST_CASE("a trial run prints nothing and leaves its stack as it found it", "[script][console]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "int value() {\n"
        "    print(\"inside\", 3);\n"
        "    return 9;\n"
        "}\n"));

    ScriptFixture fixture;

    ConsoleHost host;

    REQUIRE(compiled.succeeded());

    ScriptRun run(fixture.context(compiled.script, ScriptWrites::Trial, &host));

    CHECK(run.call(0, {}) == 9);
    CHECK(host.events.empty());
}

TEST_CASE("a run prints a fixed number of lines and then says once that it stopped printing", "[script][console]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "int value() {\n"
        "    int count = 0;\n"
        "    while count < 40 {\n"
        "        print(count);\n"
        "        count += 1;\n"
        "    }\n"
        "    return count;\n"
        "}\n"));

    ScriptFixture fixture;

    ConsoleHost host;

    int lineEnds  = 0;
    int throttles = 0;

    REQUIRE(compiled.succeeded());

    ScriptRun run(fixture.context(compiled.script, ScriptWrites::Commit, &host));

    CHECK(run.call(0, {}) == 40);

    for (const ScriptConsoleEvent& event : host.events) {
        if (event.kind == ScriptPrintKind::LineEnd) {
            ++lineEnds;
        }

        if (event.kind == ScriptPrintKind::Throttled) {
            ++throttles;
        }
    }

    CHECK(lineEnds == RTScript::maxPrintsPerCall);
    CHECK(throttles == 1);
    CHECK(host.events.back().kind == ScriptPrintKind::Throttled);
}

TEST_CASE("print is checked like any other statement", "[script][console]")
{
    const ScriptCompileResult unclosed   = compileTraversalScript(classWith("void main() { print(\"open); }\n"));
    const ScriptCompileResult textValue  = compileTraversalScript(classWith("void main() { int value = \"seven\"; }\n"));
    const ScriptCompileResult voidValue  = compileTraversalScript(classWith("void nothing() { }\nvoid main() { print(nothing()); }\n"));
    const ScriptCompileResult redefined  = compileTraversalScript(classWith("void print() { }\n"));
    const ScriptCompileResult emptyPrint = compileTraversalScript(classWith("void main() { print(); }\n"));

    REQUIRE_FALSE(unclosed.succeeded());
    REQUIRE_FALSE(textValue.succeeded());
    REQUIRE_FALSE(voidValue.succeeded());
    REQUIRE_FALSE(redefined.succeeded());

    CHECK(unclosed.diagnostics.front().message.find("closing") != std::string::npos);
    CHECK(textValue.diagnostics.front().message.find("only be printed") != std::string::npos);
    CHECK(voidValue.diagnostics.front().message.find("no value to print") != std::string::npos);
    CHECK(redefined.diagnostics.front().message.find("built in") != std::string::npos);
    CHECK(emptyPrint.succeeded());
}

TEST_CASE("the debug table names each function and the line each instruction came from", "[script][console]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "int counter = 4;\n"
        "int helper() {\n"
        "    return 2;\n"
        "}\n"
        "void main() {\n"
        "    print(helper());\n"
        "}\n"));

    REQUIRE(compiled.succeeded());

    const RTScript::DebugInfo& debugInfo = *compiled.script.debugInfo;

    const std::size_t mainIndex  = static_cast<std::size_t>(compiled.script.mainFunction);
    const std::size_t mainEntry  = static_cast<std::size_t>(compiled.script.functions[mainIndex].entry);
    const std::size_t lastIndex  = debugInfo.functionNames.size() - 1;

    REQUIRE(debugInfo.functionNames.size() == compiled.script.functions.size());
    REQUIRE(debugInfo.instructionLines.size() == compiled.script.instructions.size());

    CHECK(debugInfo.functionNames[0] == "helper");
    CHECK(debugInfo.functionNames[mainIndex] == "main");
    CHECK(debugInfo.functionNames[lastIndex] == "starting values");
    CHECK(debugInfo.functionEntries[mainIndex] == compiled.script.functions[mainIndex].entry);
    CHECK(debugInfo.instructionLines[mainEntry] == 8);
}

TEST_CASE("a script stopped by its step budget reports the fault and the line it was on", "[script][console]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "void main() {\n"
        "    int count = 0;\n"
        "    while true {\n"
        "        count += 1;\n"
        "    }\n"
        "}\n"));

    ScriptFixture fixture;

    ConsoleHost host;

    REQUIRE(compiled.succeeded());

    ScriptRun run(fixture.context(compiled.script, ScriptWrites::Commit, &host));

    CHECK(run.call(compiled.script.mainFunction, {}) == -1);

    REQUIRE(host.faults.size() == 1);

    const ScriptFault& fault = host.faults.front();

    const int faultLine = lineOf(compiled.script, fault.callStack[0]);

    CHECK(fault.kind == ScriptFaultKind::StepBudgetExceeded);
    CHECK(fault.scriptGeneration == compiled.script.generation);
    CHECK(fault.callDepth == 1);
    CHECK(fault.nodeId == 1);
    CHECK(faultLine >= 5);
    CHECK(faultLine <= 6);
}

TEST_CASE("endless recursion reports the call depth fault with every caller's line, out to main", "[script][console]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "int deeper(int depth) {\n"
        "    return deeper(depth + 1);\n"
        "}\n"
        "void main() {\n"
        "    int reached = deeper(0);\n"
        "}\n"));

    ScriptFixture fixture;

    ConsoleHost host;

    REQUIRE(compiled.succeeded());

    ScriptRun run(fixture.context(compiled.script, ScriptWrites::Commit, &host));

    run.call(compiled.script.mainFunction, {});

    REQUIRE(host.faults.size() == 1);

    const ScriptFault& fault = host.faults.front();

    const int lastCaller = fault.callDepth - 1;

    CHECK(fault.kind == ScriptFaultKind::CallDepthExceeded);
    CHECK(fault.callDepth == RTScript::maxCallDepth);
    CHECK(lineOf(compiled.script, fault.callStack[0]) == 4);
    CHECK(lineOf(compiled.script, fault.callStack[1]) == 4);
    CHECK(lineOf(compiled.script, fault.callStack[static_cast<std::size_t>(lastCaller)]) == 7);
}

TEST_CASE("a fault in a trial run is not reported", "[script][console]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "int value() {\n"
        "    while true { }\n"
        "    return 1;\n"
        "}\n"));

    ScriptFixture fixture;

    ConsoleHost host;

    REQUIRE(compiled.succeeded());

    ScriptRun run(fixture.context(compiled.script, ScriptWrites::Trial, &host));

    CHECK(run.call(0, {}) == -1);
    CHECK(host.faults.empty());
}
