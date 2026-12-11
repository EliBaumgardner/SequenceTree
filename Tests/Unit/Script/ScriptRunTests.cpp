#include <catch2/catch_test_macros.hpp>

#include "Core/Traversal/ScriptRun.h"
#include "Core/Traversal/TraversalLogic.h"
#include "Core/Script/ScriptCompiler.h"
#include "Support/ScriptFixture.h"

#include <vector>

class RecordingHost : public ScriptHost
{
public:

    int advance(int steps) noexcept override
    {
        advancedSteps.push_back(steps);

        return 2;
    }

    void playNote(const ScriptNote& note) noexcept override
    {
        played.push_back(note);
    }

    int noteDuration(int nodeId) noexcept override
    {
        return 480 + nodeId;
    }

    void logConsole (const ScriptConsoleEvent& event) noexcept override {}
    void reportFault(const ScriptFault& fault)        noexcept override {}

    std::vector<int>        advancedSteps;
    std::vector<ScriptNote> played;
};

TEST_CASE("main reads the node advance lands on and hands playNote its values", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "Node selectedNode;\n"
        "void main() {\n"
        "    selectedNode = advance(3);\n"
        "    int velocity = selectedNode.velocity;\n"
        "    velocity += 10;\n"
        "    playNote(selectedNode, selectedNode.pitch - 12, selectedNode.duration, velocity);\n"
        "}\n"));

    ScriptFixture fixture;

    RecordingHost host;

    REQUIRE(compiled.succeeded());

    ScriptRun run(fixture.context(compiled.script, ScriptWrites::Commit, &host));

    run.call(compiled.script.mainFunction, {});

    REQUIRE(host.played.size() == 1);

    CHECK(host.advancedSteps == std::vector<int> { 3 });
    CHECK(host.played.front().nodeId == 2);
    CHECK(host.played.front().pitch == 48);
    CHECK(host.played.front().duration == 482);
    CHECK(host.played.front().velocity == 110);
    CHECK(fixture.members[0] == 2);
}

TEST_CASE("a node reads the id of the traversal that landed on it, and none reads none", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "Node selectedNode;\n"
        "Node missing;\n"
        "int landedBy;\n"
        "int missingLandedBy;\n"
        "void main() {\n"
        "    selectedNode    = advance(1);\n"
        "    missing         = none;\n"
        "    landedBy        = selectedNode.traversalId;\n"
        "    missingLandedBy = missing.traversalId;\n"
        "}\n"));

    ScriptFixture fixture;

    RecordingHost host;

    REQUIRE(compiled.succeeded());

    ScriptRunContext context = fixture.context(compiled.script, ScriptWrites::Commit, &host);

    context.traversalKey = { 3, 1 };

    ScriptRun run(context);

    run.call(compiled.script.mainFunction, {});

    CHECK(fixture.members[2] == 3);
    CHECK(fixture.members[3] == -1);
}

TEST_CASE("advance returns the child it chooses", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "Node advance(int numSteps) { for child in children { if child.eligible { return child; } } return none; }"));

    const int arguments[] = { 1 };

    ScriptFixture fixture;

    REQUIRE(compiled.succeeded());

    ScriptRun run(fixture.context(compiled.script, ScriptWrites::Commit, nullptr));

    CHECK(run.call(compiled.script.advanceFunction, arguments) == 2);
}

TEST_CASE("a bool member starts false", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "bool seen;\n"
        "int check() { int before = seen; seen = true; return before; }"));

    ScriptFixture fixture;

    REQUIRE(compiled.succeeded());
    REQUIRE(compiled.script.memberDefaults == std::vector<double> { 0 });

    for (int expected : { 0, 1 }) {
        ScriptRun run(fixture.context(compiled.script, ScriptWrites::Commit, nullptr));

        CHECK(run.call(0, {}) == expected);
    }
}

TEST_CASE("a decimal written to a node property truncates", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "void main() { current.count = 5 * 0.5; current.switchCount += 1.9; }"));

    ScriptFixture fixture;

    REQUIRE(compiled.succeeded());

    ScriptRun run(fixture.context(compiled.script, ScriptWrites::Commit, nullptr));

    run.call(compiled.script.mainFunction, {});

    CHECK(fixture.nodeState.get(NodeStateSlot::Count, 1) == 2);
    CHECK(fixture.nodeState.get(NodeStateSlot::SwitchCount, 1) == 1);
}

