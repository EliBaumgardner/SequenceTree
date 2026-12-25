import "JuceKit/StandardMacros.h";
import "JuceKit/Catch2.h";
import SequenceTree.Core;
import SequenceTree.CoreTestSupport;
import std;

class RecordingHost : public ScriptHost
{
public:

    AdvanceResult advance(int steps) noexcept override
    {
        const std::array<int, 1> arguments { steps };

        std::optional<NodeInfo::Id> reachedId;

        advancedSteps.push_back(steps);

        if (! nestedContext.has_value()) {
            return NodeInfo::Id { 2 };
        }

        reachedId = ScriptRun(*nestedContext).call(nestedContext->program.advanceRef, arguments);

        if (! reachedId.has_value()) {
            return TraversalEnded {};
        }

        return *reachedId;
    }

    void playNote(const ScriptNote& note) noexcept override
    {
        played.push_back(note);
    }

    double noteDuration(NodeInfo::Id nodeId) noexcept override
    {
        return 480 + std::to_underlying(nodeId);
    }

    void logConsole (const ScriptConsoleEvent& event) noexcept override {}
    void reportFault(const ScriptFault& fault)        noexcept override {}

    std::optional<ScriptRunContext> nestedContext;

    std::vector<int>        advancedSteps;
    std::vector<ScriptNote> played;
};

TEST_CASE("scripts cannot inspect the runner or replace host metatables", "[script]")
{
    const auto program = compileProgram(scriptWith(
        "function Traversal.main(self)\n"
        "    assert(debug.info == nil and type(debug.traceback()) == 'string')\n"
        "    assert(getmetatable(current) == false and getmetatable(traversal) == false)\n"
        "end\n"));

    ScriptFixture fixture;

    ScriptRun run(fixture.context(*program, ScriptWrites::Commit, nullptr));

    run.call(program->mainRef, {});

    CHECK(run.fault.kind == ScriptFaultKind::None);
}

TEST_CASE("two live script runs dispatch to the host of the call in progress", "[script]")
{
    const auto program = compileProgram(scriptWith("function Traversal.main(self) advance(1) end"));

    ScriptFixture fixture;

    RecordingHost first;
    RecordingHost second;

    ScriptRun one(fixture.context(*program, ScriptWrites::Commit, &first));
    ScriptRun two(fixture.context(*program, ScriptWrites::Commit, &second));

    one.call(program->mainRef, {});

    CHECK(first.advancedSteps.size() == 1);
    CHECK(second.advancedSteps.empty());

    two.call(program->mainRef, {});

    CHECK(second.advancedSteps.size() == 1);
}

TEST_CASE("nested advances spend one shared step budget", "[script]")
{
    const auto program = compileProgram(scriptWith(
        "function Traversal.advance(self, steps) while true do end end\n"
        "function Traversal.main(self) for i = 1, 200 do advance(1) end end\n"));

    ScriptFixture fixture;
    RecordingHost host;

    host.nestedContext.emplace(fixture.context(*program, ScriptWrites::Commit, nullptr));

    ScriptRun run(fixture.context(*program, ScriptWrites::Commit, &host));

    run.call(program->mainRef, {});

    CHECK(run.fault.kind == ScriptFaultKind::StepBudgetExceeded);
    CHECK(fixture.safepointsTaken == ScriptProgram::safepointBudget);
    CHECK(host.advancedSteps.size() == 1);
}

TEST_CASE("main reads the node advance lands on and hands playNote its values", "[script]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "function Traversal.main(self)\n"
        "    self.selectedNode = advance(3)\n"
        "    local node = self.selectedNode\n"
        "    playNote(node, node.pitch - 12, node.duration, node.velocity + 10)\n"
        "end\n"));

    ScriptFixture fixture;

    RecordingHost host;

    ScriptRun(fixture.context(*program, ScriptWrites::Commit, &host)).call(program->mainRef, {});

    REQUIRE(host.played.size() == 1);

    CHECK(host.advancedSteps == std::vector<int> { 3 });
    CHECK(host.played.front().nodeId == NodeInfo::Id { 2 });
    CHECK(host.played.front().pitch == 48);
    CHECK(host.played.front().duration == 482);
    CHECK(host.played.front().velocity == 110);
}

TEST_CASE("a node reads its traversal, its parent and its counts, and a root's parent is nil", "[script]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "function Traversal.main(self)\n"
        "    local root = current\n"
        "    local rootless = root.parent == nil\n"
        "    local child = advance(1)\n"
        "    child.count += 2\n"
        "    if child.parent == root and child == current and rootless then\n"
        "        playNote(child, child.traversalId, child.count, root.childCount)\n"
        "    end\n"
        "end\n"));

    ScriptFixture fixture;

    RecordingHost host;

    ScriptRunContext context = fixture.context(*program, ScriptWrites::Commit, &host);

    context.traversalKey.typeId = 7;

    ScriptRun(context).call(program->mainRef, {});

    REQUIRE(host.played.size() == 1);

    CHECK(host.played.front().pitch == 7);
    CHECK(host.played.front().duration == 2);
    CHECK(host.played.front().velocity == 1);
    CHECK(fixture.nodeState.get(NodeStateSlot::Count, NodeInfo::Id { 2 }) == 2);
}

