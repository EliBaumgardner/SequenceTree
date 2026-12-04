#include <catch2/catch_test_macros.hpp>

#include "Core/Traversal/ScriptRun.h"
#include "Core/Traversal/TraversalLogic.h"
#include "Core/Script/ScriptCompiler.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

static std::string classWith(const std::string& body)
{
    return "class Traversal : defaultTraversal {\npublic:\n" + body + "\n};\n";
}

static GraphSnapshot::NodeMap twoNodeGraph()
{
    GraphSnapshot::Connection connection;
    connection.childId  = 2;
    connection.duration = 500;

    GraphSnapshot::Note note;
    note.pitch    = 60;
    note.velocity = 100;

    GraphSnapshot::Node parent;
    parent.nodeID = 1;
    parent.connections.push_back(connection);

    GraphSnapshot::Node child;
    child.nodeID     = 2;
    child.parentId   = 1;
    child.countLimit = 1;
    child.notes.push_back(note);

    return GraphSnapshot::NodeMap { { parent, child } };
}

static constexpr int testRowCapacity = 1024;

struct ScriptFixture
{
    GraphSnapshot::NodeMap nodes = twoNodeGraph();
    NodeRowSlab            rows  { testRowCapacity };
    NodeStateTable         nodeState;
    ScriptMembers          members {};
    ScriptGlobals          globals;
    ScriptRunStack         runs;

    ScriptFixture() { nodeState.bind(rows, 0); }

    ScriptRunContext context(const RTScript& script, ScriptWrites writes, ScriptHost* host)
    {
        return { script, nodes, nodeState, members, TraversalInfo::Key {}, 0, 1, NodeStateSlot::Count,
                 [] (NodeInfo::Kind) noexcept [[clang::nonblocking]] { return true; }, writes, host, &globals, &runs };
    }
};

static int runFirstFunction(const std::string& body)
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(body));

    REQUIRE(compiled.succeeded());

    ScriptFixture fixture;
    ScriptRun     run(fixture.context(compiled.script, ScriptWrites::Commit, nullptr));

    return run.call(0, {});
}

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

    std::vector<int>        advancedSteps;
    std::vector<ScriptNote> played;
};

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

    ScriptRunContext nestedContext;
};

TEST_CASE("the default script compiles to a main and leaves advance built in", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(defaultTraversalScriptSource());

    REQUIRE(compiled.succeeded());
    CHECK(compiled.script.mainFunction != -1);
    CHECK(compiled.script.advanceFunction == -1);
    CHECK(compiled.script.memberDefaults == std::vector<double> { -1 });
}

TEST_CASE("the class format from the request compiles once its member has a type", "[script]")
{
    const std::string source =
        "class Traversal : defaultTraversal {\n"
        "\n"
        "public:\n"
        "\n"
        "Node selectedNode;\n"
        "\n"
        "void main() {\n"
        "    selectedNode = advance(1);\n"
        "    int pitch      = selectedNode.pitch;\n"
        "    int duration = selectedNode.duration;\n"
        "    int velocity  = selectedNode.velocity;\n"
        "    velocity += 10;\n"
        "    playNote(selectedNode,pitch,duration, velocity);\n"
        "}\n"
        "\n"
        "Node advance(int numSteps) {\n"
        "    for child in children { if child.eligible { return child; } }\n"
        "    return none;\n"
        "}\n"
        "\n"
        "};\n";

    const ScriptCompileResult compiled = compileTraversalScript(source);

    REQUIRE(compiled.succeeded());
    CHECK(compiled.script.mainFunction == 0);
    CHECK(compiled.script.advanceFunction == 1);
}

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

    REQUIRE(compiled.succeeded());

    ScriptFixture fixture;
    RecordingHost host;
    ScriptRun     run(fixture.context(compiled.script, ScriptWrites::Commit, &host));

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

    REQUIRE(compiled.succeeded());

    ScriptFixture    fixture;
    RecordingHost    host;
    ScriptRunContext context = fixture.context(compiled.script, ScriptWrites::Commit, &host);

    context.traversalKey = { 3, 1 };

    ScriptRun run(context);

    run.call(compiled.script.mainFunction, {});

    CHECK(fixture.members[2] == 3);
    CHECK(fixture.members[3] == -1);
}

