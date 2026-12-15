#include <catch2/catch_test_macros.hpp>

#include "Core/Script/ScriptCompiler.h"
#include "Core/Script/ScriptBindings.h"
#include "Core/Script/ScriptDeclarations.h"
#include "Core/Script/ScriptRun.h"
#include "Support/ScriptFixture.h"

#include <algorithm>
#include <memory>
#include <set>
#include <sstream>
#include <string>

TEST_CASE("advance warns about captured writes but allows its own locals", "[script][types]")
{
    const ScriptCompileResult result = checkTraversalScript(scriptWith(
        "local count = 0\n"
        "function Traversal.advance(self)\n"
        "    local step = 1\n"
        "    step += 1\n"
        "    count += step\n"
        "    count = step\n"
        "end\n"));

    const auto captured = [](const ScriptDiagnostic& diagnostic) { return diagnostic.message.find("captured variable") != std::string::npos; };

    CHECK(result.succeeded());
    CHECK(std::ranges::count_if(result.diagnostics, captured) == 2);
}


TEST_CASE("a misspelt node property is a warning on its line, and the script still compiles", "[script][types]")
{
    const ScriptCompileResult result = compileTraversalScript(scriptWith(
        "function Traversal.main(self)\n"
        "    local node = advance(1)\n"
        "    if node == nil then return end\n"
        "    playNote(node, node.pich, node.duration, node.velocity)\n"
        "end\n"));

    const auto mentionsTypo = [] (const ScriptDiagnostic& diagnostic) { return diagnostic.message.find("pich") != std::string::npos; };

    const auto warning = std::ranges::find_if(result.diagnostics, mentionsTypo);

    REQUIRE(warning != result.diagnostics.end());

    CHECK(result.succeeded());
    CHECK(result.program != nullptr);
    CHECK(warning->severity == ScriptDiagnostic::Severity::Warning);
    CHECK(warning->line == 5);
}

TEST_CASE("the declarations give a node exactly the properties the bindings read", "[script][types]")
{
    const std::string declarations(scriptDeclarations);

    const std::size_t blockStart = declarations.find("declare extern type Node with");
    const std::size_t blockEnd   = declarations.find("\nend", blockStart);

    std::istringstream block(declarations.substr(blockStart, blockEnd - blockStart));

    std::set<std::string> declared;
    std::set<std::string> bound;

    std::string line;

    std::getline(block, line);

    while (std::getline(block, line)) {
        std::string name = line.substr(0, line.find(':'));

        std::erase_if(name, [] (char character) { return character == ' ' || character == '[' || character == ']' || character == '"'; });

        declared.insert(name);
    }

    for (const auto& [name, atom] : ScriptBindings::names) {
        if (atom != ScriptName::Instance && atom != ScriptName::Random) {
            bound.emplace(name);
        }
    }

    CHECK(declared == bound);
}

TEST_CASE("every global the declarations name is there while a script plays", "[script][types]")
{
    const std::string declarations(scriptDeclarations);

    std::istringstream lines(declarations);

    std::string line;
    std::string checks;

    while (std::getline(lines, line)) {
        const std::string declaredFunction = "declare function ";
        const std::string declaredValue    = "declare ";

        std::string name;

        if (line.starts_with(declaredFunction)) {
            name = line.substr(declaredFunction.size(), line.find('(') - declaredFunction.size());
        }
        else if (line.starts_with(declaredValue) && line.find(':') != std::string::npos && ! line.starts_with("declare extern")) {
            name = line.substr(declaredValue.size(), line.find(':') - declaredValue.size());
        }

        if (! name.empty()) {
            checks += "    if " + name + " == nil then error('" + name + "') end\n";
        }
    }

    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith("function Traversal.main(self)\n" + checks + "end\n"));

    ScriptFixture fixture;

    ScriptRun run(fixture.context(*program, ScriptWrites::Commit, nullptr));

    run.call(program->mainRef, {});

    INFO(run.fault.message.data());

    CHECK(checks.find("advance") != std::string::npos);
    CHECK(checks.find("current") != std::string::npos);
    CHECK(run.fault.kind == ScriptFaultKind::None);
}

TEST_CASE("a script that reaches for the clock, coroutines or the library's random numbers is warned where it does", "[script][types]")
{
    const ScriptCompileResult result = compileTraversalScript(scriptWith(
        "function Traversal.main(self)\n"
        "    local roll = math.random(1, 6)\n"
        "    local now = os.clock()\n"
        "    local running = coroutine.running()\n"
        "end\n"));

    const int randomLine    = 3;
    const int clockLine     = 4;
    const int coroutineLine = 5;

    std::set<int> warnedLines;

    for (const ScriptDiagnostic& diagnostic : result.diagnostics) {
        if (diagnostic.severity == ScriptDiagnostic::Severity::Warning) {
            warnedLines.insert(diagnostic.line);
        }
    }

    CHECK(result.succeeded());
    CHECK(warnedLines.contains(randomLine));
    CHECK(warnedLines.contains(clockLine));
    CHECK(warnedLines.contains(coroutineLine));
}

TEST_CASE("a condition tested twice is a warning on the repeat, and a variable kept unused is not", "[script][types]")
{
    const ScriptCompileResult result = compileTraversalScript(scriptWith(
        "function Traversal.main(self)\n"
        "    local spare = 1\n"
        "    local node = advance(1)\n"
        "    if node == nil then return end\n"
        "    if node.pitch > 60 then\n"
        "        playNote(node, node.pitch, node.duration, node.velocity)\n"
        "    elseif node.pitch > 60 then\n"
        "        playNote(node, node.pitch, node.duration, node.velocity)\n"
        "    end\n"
        "end\n"));

    const int spareLine  = 3;
    const int repeatLine = 8;

    std::set<int> warnedLines;

    for (const ScriptDiagnostic& diagnostic : result.diagnostics) {
        if (diagnostic.severity == ScriptDiagnostic::Severity::Warning) {
            warnedLines.insert(diagnostic.line);
        }
    }

    CHECK(result.succeeded());
    CHECK(warnedLines.contains(repeatLine));
    CHECK_FALSE(warnedLines.contains(spareLine));
}

TEST_CASE("code after a call that always raises an error is a warning on its line", "[script][types]")
{
    const ScriptCompileResult result = compileTraversalScript(scriptWith(
        "function Traversal.main(self)\n"
        "    local node = advance(1)\n"
        "    if node == nil then return end\n"
        "    error(\"stop here\")\n"
        "    playNote(node, node.pitch, node.duration, node.velocity)\n"
        "end\n"));

    const int unreachableLine = 6;

    std::set<int> warnedLines;

    for (const ScriptDiagnostic& diagnostic : result.diagnostics) {
        if (diagnostic.severity == ScriptDiagnostic::Severity::Warning) {
            warnedLines.insert(diagnostic.line);
        }
    }

    CHECK(result.succeeded());
    CHECK(warnedLines.contains(unreachableLine));
}