TEST_CASE("members keep their value between calls and start at 0 or none", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "int ticks;\n"
        "Node last;\n"
        "int tick() { ticks += 1; if last == none { last = current; } return ticks; }"));

    ScriptFixture fixture;

    REQUIRE(compiled.succeeded());
    REQUIRE(compiled.script.memberDefaults == std::vector<double> { 0, -1 });

    fixture.members[1] = -1;

    for (int expected = 1; expected <= 3; ++expected) {
        ScriptRun run(fixture.context(compiled.script, ScriptWrites::Commit, nullptr));

        CHECK(run.call(0, {}) == expected);
    }

    CHECK(fixture.members[1] == 1);
}

TEST_CASE("members and variables outside the class start at any value", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(
        "int base = 3 * 4;\n"
        "class Traversal : defaultTraversal {\n"
        "public:\n"
        "int steps = base + 1;\n"
        "Node start = current;\n"
        "double half = steps / 2.0;\n"
        "int ticks;\n"
        "int value() { return steps; }\n"
        "};\n"
        "bool ready = base > 10;\n");

    ScriptFixture fixture;

    REQUIRE(compiled.succeeded());

    ScriptRun(fixture.context(compiled.script, ScriptWrites::Commit, nullptr)).call(compiled.script.globalInitFunction, {});
    ScriptRun(fixture.context(compiled.script, ScriptWrites::Commit, nullptr)).call(compiled.script.memberInitFunction, {});

    CHECK(fixture.globals.values[0] == 12);
    CHECK(fixture.globals.values[1] == 1);
    CHECK(fixture.members[0] == 13);
    CHECK(fixture.members[1] == 1);
    CHECK(fixture.members[2] == 6.5);
    CHECK(fixture.members[3] == 0);
}

TEST_CASE("a script compiled at the address of a freed one still starts its members again", "[script]")
{
    const ScriptCompileResult first  = compileTraversalScript(classWith("int mine = 1;\nint value() { return mine; }"));
    const ScriptCompileResult second = compileTraversalScript(classWith("int mine = 5;\nint value() { return mine; }"));

    const GraphSnapshot::NodeMap nodes = twoNodeGraph();

    ScriptRunStack runs;

    NodeRowSlab rows(testRowCapacity);

    TraversalLogic logic;

    REQUIRE(first.succeeded());
    REQUIRE(second.succeeded());

    RTScript held = first.script;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.script     = &held;
    logic.scriptRuns = &runs;

    CHECK(first.script.generation != second.script.generation);
    CHECK(ScriptRun(logic.makeScriptContext(nodes, Walk::Primary, ScriptWrites::Commit, nullptr)).call(0, {}) == 1);

    held = second.script;

    CHECK(ScriptRun(logic.makeScriptContext(nodes, Walk::Primary, ScriptWrites::Commit, nullptr)).call(0, {}) == 5);
}

TEST_CASE("variables outside the class are shared by every traversal and start again on a restart", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(
        "int hits = 10;\n" + classWith("int mine = hits;\nint hit() { hits += 1; mine += 1; return hits * 100 + mine; }"));

    const GraphSnapshot::NodeMap nodes = twoNodeGraph();

    ScriptGlobals globals;

    ScriptRunStack runs;

    NodeRowSlab rows(testRowCapacity);

    TraversalLogic first;
    TraversalLogic second;

    REQUIRE(compiled.succeeded());

    first.childSelector.nodeState.bind(rows, 0);
    second.childSelector.nodeState.bind(rows, 1);

    first.script         = &compiled.script;
    second.script        = &compiled.script;
    first.sharedGlobals  = &globals;
    second.sharedGlobals = &globals;
    first.scriptRuns     = &runs;
    second.scriptRuns    = &runs;

    CHECK(ScriptRun(first.makeScriptContext(nodes, Walk::Primary, ScriptWrites::Commit, nullptr)).call(0, {}) == 1111);
    CHECK(ScriptRun(second.makeScriptContext(nodes, Walk::Primary, ScriptWrites::Commit, nullptr)).call(0, {}) == 1212);
    CHECK(ScriptRun(first.makeScriptContext(nodes, Walk::Primary, ScriptWrites::Trial, nullptr)).call(0, {}) == 1312);
    CHECK(ScriptRun(first.makeScriptContext(nodes, Walk::Primary, ScriptWrites::Commit, nullptr)).call(0, {}) == 1312);

    globals.generation = 0;

    first.reset(1, {});

    CHECK(ScriptRun(first.makeScriptContext(nodes, Walk::Primary, ScriptWrites::Commit, nullptr)).call(0, {}) == 1111);
}