TEST_CASE("advance returns the child it chooses", "[script]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "function Traversal.advance(self, numSteps)\n"
        "    for _, child in children(current) do\n"
        "        if child ~= nil then return child end\n"
        "    end\n"
        "    return nil\n"
        "end\n"));

    ScriptFixture fixture;

    const std::array<int, 1> arguments { 1 };

    CHECK(ScriptRun(fixture.context(*program, ScriptWrites::Commit, nullptr)).call(program->advanceRef, arguments) == NodeInfo::Id { 2 });
}

TEST_CASE("self keeps its values between calls, and starting the traversal runs init on a fresh table", "[script]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "function Traversal.init(self) self.steps = 10 end\n"
        "function Traversal.main(self)\n"
        "    self.steps += 1\n"
        "    playNote(current, self.steps, 100, 100)\n"
        "end\n"));

    ScriptFixture fixture;

    RecordingHost host;

    const ScriptRunContext context = fixture.context(*program, ScriptWrites::Commit, &host);

    ScriptRun(context).start(ScriptTable::Traversal);
    ScriptRun(context).call(program->mainRef, {});
    ScriptRun(context).call(program->mainRef, {});
    ScriptRun(context).start(ScriptTable::Traversal);
    ScriptRun(context).call(program->mainRef, {});

    REQUIRE(host.played.size() == 3);

    CHECK(host.played[0].pitch == 11);
    CHECK(host.played[1].pitch == 12);
    CHECK(host.played[2].pitch == 11);
}

TEST_CASE("shared is one table for the traversals of a pool, set up by initShared, while self is each traversal's own", "[script]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "function Traversal.initShared(shared) shared.total = 0 end\n"
        "function Traversal.init(self) self.mine = 0 end\n"
        "function Traversal.main(self)\n"
        "    shared.total += 1\n"
        "    self.mine += 1\n"
        "    playNote(current, shared.total, self.mine, 100)\n"
        "end\n"));

    ScriptFixture fixture;

    RecordingHost host;

    ScriptRunContext first  = fixture.context(*program, ScriptWrites::Commit, &host);
    ScriptRunContext second = fixture.context(*program, ScriptWrites::Commit, &host);

    second.traversalSlot = 1;

    ScriptRun(first).start(ScriptTable::Shared);
    ScriptRun(first).start(ScriptTable::Traversal);
    ScriptRun(second).start(ScriptTable::Traversal);

    ScriptRun(first).call(program->mainRef, {});
    ScriptRun(second).call(program->mainRef, {});
    ScriptRun(second).call(program->mainRef, {});

    REQUIRE(host.played.size() == 3);

    CHECK(host.played[2].pitch == 3);
    CHECK(host.played[2].duration == 2);
    CHECK(host.played[0].duration == 1);
}

TEST_CASE("a trial run reads its own count changes and leaves self, shared and the node counts as they were", "[script]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "function Traversal.initShared(shared) shared.moves = 0 end\n"
        "function Traversal.init(self) self.moves = 0 end\n"
        "function Traversal.advance(self, numSteps)\n"
        "    self.moves += 1\n"
        "    shared.moves += 1\n"
        "    current.count += 5\n"
        "    if current.count == 5 then\n"
        "        for _, child in children(current) do return child end\n"
        "    end\n"
        "    return nil\n"
        "end\n"
        "function Traversal.main(self)\n"
        "    playNote(current, self.moves, shared.moves, current.count)\n"
        "end\n"));

    ScriptFixture fixture;

    RecordingHost host;

    const std::array<int, 1> arguments { 1 };

    const ScriptRunContext commitContext = fixture.context(*program, ScriptWrites::Commit, &host);
    const ScriptRunContext trialContext  = fixture.context(*program, ScriptWrites::Trial, nullptr);

    ScriptRun(commitContext).start(ScriptTable::Shared);
    ScriptRun(commitContext).start(ScriptTable::Traversal);

    CHECK(ScriptRun(trialContext).call(program->advanceRef, arguments) == NodeInfo::Id { 2 });

    ScriptRun(commitContext).call(program->mainRef, {});

    REQUIRE(host.played.size() == 1);

    CHECK(host.played.front().pitch == 0);
    CHECK(host.played.front().duration == 0);
    CHECK(host.played.front().velocity == 0);
    CHECK(fixture.nodeState.get(NodeStateSlot::Count, NodeInfo::Id { 1 }) == 0);
}

