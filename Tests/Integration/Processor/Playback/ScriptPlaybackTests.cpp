#include <catch2/catch_test_macros.hpp>

#include "Processor/PluginProcessor.h"
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>
#include "Core/Traversal/TraversalLogic.h"
#include "Core/Traversal/TraversalPool.h"
#include "Core/Script/ScriptCompiler.h"
#include "Processor/Document/StateJson.h"
#include "Support/ProcessorHarness.h"
#include "Support/GraphBuilders.h"

#include <vector>
#include <string>
#include <memory>
#include <algorithm>

static std::vector<PlayedNote> playChainWithScript(const char* scriptSource)
{
    SequenceTreeAudioProcessor processor;

    addPlayedChain(processor);

    processor.snapshots.publishScript(nullptr);

    if (scriptSource != nullptr) {
        ScriptCompileResult compiled = compileTraversalScript(scriptSource);

        REQUIRE(compiled.succeeded());

        processor.snapshots.publishScript(std::make_shared<RTScript>(std::move(compiled.script)));
    }

    return playProcessor(processor);
}

static std::string traversalWithMain(const std::string& mainBody)
{
    return "class Traversal : defaultTraversal {\npublic:\n    Node selectedNode;\n    void main() {\n"
           + mainBody + "\n    }\n};\n";
}

TEST_CASE("the default script plays exactly what the built-in traversal plays", "[graph][script]")
{
    const std::vector<PlayedNote> builtIn = playChainWithScript(nullptr);

    REQUIRE(builtIn.size() > 4);

    CHECK(playChainWithScript(defaultTraversalScriptSource()) == builtIn);
}

TEST_CASE("main's playNote values reach the MIDI output, and the rhythm is unchanged", "[graph][script]")
{
    const std::string shifted = traversalWithMain(
        "        selectedNode = advance(1);\n"
        "        int velocity = selectedNode.velocity;\n"
        "        velocity += 10;\n"
        "        playNote(selectedNode, selectedNode.pitch - 12, selectedNode.duration, velocity);");

    const std::vector<PlayedNote> builtIn = playChainWithScript(nullptr);
    const std::vector<PlayedNote> played  = playChainWithScript(shifted.c_str());

    REQUIRE(played.size() == builtIn.size());

    CHECK(played.front() == builtIn.front());

    for (std::size_t index = 1; index < played.size(); ++index) {
        CAPTURE(index);

        CHECK(played[index].sample   == builtIn[index].sample);
        CHECK(played[index].pitch    == builtIn[index].pitch - 12);
        CHECK(played[index].velocity == juce::jlimit(0, 127, builtIn[index].velocity + 10));
    }
}