TEST_CASE("a trial run reads its own writes and leaves the traversal untouched", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "int marks;\n"
        "Node advance(int numSteps) {\n"
        "    current.count += 5;\n"
        "    marks += 1;\n"
        "    if current.count == 5 { return current.lastChild; }\n"
        "    return none;\n"
        "}"));

    const int arguments[] = { 1 };

    ScriptFixture fixture;

    REQUIRE(compiled.succeeded());

    {
        ScriptRun trial(fixture.context(compiled.script, ScriptWrites::Trial, nullptr));

        CHECK(trial.call(compiled.script.advanceFunction, arguments) == -1);
    }

    CHECK(fixture.nodeState.get(NodeStateSlot::Count, 1) == 0);
    CHECK(fixture.members[0] == 0);

    {
        ScriptRun committed(fixture.context(compiled.script, ScriptWrites::Commit, nullptr));

        committed.call(compiled.script.advanceFunction, arguments);
    }

    CHECK(fixture.nodeState.get(NodeStateSlot::Count, 1) == 5);
    CHECK(fixture.members[0] == 1);
}

TEST_CASE("a trial run that writes more nodes than its table holds faults, and a committed run does not", "[script]")
{
    constexpr int chainLength = 100;

    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "int touch() {\n"
        "    Node walker = current;\n"
        "    while walker != none {\n"
        "        walker.count += 1;\n"
        "        walker = walker.parent;\n"
        "    }\n"
        "    return 7;\n"
        "}"));

    GraphSnapshot::NodeMap chain;

    ScriptFixture fixture;

    REQUIRE(compiled.succeeded());

    for (int id = 1; id <= chainLength; ++id) {
        GraphSnapshot::Node node;

        node.nodeID   = id;
        node.parentId = id - 1;

        chain.sortedById.push_back(std::make_shared<const GraphSnapshot::Node>(node));
    }

    fixture.nodes = chain;

    ScriptRunContext trialContext  = fixture.context(compiled.script, ScriptWrites::Trial, nullptr);
    ScriptRunContext commitContext = fixture.context(compiled.script, ScriptWrites::Commit, nullptr);

    trialContext.currentNodeId  = chainLength;
    commitContext.currentNodeId = chainLength;

    ScriptRun trial(trialContext);
    ScriptRun committed(commitContext);

    CHECK(trial.call(0, {}) == -1);
    CHECK(committed.call(0, {}) == 7);
    CHECK(fixture.nodeState.get(NodeStateSlot::Count, 1) == 1);
    CHECK(fixture.nodeState.get(NodeStateSlot::Count, chainLength) == 1);
}

TEST_CASE("core::random spreads evenly within the given fraction of its value", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript("import core;\n" + classWith(
        "int value() {\n"
        "    int outside = 0;\n"
        "    int low     = 0;\n"
        "    int high    = 0;\n"
        "    int draw    = 0;\n"
        "    while draw < 250 {\n"
        "        float sample = core::random(50, 0.5);\n"
        "        if sample < 25 or sample >= 75 { outside += 1; }\n"
        "        if sample < 31.25 { low += 1; }\n"
        "        if sample >= 68.75 { high += 1; }\n"
        "        draw += 1;\n"
        "    }\n"
        "    return outside * 1000000 + low * 1000 + high;\n"
        "}"));

    ScriptFixture fixture;

    REQUIRE(compiled.succeeded());

    ScriptRun run(fixture.context(compiled.script, ScriptWrites::Commit, nullptr));

    const int tally = run.call(0, {});

    CHECK(tally / 1000000 == 0);
    CHECK(tally / 1000 % 1000 > 0);
    CHECK(tally % 1000 > 0);
}

TEST_CASE("core::random gives a new value per draw and the same values for the same step", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript("import core;\n" + classWith(
        "int value() { return core::random(1000000, 0.5); }\n"
        "int differs() { double a = core::random(1000000, 0.5); double b = core::random(1000000, 0.5); "
        "return a != b; }"));

    ScriptFixture firstFixture;
    ScriptFixture replayFixture;

    REQUIRE(compiled.succeeded());

    ScriptRun firstRun(firstFixture.context(compiled.script, ScriptWrites::Commit, nullptr));
    ScriptRun replayRun(replayFixture.context(compiled.script, ScriptWrites::Commit, nullptr));
    ScriptRun pairRun(firstFixture.context(compiled.script, ScriptWrites::Commit, nullptr));

    CHECK(firstRun.call(0, {}) == replayRun.call(0, {}));
    CHECK(pairRun.call(1, {}) == 1);
}