TEST_CASE("a trial run leaves the tables inside self and shared as they were, and two names for one table stay one table", "[script]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "function Traversal.initShared(shared) shared.log = {} end\n"
        "function Traversal.init(self)\n"
        "    self.log = {}\n"
        "    self.sameLog = self.log\n"
        "    self.sharedLog = shared.log\n"
        "end\n"
        "function Traversal.advance(self, numSteps)\n"
        "    table.insert(self.log, 1)\n"
        "    table.insert(shared.log, 1)\n"
        "    if self.sameLog ~= self.log or self.sharedLog ~= shared.log then return nil end\n"
        "    for _, child in children(current) do return child end\n"
        "    return nil\n"
        "end\n"
        "function Traversal.main(self)\n"
        "    playNote(current, #self.log, #shared.log, #self.sameLog)\n"
        "end\n"));

    ScriptFixture fixture;

    RecordingHost host;

    const std::array<int, 1> arguments { 1 };

    const ScriptRunContext commitContext = fixture.context(*program, ScriptWrites::Commit, &host);
    const ScriptRunContext trialContext  = fixture.context(*program, ScriptWrites::Trial, nullptr);

    ScriptRun(commitContext).start(ScriptTable::Shared);
    ScriptRun(commitContext).start(ScriptTable::Traversal);

    CHECK(ScriptRun(trialContext).call(program->advanceRef, arguments) == NodeInfo::Id { 2 });

    ScriptRun(commitContext).call(program->mainRef, {});

    REQUIRE(host.played.size() == 1);

    CHECK(host.played.front().pitch == 0);
    CHECK(host.played.front().duration == 0);
    CHECK(host.played.front().velocity == 0);
}

TEST_CASE("a look-ahead that spends a child's trigger count no longer finds that child among the children", "[script]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "function Traversal.advance(self, numSteps)\n"
        "    for _, child in children(current) do child.triggerCount = child.triggerLimit end\n"
        "    for _, child in children(current) do return child end\n"
        "    return nil\n"
        "end\n"));

    ScriptFixture fixture;

    fixture.nodes = triggerLimitShape();

    const std::array<int, 1> arguments { 1 };

    const ScriptRunContext trialContext = fixture.context(*program, ScriptWrites::Trial, nullptr);

    CHECK(ScriptRun(trialContext).call(program->advanceRef, arguments) == std::nullopt);
    CHECK(fixture.nodeState.get(NodeStateSlot::Trigger, NodeInfo::Id { 2 }) == 0);
}

TEST_CASE("a trial run that changes more counts than its log holds faults, and a committed run does not", "[script]")
{
    constexpr int chainLength = 100;

    constexpr NodeInfo::Id lastNodeId { chainLength };

    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "function Traversal.advance(self, numSteps)\n"
        "    local walker = current\n"
        "    while walker ~= nil do\n"
        "        walker.count += 1\n"
        "        walker = walker.parent\n"
        "    end\n"
        "    return current\n"
        "end\n"));

    GraphSnapshot::NodeMap chain;

    ScriptFixture fixture;

    const std::array<int, 1> arguments { 1 };

    for (int id = 1; id <= chainLength; ++id) {
        GraphSnapshot::Node node;

        node.nodeID   = NodeInfo::Id { id };
        node.parentId = NodeInfo::Id { id - 1 };

        chain.sortedById.push_back(std::make_shared<const GraphSnapshot::Node>(node));
    }

    fixture.nodes = chain;

    ScriptRunContext trialContext  = fixture.context(*program, ScriptWrites::Trial, nullptr);
    ScriptRunContext commitContext = fixture.context(*program, ScriptWrites::Commit, nullptr);

    trialContext.currentNodeId  = lastNodeId;
    commitContext.currentNodeId = lastNodeId;

    CHECK(ScriptRun(trialContext).call(program->advanceRef, arguments) == std::nullopt);
    CHECK(ScriptRun(commitContext).call(program->advanceRef, arguments) == lastNodeId);
    CHECK(fixture.nodeState.get(NodeStateSlot::Count, NodeInfo::Id { 1 }) == 1);
    CHECK(fixture.nodeState.get(NodeStateSlot::Count, lastNodeId) == 1);
}

TEST_CASE("a script cannot set a global while it plays", "[script]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith("function Traversal.main(self) leftover = 1 end\n"));

    ScriptFixture fixture;

    ScriptRun run(fixture.context(*program, ScriptWrites::Commit, nullptr));

    run.call(program->mainRef, {});

    CHECK(run.fault.kind == ScriptFaultKind::RuntimeError);
}