TEST_CASE("node.traversalId can only be read", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith("void main() { current.traversalId = 2; }"));

    CHECK_FALSE(compiled.succeeded());
}

TEST_CASE("a member typed by name alone is reported with the type it needs", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith("selectedNode;"));

    REQUIRE(compiled.diagnostics.size() == 1);
    CHECK(compiled.diagnostics.front().line == 3);
    CHECK(compiled.diagnostics.front().message.find("Node selectedNode;") != std::string::npos);
}

TEST_CASE("a statement without a semicolon is reported where the next one starts", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "void main() {\n"
        "    int pitch = current.pitch\n"
        "    int duration = 1;\n"
        "}\n"));

    REQUIRE(compiled.diagnostics.size() == 1);
    CHECK(compiled.diagnostics.front().line == 5);
    CHECK(compiled.script.isEmpty());
}

TEST_CASE("a script that is not a class is rejected", "[script]")
{
    CHECK_FALSE(compileTraversalScript("let a = 1; return a;").succeeded());
}

TEST_CASE("a newline does not end a statement", "[script]")
{
    CHECK(runFirstFunction("int value() { int a =\n    2;\nreturn a; }") == 2);
}

TEST_CASE("advance returns the child it chooses", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "Node advance(int numSteps) { for child in children { if child.eligible { return child; } } return none; }"));

    REQUIRE(compiled.succeeded());

    ScriptFixture fixture;
    ScriptRun     run(fixture.context(compiled.script, ScriptWrites::Commit, nullptr));

    const int arguments[] = { 1 };

    CHECK(run.call(compiled.script.advanceFunction, arguments) == 2);
}

TEST_CASE("child loops nest over any node's children", "[script]")
{
    CHECK(runFirstFunction("int value() {\n"
                           "    int seen = 0;\n"
                           "    for a in children { for b in current.children { seen += a.id * 10 + b.id; } }\n"
                           "    return seen;\n"
                           "}") == 22);
}

TEST_CASE("a script that never returns is stopped by the step budget", "[script]")
{
    CHECK(runFirstFunction("int value() { while 1 == 1 { } return 2; }") == -1);
}

TEST_CASE("endless recursion is stopped by the call depth", "[script]")
{
    CHECK(runFirstFunction("int value() { return value() + 1; }") == -1);
}

TEST_CASE("functions take parameters and return values", "[script]")
{
    CHECK(runFirstFunction("int value() { return twice(4) + twice(1); }\n"
                           "int twice(int amount) { return amount * 2; }") == 10);
}

TEST_CASE("while, break and continue steer a loop", "[script]")
{
    CHECK(runFirstFunction("int value() {\n"
                           "    int total = 0;\n"
                           "    int i = 0;\n"
                           "    while i < 10 {\n"
                           "        i += 1;\n"
                           "        if i % 2 == 0 { continue; }\n"
                           "        if i > 7 { break; }\n"
                           "        total += i;\n"
                           "    }\n"
                           "    return total;\n"
                           "}") == 16);
}

TEST_CASE("and binds tighter than or, and not applies to one operand", "[script]")
{
    CHECK(runFirstFunction("int value() { return (1 == 1 and not 0) + (0 or 0) * 10 + (not (2 < 1 or 1 > 2)) * 100; }")
          == 101);
    CHECK(runFirstFunction("int value() { return 1 or 0 and 0; }") == 1);
}

static int runShortCircuit(const std::string& expression)
{
    return runFirstFunction("int hits;\n"
                            "int value() { int result = " + expression + "; return hits * 10 + result; }\n"
                            "int bump() { hits += 1; return 1; }");
}

TEST_CASE("and skips its right side when the left is false, and or when the left is true", "[script]")
{
    CHECK(runShortCircuit("0 and bump()") == 0);
    CHECK(runShortCircuit("1 or bump()") == 1);
    CHECK(runShortCircuit("1 and bump()") == 11);
    CHECK(runShortCircuit("0 or bump()") == 11);
}