TEST_CASE("a saved patch with branches and a live rule loads and plays exactly as the patch it was saved from", "[graph][state][script]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;

    juce::MemoryBlock savedState;

    juce::TemporaryFile patchFile { StateJson::patchExtension };

    GraphState&         graph     = original.document.graphState;
    TraversalRuleState& ruleState = original.document.traversalRuleState;

    const std::string shifted = traversalWithMain(
        "        selectedNode = advance(1);\n"
        "        playNote(selectedNode, selectedNode.pitch - 12, selectedNode.duration, selectedNode.velocity);");

    const int rootId   = createRoot(graph, 0, 0);
    const int firstId  = createChild(graph, rootId, 100, 0);
    const int secondId = createChild(graph, rootId, 100, 100);
    const int ruleId   = ruleState.addRule(0, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    createChild(graph, firstId, 220, 0);
    createChild(graph, secondId, 220, 100);

    original.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    ruleState.setRuleSource(ruleId, shifted, nullptr);

    ruleState.activeRuleId.setValue(ruleId, nullptr);

    rebuildAndPublish(original);

    original.getStateInformation(savedState);

    const int savedSize = static_cast<int>(savedState.getSize());

    restored.setStateInformation(savedState.getData(), savedSize);

    const std::vector<PlayedNote> originalNotes = playProcessor(original);
    const std::vector<PlayedNote> restoredNotes = playProcessor(restored);

    REQUIRE(originalNotes.size() > 4);

    CHECK(restored.loadError.isEmpty());
    CHECK(restored.document.traversalRuleState.activeRuleId.get() == ruleId);
    CHECK(restoredNotes == originalNotes);
}

TEST_CASE("a main that never plays is silent, and the walk still keeps time", "[graph][script]")
{
    const std::string silentEveryOther = traversalWithMain(
        "        selectedNode = advance(1);\n"
        "        if selectedNode.id % 2 == 0 {\n"
        "            playNote(selectedNode, selectedNode.pitch, selectedNode.duration, selectedNode.velocity);\n"
        "        }");

    const std::vector<PlayedNote> builtIn = playChainWithScript(nullptr);
    const std::vector<PlayedNote> played  = playChainWithScript(silentEveryOther.c_str());

    CHECK(playChainWithScript(traversalWithMain("        selectedNode = advance(1);").c_str()).size() == 1);
    CHECK(played.size() < builtIn.size());
    CHECK(played.size() > 1);

    for (const PlayedNote& note : played) {
        CHECK(std::ranges::find(builtIn, note) != builtIn.end());
    }
}

TEST_CASE("a script's pitch and velocity reach a node that holds no notes of its own", "[playback]")
{
    constexpr int playedNodeId   = 1;
    constexpr int scriptPitch    = 70;
    constexpr int scriptVelocity = 90;

    constexpr double sampleRate = 48000.0;

    SequenceTreeAudioProcessor processor;

    NoteScheduler& scheduler = processor.playback.eventManager.scheduler;

    TraversalPool pool(1, 1);

    juce::MidiBuffer midi;

    GraphSnapshot::NodeMap nodes;

    GraphSnapshot::Node node;

    NoteScheduler::NoteTiming timing;

    NoteScheduler::NoteVoicing voicing;

    const DispatchContext context { nodes, pool, midi, sampleRate };

    node.nodeID              = playedNodeId;
    voicing.pitchOverride    = scriptPitch;
    voicing.velocityOverride = scriptVelocity;

    scheduler.scheduleNote(node, NoteScheduler::NoteRole::Stepping, NoteScheduler::NoteTrigger::Step, timing, context, voicing);

    REQUIRE_FALSE(scheduler.activeNotes.empty());

    CHECK(scheduler.activeNotes.back().event.pitch == scriptPitch);
    CHECK(scheduler.activeNotes.back().event.velocity == scriptVelocity);
}

TEST_CASE("a note a script played on another node repeats that node, not the node the walk stands on", "[playback]")
{
    constexpr int childOffset   = 100;
    constexpr int runId         = 1;
    constexpr int poolCapacity  = 4;
    constexpr int blockSize     = 512;
    constexpr int repeatedTimes = 2;

    constexpr double sampleRate = 48000.0;

    SequenceTreeAudioProcessor processor;

    GraphState&   graph        = processor.document.graphState;
    EventManager& eventManager = processor.playback.eventManager;

    TraversalPool pool(poolCapacity, NodeRowSlab::previewRowCapacity);

    juce::MidiBuffer midi;

    NoteScheduler::ActiveNote playedNote;

    const int rootId     = createRoot(graph, 0, 0);
    const int standingId = createChild(graph, rootId, childOffset, 0);
    const int playedId   = createChild(graph, rootId, childOffset, childOffset);

    auto isNoteOfPlayedNode = [playedId](const NoteScheduler::ActiveNote& note) { return note.nodeId == playedId; };

    graph.getNode(playedId).setProperty(ValueTreeIdentifiers::RepeatValue, repeatedTimes, nullptr);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(rootId);

    const DispatchContext context { nodes, pool, midi, sampleRate };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    TraversalPool::Instance* const walk = pool.acquire(runId, rootId, rootNode->traversals.front());

    REQUIRE(walk != nullptr);

    walk->logic.primary.target = standingId;
    walk->logic.state          = TraversalLogic::TraversalState::Active;
    playedNote.runId           = runId;
    playedNote.nodeId          = playedId;

    eventManager.dispatcher.handleExpiredNote(playedNote, 0.0, context);

    CHECK(std::ranges::any_of(eventManager.scheduler.activeNotes, isNoteOfPlayedNode));
}

TEST_CASE("what a playing script prints reaches the bridge as pieces of one line, tagged with the script that printed them", "[graph][script][console]")
{
    SequenceTreeAudioProcessor processor;

    const std::string printing = traversalWithMain(
        "        selectedNode = advance(1);\n"
        "        print(\"step\", selectedNode.pitch);\n"
        "        playNote(selectedNode, selectedNode.pitch, selectedNode.duration, selectedNode.velocity);");

    ScriptCompileResult compiled = compileTraversalScript(printing);

    std::vector<BridgeCommands::ConsoleCommand> received;

    REQUIRE(compiled.succeeded());

    const std::uint64_t generation = compiled.script.generation;

    addPlayedChain(processor);

    processor.snapshots.publishScript(std::make_shared<RTScript>(std::move(compiled.script)));

    const std::vector<PlayedNote> played = playProcessor(processor);

    processor.bridge.console.drain([&received](const BridgeCommands::ConsoleCommand& command) { received.push_back(command); });

    REQUIRE(played.size() > 1);
    REQUIRE(received.size() >= 3);

    CHECK(received[0].kind == BridgeCommands::ConsoleKind::Print);
    CHECK(received[0].printKind == ScriptPrintKind::Text);
    CHECK(received[0].intValue == 0);
    CHECK(received[0].scriptGeneration == generation);
    CHECK(received[1].printKind == ScriptPrintKind::Int);
    CHECK(received[2].printKind == ScriptPrintKind::LineEnd);
    CHECK_FALSE(processor.bridge.faults.hasPending());
}

TEST_CASE("what a script's advance prints reaches the bridge, and a node's duration still reads 0 there", "[graph][script][console]")
{
    SequenceTreeAudioProcessor processor;

    const std::string printingAdvance = "class Traversal : defaultTraversal {\npublic:\n"
                                        "    void main() {\n"
                                        "        Node next = advance(1);\n"
                                        "        playNote(next, next.pitch, next.duration, next.velocity);\n"
                                        "    }\n"
                                        "    Node advance(int numSteps) {\n"
                                        "        print(\"advance\", current.duration);\n"
                                        "        for child in children {\n"
                                        "            if child != none {\n"
                                        "                return child;\n"
                                        "            }\n"
                                        "        }\n"
                                        "        return none;\n"
                                        "    }\n"
                                        "};\n";

    ScriptCompileResult compiled = compileTraversalScript(printingAdvance);

    std::vector<BridgeCommands::ConsoleCommand> received;

    REQUIRE(compiled.succeeded());

    addPlayedChain(processor);

    processor.snapshots.publishScript(std::make_shared<RTScript>(std::move(compiled.script)));

    playProcessor(processor);

    processor.bridge.console.drain([&received](const BridgeCommands::ConsoleCommand& command) { received.push_back(command); });

    REQUIRE(received.size() >= 3);

    CHECK(received[0].kind == BridgeCommands::ConsoleKind::Print);
    CHECK(received[0].printKind == ScriptPrintKind::Text);
    CHECK(received[1].printKind == ScriptPrintKind::Int);
    CHECK(received[1].intValue == 0);
    CHECK(received[2].printKind == ScriptPrintKind::LineEnd);
}

TEST_CASE("while the rules window follows playback, each walk's start and end reach the bridge in the order they happened", "[graph][script][console]")
{
    constexpr int childOffset = 100;
    constexpr int playedOnce  = 1;

    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    std::vector<BridgeCommands::ConsoleCommand> received;

    auto isStart = [](const BridgeCommands::ConsoleCommand& command) { return command.kind == BridgeCommands::ConsoleKind::RunStarted; };
    auto isEnd   = [](const BridgeCommands::ConsoleCommand& command) { return command.kind == BridgeCommands::ConsoleKind::RunEnded; };
    auto byOrder = [](const BridgeCommands::ConsoleCommand& left, const BridgeCommands::ConsoleCommand& right) { return left.sequence < right.sequence; };

    const int rootId = createRoot(graph, 0, 0);

    createChild(graph, rootId, childOffset, 0);

    graph.getNode(rootId).setProperty(ValueTreeIdentifiers::LoopLimit, playedOnce, nullptr);

    rebuildAndPublish(processor);

    processor.bridge.runtimeTraceEnabled.store(true);

    playProcessor(processor);

    processor.bridge.console.drain([&received](const BridgeCommands::ConsoleCommand& command) { received.push_back(command); });

    const auto firstStart = std::ranges::find_if(received, isStart);
    const auto firstEnd   = std::ranges::find_if(received, isEnd);

    REQUIRE(firstStart != received.end());
    REQUIRE(firstEnd != received.end());

    CHECK(firstStart < firstEnd);
    CHECK(firstStart->runId == firstEnd->runId);
    CHECK(std::ranges::is_sorted(received, byOrder));
}

TEST_CASE("a playing script that runs past its budget sends the fault and the function it stopped in to the bridge", "[graph][script][console]")
{
    SequenceTreeAudioProcessor processor;

    const std::string looping = traversalWithMain(
        "        int spins = 0;\n"
        "        while 1 { spins += 1; }");

    ScriptCompileResult compiled = compileTraversalScript(looping);

    std::vector<BridgeCommands::RuntimeFaultCommand> received;

    REQUIRE(compiled.succeeded());

    const std::uint64_t generation = compiled.script.generation;

    const std::shared_ptr<const RTScript::DebugInfo> debugInfo = compiled.script.debugInfo;

    std::size_t stoppedFunction = 0;

    addPlayedChain(processor);

    processor.snapshots.publishScript(std::make_shared<RTScript>(std::move(compiled.script)));

    playProcessor(processor);

    processor.bridge.faults.drain([&received](const BridgeCommands::RuntimeFaultCommand& command) { received.push_back(command); });

    REQUIRE_FALSE(received.empty());

    const ScriptFault& fault = received.front().fault;

    for (std::size_t index = 0; index < debugInfo->functionEntries.size(); ++index) {
        if (debugInfo->functionEntries[index] <= fault.callStack[0]) {
            stoppedFunction = index;
        }
    }

    CHECK(fault.kind == ScriptFaultKind::StepBudgetExceeded);
    CHECK(fault.scriptGeneration == generation);
    CHECK(fault.callDepth == 1);
    CHECK(debugInfo->functionNames[stoppedFunction] == "main");
}

TEST_CASE("a block stops working through notes once their scripts have used its allowance of instructions, and the rest play late", "[playback][script]")
{
    constexpr int childOffset = 100;
    constexpr int blockSize   = 512;
    constexpr int walkCount   = 100;

    constexpr double sampleRate = 48000.0;
    constexpr double dueSample  = 10.0;

    SequenceTreeAudioProcessor processor;

    GraphState&   graph        = processor.document.graphState;
    EventManager& eventManager = processor.playback.eventManager;
    NoteBudget&   budget       = processor.playback.noteBudget;

    TraversalPool pool(walkCount, NodeRowSlab::previewRowCapacity);

    juce::MidiBuffer midi;

    NoteScheduler::ActiveNote dueNote;

    const std::string looping = traversalWithMain(
        "        int spins = 0;\n"
        "        while 1 { spins += 1; }");

    ScriptCompileResult compiled = compileTraversalScript(looping);

    REQUIRE(compiled.succeeded());

    const int rootId = createRoot(graph, 0, 0);

    createChild(graph, rootId, childOffset, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(rootId);

    const DispatchContext context { nodes, pool, midi, sampleRate };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    pool.script               = &compiled.script;
    dueNote.nodeId            = rootId;
    dueNote.remainingSamples  = dueSample;
    dueNote.sound             = NoteScheduler::Sound::Silent;
    budget.eventsDeferred     = false;

    for (int runId = 1; runId <= walkCount; ++runId) {
        TraversalPool::Instance* const walk = pool.acquire(runId, rootId, rootNode->traversals.front());

        REQUIRE(walk != nullptr);

        walk->logic.primary.target = rootId;
        walk->logic.state          = TraversalLogic::TraversalState::Active;
        dueNote.runId              = runId;

        eventManager.scheduler.activeNotes.push(dueNote);
    }

    eventManager.processEvents(blockSize, context);

    CHECK(budget.eventsDeferred);
}

TEST_CASE("a block rendered offline works through every due note, however many instructions their scripts run", "[playback][script]")
{
    constexpr int childOffset = 100;
    constexpr int blockSize   = 512;
    constexpr int walkCount   = 100;

    constexpr double sampleRate = 48000.0;
    constexpr double dueSample  = 10.0;

    SequenceTreeAudioProcessor processor;

    GraphState&   graph        = processor.document.graphState;
    EventManager& eventManager = processor.playback.eventManager;
    NoteBudget&   budget       = processor.playback.noteBudget;

    TraversalPool pool(walkCount, NodeRowSlab::previewRowCapacity);

    juce::MidiBuffer midi;

    NoteScheduler::ActiveNote dueNote;

    const std::string looping = traversalWithMain(
        "        int spins = 0;\n"
        "        while 1 { spins += 1; }");

    ScriptCompileResult compiled = compileTraversalScript(looping);

    REQUIRE(compiled.succeeded());

    const int rootId = createRoot(graph, 0, 0);

    createChild(graph, rootId, childOffset, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(rootId);

    DispatchContext context { nodes, pool, midi, sampleRate };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    pool.script              = &compiled.script;
    dueNote.nodeId           = rootId;
    dueNote.remainingSamples = dueSample;
    dueNote.sound            = NoteScheduler::Sound::Silent;
    budget.eventsDeferred    = false;
    context.renderedOffline  = true;

    for (int runId = 1; runId <= walkCount; ++runId) {
        TraversalPool::Instance* const walk = pool.acquire(runId, rootId, rootNode->traversals.front());

        REQUIRE(walk != nullptr);

        walk->logic.primary.target = rootId;
        walk->logic.state          = TraversalLogic::TraversalState::Active;
        dueNote.runId              = runId;

        eventManager.scheduler.activeNotes.push(dueNote);
    }

    eventManager.processEvents(blockSize, context);

    CHECK(! budget.eventsDeferred);
}
