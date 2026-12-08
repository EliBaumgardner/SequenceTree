#include <catch2/catch_test_macros.hpp>

#include "Core/Traversal/ScriptRun.h"
#include "Core/Script/ScriptCompiler.h"
#include "Support/ScriptFixture.h"

#include <string>
#include <array>
#include <optional>

class NestedRunHost : public ScriptHost
{
public:

    explicit NestedRunHost(const ScriptRunContext& context) : nestedContext(context) {}

    int advance(int steps) noexcept override
    {
        return ScriptRun(nestedContext).call(0, {});
    }

    void playNote(const ScriptNote& note) noexcept override {}

    int noteDuration(int nodeId) noexcept override
    {
        return 0;
    }

    void logConsole (const ScriptConsoleEvent& event) noexcept override {}
    void reportFault(const ScriptFault& fault)        noexcept override {}

    ScriptRunContext nestedContext;
};

TEST_CASE("a script that never returns is stopped by the step budget", "[script]")
{
    CHECK(runFirstFunction("int value() { while 1 == 1 { } return 2; }") == -1);
}

TEST_CASE("endless recursion is stopped by the call depth", "[script]")
{
    CHECK(runFirstFunction("int value() { return value() + 1; }") == -1);
}

TEST_CASE("the compiler refuses functions that would overflow the traversal stack", "[script]")
{
    std::string manyLocals;
    std::string fittingLocals;
    std::string deepExpression = "1";

    for (int local = 0; local <= RTScript::maxLocals; ++local) {
        manyLocals += "int v" + std::to_string(local) + " = 1;\n";
    }

    for (int local = 0; local < RTScript::maxLocals; ++local) {
        fittingLocals += "int v" + std::to_string(local) + " = 1;\n";
    }

    for (int depth = 0; depth <= RTScript::maxStack; ++depth) {
        deepExpression = "1 + (" + deepExpression + ")";
    }

    CHECK_FALSE(compileTraversalScript(classWith("int value() {\n" + manyLocals + "return 1; }")).succeeded());
    CHECK_FALSE(compileTraversalScript(classWith("int value() { return " + deepExpression + "; }")).succeeded());

    CHECK(compileTraversalScript(classWith("int value() {\n" + fittingLocals + "return 1; }")).succeeded());
}

TEST_CASE("a call at the deepest point of an expression counts its arguments once toward the stack", "[script]")
{
    const std::string helper = "\nint f(int amount) { return amount; }";

    std::string fitting = "f(1)";
    std::string tooDeep = "f(1)";

    for (int depth = 0; depth < RTScript::maxStack - 1; ++depth) {
        fitting = "1 + (" + fitting + ")";
    }

    for (int depth = 0; depth < RTScript::maxStack; ++depth) {
        tooDeep = "1 + (" + tooDeep + ")";
    }

    CHECK(runFirstFunction("int value() { return " + fitting + "; }" + helper) == RTScript::maxStack);

    CHECK_FALSE(compileTraversalScript(classWith("int value() { return " + tooDeep + "; }" + helper)).succeeded());
}

TEST_CASE("a built-in call at the deepest point of an expression counts its arguments once toward the stack", "[script]")
{
    std::string fitting = "core::random(1, 0)";
    std::string tooDeep = "core::random(1, 0)";

    for (int depth = 0; depth < RTScript::maxStack - 2; ++depth) {
        fitting = "1 + (" + fitting + ")";
    }

    for (int depth = 0; depth < RTScript::maxStack - 1; ++depth) {
        tooDeep = "1 + (" + tooDeep + ")";
    }

    CHECK(compileTraversalScript("import core;\n" + classWith("int value() { return " + fitting + "; }")).succeeded());

    CHECK_FALSE(compileTraversalScript("import core;\n" + classWith("int value() { return " + tooDeep + "; }")).succeeded());
}

TEST_CASE("a return into a full stack faults instead of writing past it", "[script]")
{
    const int calleeIndex = 1;
    const int fullStack   = RTScript::maxStack * RTScript::maxCallDepth;

    const std::size_t pushCount = static_cast<std::size_t>(fullStack);

    RTScript script;

    ScriptFixture fixture;

    script.instructions.assign(pushCount, ScriptInstruction(ScriptOpcode::PushInt));
    script.instructions.push_back(ScriptInstruction(ScriptOpcode::Call, calleeIndex));
    script.instructions.push_back(ScriptInstruction(ScriptOpcode::Return));

    const int calleeEntry = static_cast<int>(script.instructions.size());

    script.instructions.push_back(ScriptInstruction(ScriptOpcode::Return));

    script.functions = { ScriptFunction {}, ScriptFunction { calleeEntry, 0, 0 } };

    ScriptRun run(fixture.context(script, ScriptWrites::Commit, nullptr));

    CHECK(run.call(0, {}) == -1);
}

TEST_CASE("a run started while every slot is taken faults, and a slot given back is used again", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith("int value() { return 7; }"));

    ScriptFixture fixture;

    REQUIRE(compiled.succeeded());

    const ScriptRunContext context = fixture.context(compiled.script, ScriptWrites::Commit, nullptr);

    std::array<std::optional<ScriptRun>, ScriptRunStack::slotCount> heldRuns;

    for (std::optional<ScriptRun>& heldRun : heldRuns) {
        heldRun.emplace(context);
    }

    CHECK(ScriptRun(context).call(0, {}) == -1);

    heldRuns.back().reset();

    CHECK(ScriptRun(context).call(0, {}) == 7);
}

TEST_CASE("a run that main's host starts while main is running gets a slot of its own", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith("Node picked;\nint seven() { return 7; }\nvoid main() { picked = advance(1); }"));

    ScriptFixture fixture;

    REQUIRE(compiled.succeeded());

    NestedRunHost host(fixture.context(compiled.script, ScriptWrites::Commit, nullptr));

    ScriptRun(fixture.context(compiled.script, ScriptWrites::Commit, &host)).call(compiled.script.mainFunction, {});

    CHECK(fixture.members[0] == 7);
}