TEST_CASE("and and or give 1 or 0 whatever non-zero numbers they join", "[script]")
{
    CHECK(runFirstFunction("int value() { return 2 and 3; }") == 1);
    CHECK(runFirstFunction("int value() { return 0 or 0; }") == 0);
    CHECK(runFirstFunction("int value() { return 0.5 and 2; }") == 1);
    CHECK(runFirstFunction("int value() { return 0 or 7; }") == 1);
}

TEST_CASE("arithmetic follows precedence and a zero divisor reads 0", "[script]")
{
    CHECK(runFirstFunction("int value() { return 2 + 3 * 4 - -1; }") == 15);
    CHECK(runFirstFunction("int value() { return 7 / 0 + 7 % 0 + 1; }") == 1);
    CHECK(runFirstFunction("int value() { return -(3 - 5); }") == 2);
}

TEST_CASE("a decimal stored in an int truncates toward zero, as C does", "[script]")
{
    CHECK(runFirstFunction("int value() { int x = 7 * 0.5; return x; }") == 3);
    CHECK(runFirstFunction("int value() { int x = -2.7; return x; }") == -2);
    CHECK(runFirstFunction("int value() { int x = 10; x += 0.9; return x; }") == 10);
    CHECK(runFirstFunction("int value() { int x = 10; x -= 0.5; return x; }") == 9);
    CHECK(runFirstFunction("int value() { double d = 1.5; int x = -d * 3; return x; }") == -4);
}

TEST_CASE("arguments and return values truncate into an int", "[script]")
{
    CHECK(runFirstFunction("int value() { return half(7); }\n"
                           "int half(int n) { return n * 0.5; }") == 3);
    CHECK(runFirstFunction("int value() { return identity(2.9); }\n"
                           "int identity(int n) { return n; }") == 2);
}

TEST_CASE("an int divided by an int stays whole until a decimal joins in", "[script]")
{
    CHECK(runFirstFunction("int value() { double d = 7 / 2; int x = d * 10; return x; }") == 30);
    CHECK(runFirstFunction("int value() { int x = 7 / 2.0 * 10; return x; }") == 35);
}

TEST_CASE("a float holds float precision and a double holds double precision", "[script]")
{
    CHECK(runFirstFunction("int value() { float f = 0.1; double d = 0.1; return f == d; }") == 0);
    CHECK(runFirstFunction("int value() { double d = 0.1; return d == 0.1; }") == 1);
    CHECK(runFirstFunction("int value() { float f = 16777216; f += 1; int x = f; return x; }") == 16777216);
    CHECK(runFirstFunction("int value() { double d = 16777216; d += 1; int x = d; return x; }") == 16777217);
}

TEST_CASE("true and false count as 1 and 0 in arithmetic", "[script]")
{
    CHECK(runFirstFunction("int value() { return true + 2; }") == 3);
    CHECK(runFirstFunction("int value() { return -true; }") == -1);
    CHECK(runFirstFunction("int value() { return false * 5 + 1; }") == 1);
}

TEST_CASE("a number stored in a bool is true whenever it is not zero", "[script]")
{
    CHECK(runFirstFunction("int value() { bool b = 3; return b; }") == 1);
    CHECK(runFirstFunction("int value() { bool b = 0; return b; }") == 0);
    CHECK(runFirstFunction("int value() { bool b = -0.5; return b; }") == 1);
    CHECK(runFirstFunction("int value() { bool b = false; b += 5; return b; }") == 1);
}

TEST_CASE("bool parameters and return values convert like a bool variable", "[script]")
{
    CHECK(runFirstFunction("int value() { return isSet(-4) + isSet(0) * 10 + flip(false) * 100; }\n"
                           "bool isSet(bool n) { return n; }\n"
                           "bool flip(bool b) { return not b; }") == 101);
}