TEST_CASE("a run the host starts while main runs keeps its own tables, and main's are back when it returns", "[script]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "function Traversal.advance(self, numSteps)\n"
        "    self.mark = 99\n"
        "    shared.mark = 99\n"
        "    for _, child in children(current) do return child end\n"
        "    return nil\n"
        "end\n"
        "function Traversal.main(self)\n"
        "    self.mark = 1\n"
        "    shared.mark = 2\n"
        "    local landed = advance(1)\n"
        "    playNote(landed, self.mark, shared.mark, current.id)\n"
        "end\n"));

    ScriptFixture fixture;

    RecordingHost host;

    ScriptRunContext nested = fixture.context(*program, ScriptWrites::Commit, nullptr);

    nested.traversalSlot = 1;
    nested.sharedSlot    = 1;

    host.nestedContext.emplace(nested);

    ScriptRun(fixture.context(*program, ScriptWrites::Commit, &host)).call(program->mainRef, {});

    REQUIRE(host.played.size() == 1);

    CHECK(host.played.front().nodeId == NodeInfo::Id { 2 });
    CHECK(host.played.front().pitch == 1);
    CHECK(host.played.front().duration == 2);
    CHECK(host.played.front().velocity == 2);
}

TEST_CASE("core.random spreads evenly within the given fraction of its value", "[script]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "function Traversal.main(self)\n"
        "    local outside, low, high = 0, 0, 0\n"
        "    for draw = 1, 250 do\n"
        "        local sample = core.random(50, 0.5)\n"
        "        if sample < 25 or sample >= 75 then outside += 1 end\n"
        "        if sample < 31.25 then low += 1 end\n"
        "        if sample >= 68.75 then high += 1 end\n"
        "    end\n"
        "    playNote(current, outside, low, high)\n"
        "end\n"));

    ScriptFixture fixture;

    RecordingHost host;

    ScriptRun(fixture.context(*program, ScriptWrites::Commit, &host)).call(program->mainRef, {});

    REQUIRE(host.played.size() == 1);

    CHECK(host.played.front().pitch == 0);
    CHECK(host.played.front().duration > 0);
    CHECK(host.played.front().velocity > 0);
}

TEST_CASE("core.random gives a new value per draw and the same values for the same step", "[script]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(scriptWith(
        "function Traversal.main(self)\n"
        "    local first = core.random(1000000, 0.5)\n"
        "    local second = core.random(1000000, 0.5)\n"
        "    playNote(current, first, second, 0)\n"
        "end\n"));

    ScriptFixture fixture;

    RecordingHost host;

    const ScriptRunContext context = fixture.context(*program, ScriptWrites::Commit, &host);

    ScriptRun(context).call(program->mainRef, {});
    ScriptRun(context).call(program->mainRef, {});

    REQUIRE(host.played.size() == 2);

    CHECK(host.played[0].pitch != host.played[0].duration);
    CHECK(host.played[0].pitch == host.played[1].pitch);
    CHECK(host.played[0].duration == host.played[1].duration);
}

TEST_CASE("a table keyed by nodes walks its keys in the same order in every program", "[script]")
{
    const std::string source = scriptWith(
        "function Traversal.main(self)\n"
        "    local seen = {}\n"
        "    for _, child in children(current) do seen[child] = true end\n"
        "    seen[current] = true\n"
        "    local order = 0\n"
        "    for node in seen do order = order * 10 + node.id end\n"
        "    playNote(current, order, 0, 0)\n"
        "end\n");

    const std::shared_ptr<ScriptProgram> first  = compileProgram(source);
    const std::shared_ptr<ScriptProgram> second = compileProgram(source);

    ScriptFixture fixture;

    RecordingHost host;

    ScriptRun(fixture.context(*first, ScriptWrites::Commit, &host)).call(first->mainRef, {});
    ScriptRun(fixture.context(*second, ScriptWrites::Commit, &host)).call(second->mainRef, {});

    REQUIRE(host.played.size() == 2);

    CHECK(host.played[0].pitch == host.played[1].pitch);
}

TEST_CASE("a decimal number is read the same way whatever the host's locale", "[script]")
{
    const std::string hostLocale = std::setlocale(LC_NUMERIC, nullptr);

    ScriptCompileResult compiled;

    ScriptFixture fixture;

    RecordingHost host;

    REQUIRE(std::setlocale(LC_NUMERIC, "de_DE.UTF-8") != nullptr);

    compiled = compileTraversalScript(scriptWith(
        "function Traversal.main(self)\n"
        "    playNote(current, (tonumber(\"60.5\") or 0) + 0.5, 480, 100)\n"
        "end\n"));

    if (compiled.succeeded()) {
        ScriptRun(fixture.context(*compiled.program, ScriptWrites::Commit, &host)).call(compiled.program->mainRef, {});
    }

    std::setlocale(LC_NUMERIC, hostLocale.c_str());

    REQUIRE(host.played.size() == 1);

    CHECK(host.played.front().pitch == 61);
}