TEST_CASE("let takes bool from a comparison, and int keeps the number", "[script]")
{
    CHECK(runFirstFunction("int value() { let x = 1 < 2; x = 7; return x; }") == 1);
    CHECK(runFirstFunction("int value() { int x = 1 < 2; x = 7; return x; }") == 7);
}

TEST_CASE("a bool member starts false", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "bool seen;\n"
        "int check() { int before = seen; seen = true; return before; }"));

    REQUIRE(compiled.succeeded());
    REQUIRE(compiled.script.memberDefaults == std::vector<double> { 0 });

    ScriptFixture fixture;

    for (int expected : { 0, 1 }) {
        ScriptRun run(fixture.context(compiled.script, ScriptWrites::Commit, nullptr));
        CHECK(run.call(0, {}) == expected);
    }
}

TEST_CASE("a decimal too large for an int stores as the largest int", "[script]")
{
    CHECK(runFirstFunction("int value() { int x = 100000.0 * 100000.0; return x; }") == 2147483647);
    CHECK(runFirstFunction("int value() { int x = -100000.0 * 100000.0; return x; }") == -2147483647 - 1);
}

TEST_CASE("a decimal literal too large for a double is reported", "[script]")
{
    const std::string hugeDecimal = std::string(400, '9') + ".0";

    const ScriptCompileResult compiled = compileTraversalScript(classWith("double value() { return " + hugeDecimal + "; }"));

    REQUIRE(compiled.diagnostics.size() == 1);
    CHECK(compiled.diagnostics.front().message.find("too large") != std::string::npos);
}

TEST_CASE("a decimal written to a node property truncates", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "void main() { current.count = 5 * 0.5; current.switchCount += 1.9; }"));

    REQUIRE(compiled.succeeded());

    ScriptFixture fixture;
    ScriptRun     run(fixture.context(compiled.script, ScriptWrites::Commit, nullptr));

    run.call(compiled.script.mainFunction, {});

    CHECK(fixture.nodeState.get(NodeStateSlot::Count, 1) == 2);
    CHECK(fixture.nodeState.get(NodeStateSlot::SwitchCount, 1) == 1);
}

TEST_CASE("a comment ends at a closing slash pair or at the end of the line", "[script]")
{
    CHECK(runFirstFunction("int value() { int a = 1; // closed // int b = 2;\n// return 9;\nreturn a + b; }") == 3);
}

TEST_CASE("members keep their value between calls and start at 0 or none", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "int ticks;\n"
        "Node last;\n"
        "int tick() { ticks += 1; if last == none { last = current; } return ticks; }"));

    REQUIRE(compiled.succeeded());
    REQUIRE(compiled.script.memberDefaults == std::vector<double> { 0, -1 });

    ScriptFixture fixture;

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

    REQUIRE(compiled.succeeded());

    ScriptFixture fixture;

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

    REQUIRE(first.succeeded());
    REQUIRE(second.succeeded());

    CHECK(first.script.generation != second.script.generation);

    const GraphSnapshot::NodeMap nodes = twoNodeGraph();

    RTScript held = first.script;

    ScriptRunStack runs;

    NodeRowSlab    rows(testRowCapacity);
    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.script     = &held;
    logic.scriptRuns = &runs;

    CHECK(ScriptRun(logic.makeScriptContext(nodes, Walk::Primary, ScriptWrites::Commit, nullptr)).call(0, {}) == 1);

    held = second.script;

    CHECK(ScriptRun(logic.makeScriptContext(nodes, Walk::Primary, ScriptWrites::Commit, nullptr)).call(0, {}) == 5);
}

TEST_CASE("variables outside the class are shared by every traversal and start again on a restart", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(
        "int hits = 10;\n" + classWith("int mine = hits;\nint hit() { hits += 1; mine += 1; return hits * 100 + mine; }"));

    REQUIRE(compiled.succeeded());

    const GraphSnapshot::NodeMap nodes = twoNodeGraph();

    ScriptGlobals globals;

    ScriptRunStack runs;

    NodeRowSlab    rows(testRowCapacity);
    TraversalLogic first;
    TraversalLogic second;

    first.childSelector.nodeState.bind(rows, 0);
    second.childSelector.nodeState.bind(rows, 1);

    first.script  = &compiled.script;
    second.script = &compiled.script;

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

TEST_CASE("only variables may sit outside the class", "[script]")
{
    CHECK_FALSE(compileTraversalScript("int helper() { return 1; }\n" + classWith("")).succeeded());
    CHECK_FALSE(compileTraversalScript(classWith("") + "void main() { }\n").succeeded());
    CHECK_FALSE(compileTraversalScript("int hits;\n" + classWith("int hits;")).succeeded());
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

    REQUIRE(compiled.succeeded());

    const int arguments[] = { 1 };

    ScriptFixture fixture;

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

    REQUIRE(compiled.succeeded());

    GraphSnapshot::NodeMap chain;

    for (int id = 1; id <= chainLength; ++id) {
        GraphSnapshot::Node node;
        node.nodeID   = id;
        node.parentId = id - 1;

        chain.sortedById.push_back(node);
    }

    ScriptFixture fixture;

    fixture.nodes = chain;

    ScriptRunContext trialContext = fixture.context(compiled.script, ScriptWrites::Trial, nullptr);

    trialContext.currentNodeId = chainLength;

    ScriptRun trial(trialContext);

    CHECK(trial.call(0, {}) == -1);

    ScriptRunContext commitContext = fixture.context(compiled.script, ScriptWrites::Commit, nullptr);

    commitContext.currentNodeId = chainLength;

    ScriptRun committed(commitContext);

    CHECK(committed.call(0, {}) == 7);
    CHECK(fixture.nodeState.get(NodeStateSlot::Count, 1) == 1);
    CHECK(fixture.nodeState.get(NodeStateSlot::Count, chainLength) == 1);
}

TEST_CASE("a variable declared in a block is gone after it", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "int value() {\n"
        "    if 1 == 1 { int a = 5; }\n"
        "    return a;\n"
        "}"));

    REQUIRE(compiled.diagnostics.size() == 1);
    CHECK(compiled.diagnostics.front().line == 5);
}

TEST_CASE("malformed scripts are rejected", "[script]")
{
    for (const char* body : { "int value() { x = 1; return x; }",
                              "int value() { break; }",
                              "int value() { continue; }",
                              "int value() { for a in current { } return 0; }",
                              "int value() { int a = current; return a; }",
                              "int value() { Node n = 1; return 0; }",
                              "int value() { current.pitch = 3; return 0; }",
                              "int value() { return current.bogus; }",
                              "int value() { return current + 1; }",
                              "int value() { int a = 1; return a.count; }",
                              "int value() { return 1 $ 2; }",
                              "int value() { return 99999999999; }",
                              "int value() { return 5.5 % 2; }",
                              "int value() { Node n = 1.5; return 0; }",
                              "int value() { double d = current; return 0; }",
                              "int value() { bool b = current; return 0; }",
                              "int value() { Node n = true; return 0; }",
                              "int value() { int true = 1; return 0; }",
                              "int value() { return; }",
                              "void main() { return 1; }",
                              "void main() { playNote(current, 1, 2); }",
                              "int main() { return 0; }",
                              "Node advance() { return none; }",
                              "Node advance(int n) { return advance(1); }",
                              "Node advance(int n) { playNote(current, 1, 2, 3); return none; }",
                              "void playNote() { }",
                              "int value() { return 0; } int value() { return 1; }",
                              "Node ticks = 3;",
                              "void ticks;" }) {
        CAPTURE(body);
        CHECK_FALSE(compileTraversalScript(classWith(body)).succeeded());
    }
}

TEST_CASE("a diagnostic marks the whole offending expression", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "int value() {\n"
        "    return current.bogus;\n"
        "}"));

    REQUIRE(compiled.diagnostics.size() == 1);
    CHECK(compiled.diagnostics.front().line   == 4);
    CHECK(compiled.diagnostics.front().column == 12);
    CHECK(compiled.diagnostics.front().length == 13);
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

TEST_CASE("a name declared twice in one block is an error, and a nested block may reuse it", "[script]")
{
    const ScriptCompileResult twice     = compileTraversalScript(classWith("int value() { int x = 1; int x = 2; return x; }"));
    const ScriptCompileResult parameter = compileTraversalScript(classWith("int value(int a) { int a = 2; return a; }"));

    REQUIRE(twice.diagnostics.size() == 1);
    CHECK(twice.diagnostics.front().message == "'x' is already declared");
    CHECK_FALSE(parameter.succeeded());

    CHECK(runFirstFunction("int value() { int x = 1; if x == 1 { int x = 5; } return x; }") == 1);
}

TEST_CASE("traversal cannot be a member or an outside variable, and a local of that name hides the built-in", "[script]")
{
    const ScriptCompileResult member = compileTraversalScript(classWith("int traversal;"));
    const ScriptCompileResult global = compileTraversalScript("int traversal;\n" + classWith(""));

    REQUIRE(member.diagnostics.size() == 1);
    REQUIRE(global.diagnostics.size() == 1);
    CHECK(member.diagnostics.front().message.find("'traversal'") != std::string::npos);
    CHECK(global.diagnostics.front().message.find("'traversal'") != std::string::npos);

    CHECK(runFirstFunction("int value() { int traversal = 7; return traversal; }") == 7);
}

TEST_CASE("current, traversal and children say what they are for when misused", "[script]")
{
    const ScriptCompileResult member   = compileTraversalScript(classWith("Node current;"));
    const ScriptCompileResult moved    = compileTraversalScript(classWith("void main() { current = none; }"));
    const ScriptCompileResult bare     = compileTraversalScript(classWith("int value() { return traversal; }"));
    const ScriptCompileResult walked   = compileTraversalScript(classWith("int value() { return children; }"));
    const ScriptCompileResult property = compileTraversalScript(classWith("int value() { return current.children; }"));

    REQUIRE(member.diagnostics.size() == 1);
    REQUIRE(moved.diagnostics.size() == 1);
    REQUIRE(bare.diagnostics.size() == 1);
    REQUIRE(walked.diagnostics.size() == 1);
    REQUIRE(property.diagnostics.size() == 1);

    CHECK(member.diagnostics.front().message == "'current' is the node the walk is on and cannot be a member");
    CHECK(moved.diagnostics.front().message == "'current' is where the walk is; move it by returning a node from advance");
    CHECK(bare.diagnostics.front().message == "'traversal' needs a property, such as 'traversal.random'");
    CHECK(walked.diagnostics.front().message == "'children' can only be walked, as in 'for child in children { }'");
    CHECK(property.diagnostics.front().message == "'children' can only be walked, as in 'for child in node.children { }'");
}

TEST_CASE("advance and playNote are called from main, never from advance", "[script]")
{
    const ScriptCompileResult playing  = compileTraversalScript(classWith("Node advance(int numSteps) { playNote(current, 60, 1, 100); return none; }"));
    const ScriptCompileResult stepping = compileTraversalScript(classWith("Node advance(int numSteps) { return advance(1); }"));

    REQUIRE(playing.diagnostics.size() == 1);
    REQUIRE(stepping.diagnostics.size() == 1);

    CHECK(playing.diagnostics.front().message == "advance only chooses where the walk goes; call 'playNote' from main");
    CHECK(stepping.diagnostics.front().message == "advance only chooses where the walk goes; call 'advance' from main");
}

TEST_CASE("a function body missing its closing brace is reported once, and a variable cut off at the end still reports the class", "[script]")
{
    const std::string head = "class Traversal : defaultTraversal {\npublic:\n";

    const ScriptCompileResult unclosedBody = compileTraversalScript(head + "void main() {\n    int a = 1;\n");
    const ScriptCompileResult cutOffMember = compileTraversalScript(head + "int x");

    REQUIRE(unclosedBody.diagnostics.size() == 1);
    CHECK(unclosedBody.diagnostics.front().message == "expected '}'");

    REQUIRE(cutOffMember.diagnostics.size() == 2);
    CHECK(cutOffMember.diagnostics.back().message.find("close the class") != std::string::npos);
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

    REQUIRE(compiled.succeeded());

    ScriptFixture fixture;
    ScriptRun     run(fixture.context(compiled.script, ScriptWrites::Commit, nullptr));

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

    REQUIRE(compiled.succeeded());

    ScriptFixture firstFixture;
    ScriptFixture replayFixture;
    ScriptRun     firstRun (firstFixture.context(compiled.script, ScriptWrites::Commit, nullptr));
    ScriptRun     replayRun(replayFixture.context(compiled.script, ScriptWrites::Commit, nullptr));
    ScriptRun     pairRun  (firstFixture.context(compiled.script, ScriptWrites::Commit, nullptr));

    CHECK(firstRun.call(0, {}) == replayRun.call(0, {}));
    CHECK(pairRun.call(1, {}) == 1);
}

TEST_CASE("core functions need their import and must exist", "[script]")
{
    const ScriptCompileResult missingImport = compileTraversalScript(classWith(
        "int value() { return core::random(50, 0.5); }"));

    REQUIRE(missingImport.diagnostics.size() == 1);
    CHECK(missingImport.diagnostics.front().message.find("import core;") != std::string::npos);

    CHECK_FALSE(compileTraversalScript("import maths;\n" + classWith("int value() { return 0; }")).succeeded());
    CHECK_FALSE(compileTraversalScript("import core\n" + classWith("int value() { return 0; }")).succeeded());
    CHECK_FALSE(compileTraversalScript("import core;\n" + classWith(
        "int value() { return core::nothing(1); }")).succeeded());
    CHECK_FALSE(compileTraversalScript("import core;\n" + classWith(
        "int value() { return core::random(50); }")).succeeded());
    CHECK_FALSE(compileTraversalScript("import core;\n" + classWith(
        "int value() { return core::random; }")).succeeded());
}

TEST_CASE("The outline lists the class, its members and its functions with their lines", "[script]")
{
    const ScriptCompileResult result = compileTraversalScript(defaultTraversalScriptSource());

    REQUIRE(result.succeeded());
    CHECK(result.outline.className == "Traversal");
    REQUIRE(result.outline.entries.size() == 2);

    CHECK(result.outline.entries[0].kind == ScriptOutlineEntry::Kind::Member);
    CHECK(result.outline.entries[0].name == "selectedNode");
    CHECK(result.outline.entries[0].detail == "Node");
    CHECK(result.outline.entries[0].line == 11);

    CHECK(result.outline.entries[1].kind == ScriptOutlineEntry::Kind::Function);
    CHECK(result.outline.entries[1].name == "main()");
    CHECK(result.outline.entries[1].detail == "void");
    CHECK(result.outline.entries[1].line == 13);
}

TEST_CASE("The outline is kept when a later phase reports an error", "[script]")
{
    const ScriptCompileResult result = compileTraversalScript(classWith("    void main() {\n        undefinedName = 1;\n    }"));

    CHECK_FALSE(result.succeeded());
    CHECK(result.outline.className == "Traversal");
    REQUIRE(result.outline.entries.size() == 1);
    CHECK(result.outline.entries[0].name == "main()");
}

TEST_CASE("a return into a full stack faults instead of writing past it", "[script]")
{
    const int calleeIndex = 1;
    const int fullStack   = RTScript::maxStack * RTScript::maxCallDepth;

    const std::size_t pushCount = static_cast<std::size_t>(fullStack);

    RTScript      script;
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

    REQUIRE(compiled.succeeded());

    ScriptFixture fixture;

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

    REQUIRE(compiled.succeeded());

    ScriptFixture fixture;

    NestedRunHost host(fixture.context(compiled.script, ScriptWrites::Commit, nullptr));

    ScriptRun(fixture.context(compiled.script, ScriptWrites::Commit, &host)).call(compiled.script.mainFunction, {});

    CHECK(fixture.members[0] == 7);
}
