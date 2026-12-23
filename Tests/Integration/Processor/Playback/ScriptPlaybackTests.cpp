import "Libraries/JuceProcessor.h";
import "Support/Catch2.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

static std::vector<PlayedNote> playChainWithScript(const char* scriptSource)
{
    SequenceTreeAudioProcessor processor;

    addPlayedChain(processor);

    processor.snapshots.publishScript(nullptr);

    if (scriptSource != nullptr) {
        ScriptCompileResult compiled = compileTraversalScript(scriptSource);

        REQUIRE(compiled.succeeded());

        processor.snapshots.publishScript(compiled.program);
    }

    return playProcessor(processor);
}

static std::string traversalWithMain(const std::string& mainBody)
{
    return "local Traversal = {}\nfunction Traversal.main(self)\n" + mainBody + "\nend\nreturn Traversal\n";
}

TEST_CASE("loop replay restores script counters and emits the same notes at the same samples", "[graph][script]")
{
    constexpr double sampleRate = 48000.0;
    constexpr double loopStart  = 384.125;
    constexpr double bpm        = 120.0;

    constexpr int loopBlocks = 128;
    constexpr int passes     = 3;

    const std::string source = traversalWithMain(
        "    local node = advance(1)\n"
        "    if not node then return end\n"
        "    self.count = (self.count or 0) + 1\n"
        "    shared.total = (shared.total or 0) + 2\n"
        "    playNote(node, 48 + (self.count + shared.total) % 29, node.duration, 90)");

    const ScriptCompileResult compiled = compileTraversalScript(source);

    SequenceTreeAudioProcessor processor;

    HostedPlayback host(processor, sampleRate, playedBlockSize);

    std::vector<PlayedNote> expected;

    REQUIRE(compiled.succeeded());

    addPlayedChain(processor);

    processor.snapshots.publishScript(compiled.program);

    host.playHead.position.setBpm(bpm);
    host.playHead.position.setIsPlaying(true);

    processor.setPlayHead(&host.playHead);
    processor.prepareToPlay(sampleRate, playedBlockSize);

    for (int pass = 0; pass < passes; ++pass) {
        std::vector<PlayedNote> notes;

        host.ppq = loopStart;

        processor.setNonRealtime(pass == 0);

        for (int block = 0; block < loopBlocks; ++block) {
            host.play(1);

            for (const auto event : host.midi) {
                const auto message = event.getMessage();

                const int sample = block * playedBlockSize + event.samplePosition;

                if (message.isNoteOn()) {
                    notes.push_back({ message.getNoteNumber(), message.getVelocity(), sample });
                }
            }
        }

        REQUIRE(notes.size() > 1);
        REQUIRE(notes.front().sample == 0);

        if (pass == 0) {
            expected = notes;
        }

        CHECK(notes == expected);
    }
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
        "    self.selectedNode = advance(1)\n"
        "    local node = self.selectedNode\n"
        "    if node == nil then return end\n"
        "    playNote(node, node.pitch - 12, node.duration, node.velocity + 10)");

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
        "    local node = advance(1)\n"
        "    if node == nil then return end\n"
        "    playNote(node, node.pitch - 12, node.duration, node.velocity)");

    const int rootId   = createRoot(graph, 0, 0);
    const int firstId  = createChild(graph, rootId, 100, 0);
    const int secondId = createChild(graph, rootId, 100, 100);
    const int ruleId   = ruleState.addRule(0, nullptr).getProperty(KitUI::CanvasIdentifiers::Id);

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
        "    local node = advance(1)\n"
        "    if node ~= nil and node.id % 2 == 0 then\n"
        "        playNote(node, node.pitch, node.duration, node.velocity)\n"
        "    end");

    const std::vector<PlayedNote> builtIn = playChainWithScript(nullptr);
    const std::vector<PlayedNote> played  = playChainWithScript(silentEveryOther.c_str());

    CHECK(playChainWithScript(traversalWithMain("    advance(1)").c_str()).size() == 1);
    CHECK(played.size() < builtIn.size());
    CHECK(played.size() > 1);

    for (const PlayedNote& note : played) {
        CHECK(std::ranges::find(builtIn, note) != builtIn.end());
    }
}

TEST_CASE("a script's pitch and velocity reach a node that holds no notes of its own", "[playback]")
{
    constexpr NodeInfo::Id playedNodeId { 1 };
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

    REQUIRE_FALSE(scheduler.notes.empty());

    CHECK(scheduler.notes.back().event.pitch == scriptPitch);
    CHECK(scheduler.notes.back().event.velocity == scriptVelocity);
}

TEST_CASE("positive velocity remains audible at the lowest positive master level", "[playback]")
{
    constexpr int quietVelocity = 63;

    SequenceTreeAudioProcessor processor;

    juce::MidiBuffer midi;

    GraphSnapshot::NodeMap nodes;

    GraphSnapshot::Node node;

    NoteScheduler::NoteTiming timing;

    NoteScheduler::NoteVoicing voicing;

    const DispatchContext context { nodes, processor.playback.traversalSession.traversals, midi };

    auto& scheduler = processor.playback.eventManager.scheduler;

    voicing.velocityOverride   = quietVelocity;
    voicing.velocityMultiplier = 1.0 / NodeInfo::maximumMidiVelocity;

    scheduler.scheduleNote(node, NoteScheduler::NoteRole::Stepping, NoteScheduler::NoteTrigger::Step, timing, context, voicing);

    REQUIRE(midi.getNumEvents() == 1);
    CHECK((*midi.begin()).getMessage().isNoteOn());
    CHECK((*midi.begin()).getMessage().getVelocity() == NodeInfo::minimumMidiVelocity);
}

TEST_CASE("a note a script plays at velocity 0 sends no MIDI, neither as it starts nor as it ends", "[playback]")
{
    constexpr NodeInfo::Id playedNodeId { 1 };
    constexpr int mutedVelocity = 0;
    constexpr int noteDuration  = 1000;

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
    timing.duration          = noteDuration;
    voicing.velocityOverride = mutedVelocity;

    scheduler.scheduleNote(node, NoteScheduler::NoteRole::Stepping, NoteScheduler::NoteTrigger::Step, timing, context, voicing);

    scheduler.nextToExpire();

    scheduler.expireNext(midi, 0);

    CHECK(midi.getNumEvents() == 0);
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

    const int rootId           = createRoot(graph, 0, 0);
    const int storedStandingId = createChild(graph, rootId, childOffset, 0);
    const int storedPlayedId   = createChild(graph, rootId, childOffset, childOffset);

    const NodeInfo::Id standingId { storedStandingId };
    const NodeInfo::Id playedId   { storedPlayedId };

    auto isNoteOfPlayedNode = [playedId](const NoteScheduler::ActiveNote& note) { return note.nodeId == playedId; };

    graph.getNode(storedPlayedId).setProperty(ValueTreeIdentifiers::RepeatValue, repeatedTimes, nullptr);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(NodeInfo::Id { rootId });

    const DispatchContext context { nodes, pool, midi, sampleRate };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    TraversalPool::Instance* const walk = pool.acquire(runId, rootNode->nodeID, rootNode->traversals.front());

    REQUIRE(walk != nullptr);

    walk->logic.begin(nodes, standingId, rootNode->graphLoopLimit);

    playedNote.runId  = runId;
    playedNote.nodeId = playedId;

    eventManager.dispatcher.handleExpiredNote(playedNote, 0.0, context);

    CHECK(std::ranges::any_of(eventManager.scheduler.notes, isNoteOfPlayedNode));
}

TEST_CASE("what a playing script prints reaches the bridge as one line of text, tagged with the script that printed it", "[graph][script][console]")
{
    SequenceTreeAudioProcessor processor;

    const std::string printing = traversalWithMain(
        "    local node = advance(1)\n"
        "    if node == nil then return end\n"
        "    print('step', node.pitch)\n"
        "    playNote(node, node.pitch, node.duration, node.velocity)");

    ScriptCompileResult compiled = compileTraversalScript(printing);

    std::vector<BridgeCommands::ConsoleCommand> received;

    REQUIRE(compiled.succeeded());

    const std::uint64_t generation = compiled.program->generation;

    addPlayedChain(processor);

    processor.snapshots.publishScript(compiled.program);

    const std::vector<PlayedNote> played = playProcessor(processor);

    processor.bridge.console.drain([&received](const BridgeCommands::ConsoleCommand& command) { received.push_back(command); });

    REQUIRE(played.size() > 1);
    REQUIRE(received.size() > 1);

    const juce::String firstLine = processor.bridge.consoleText.read(received[0].textStart, received[0].textLength);

    CHECK(received[0].kind == BridgeCommands::ConsoleKind::Print);
    CHECK(received[0].printKind == ScriptPrintKind::Line);
    CHECK(received[0].scriptGeneration == generation);
    CHECK(firstLine.startsWith("step "));
    CHECK(firstLine.length() > 5);
    CHECK_FALSE(processor.bridge.faults.hasPending());
}

TEST_CASE("a rule that keeps a long list reads the same duration however often it asks in one step", "[graph][script]")
{
    SequenceTreeAudioProcessor processor;

    const std::string rereading = "local Traversal = {}\n"
                                  "function Traversal.main(self)\n"
                                  "    self.history = self.history or table.create(4000, 0)\n"
                                  "    local node = advance(1)\n"
                                  "    if node == nil then return end\n"
                                  "    local first = node.duration\n"
                                  "    for read = 1, 8 do\n"
                                  "        if node.duration ~= first then print('changed') end\n"
                                  "    end\n"
                                  "    playNote(node, node.pitch, first, node.velocity)\n"
                                  "end\n"
                                  "function Traversal.advance(self, numSteps)\n"
                                  "    for _, child in children(current) do\n"
                                  "        if child ~= nil then return child end\n"
                                  "    end\n"
                                  "    return nil\n"
                                  "end\n"
                                  "return Traversal\n";

    const ScriptCompileResult compiled = compileTraversalScript(rereading);

    REQUIRE(compiled.succeeded());

    addPlayedChain(processor);

    processor.snapshots.publishScript(compiled.program);

    CHECK(playProcessor(processor).size() > 1);
    CHECK_FALSE(processor.bridge.console.hasPending());
    CHECK_FALSE(processor.bridge.faults.hasPending());
}

TEST_CASE("a global advance inside a script's advance returns nil and leaves current where it was", "[graph][script][console]")
{
    SequenceTreeAudioProcessor processor;

    const std::string nestedAdvance = "local Traversal = {}\n"
                                      "function Traversal.advance(self, numSteps)\n"
                                      "    local here = current\n"
                                      "    local moved = advance(1)\n"
                                      "    print(moved == nil, current == here)\n"
                                      "    for _, child in children(current) do\n"
                                      "        if child ~= nil then return child end\n"
                                      "    end\n"
                                      "    return nil\n"
                                      "end\n"
                                      "return Traversal\n";

    ScriptCompileResult compiled = compileTraversalScript(nestedAdvance);

    std::vector<BridgeCommands::ConsoleCommand> received;

    REQUIRE(compiled.succeeded());

    addPlayedChain(processor);

    processor.snapshots.publishScript(compiled.program);

    playProcessor(processor);

    processor.bridge.console.drain([&received](const BridgeCommands::ConsoleCommand& command) { received.push_back(command); });

    REQUIRE_FALSE(received.empty());

    const juce::String firstLine = processor.bridge.consoleText.read(received[0].textStart, received[0].textLength);

    CHECK(firstLine == "true true");
    CHECK_FALSE(processor.bridge.faults.hasPending());
}

TEST_CASE("what a script's advance prints reaches the bridge, and a node's duration still reads 0 there", "[graph][script][console]")
{
    SequenceTreeAudioProcessor processor;

    const std::string printingAdvance = "local Traversal = {}\n"
                                        "function Traversal.main(self)\n"
                                        "    local next = advance(1)\n"
                                        "    if next == nil then return end\n"
                                        "    playNote(next, next.pitch, next.duration, next.velocity)\n"
                                        "end\n"
                                        "function Traversal.advance(self, numSteps)\n"
                                        "    print('advance', current.duration)\n"
                                        "    for _, child in children(current) do\n"
                                        "        if child ~= nil then return child end\n"
                                        "    end\n"
                                        "    return nil\n"
                                        "end\n"
                                        "return Traversal\n";

    ScriptCompileResult compiled = compileTraversalScript(printingAdvance);

    std::vector<BridgeCommands::ConsoleCommand> received;

    REQUIRE(compiled.succeeded());

    addPlayedChain(processor);

    processor.snapshots.publishScript(compiled.program);

    playProcessor(processor);

    processor.bridge.console.drain([&received](const BridgeCommands::ConsoleCommand& command) { received.push_back(command); });

    REQUIRE_FALSE(received.empty());

    const juce::String firstLine = processor.bridge.consoleText.read(received[0].textStart, received[0].textLength);

    CHECK(received[0].kind == BridgeCommands::ConsoleKind::Print);
    CHECK(received[0].printKind == ScriptPrintKind::Line);
    CHECK(firstLine == "advance 0");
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
        "    local spins = 0\n"
        "    while true do spins += 1 end");

    ScriptCompileResult compiled = compileTraversalScript(looping);

    std::vector<BridgeCommands::RuntimeFaultCommand> received;

    REQUIRE(compiled.succeeded());

    const std::uint64_t generation = compiled.program->generation;

    addPlayedChain(processor);

    processor.snapshots.publishScript(compiled.program);

    playProcessor(processor);

    processor.bridge.faults.drain([&received](const BridgeCommands::RuntimeFaultCommand& command) { received.push_back(command); });

    REQUIRE_FALSE(received.empty());

    const ScriptFault& fault = received.front().fault;

    CHECK(fault.kind == ScriptFaultKind::StepBudgetExceeded);
    CHECK(fault.scriptGeneration == generation);
    CHECK(fault.frameCount == 1);
    CHECK(std::string(fault.frames[0].function.data()) == "main");
}

TEST_CASE("a block stops working through notes once their scripts have used its allowance of safepoints, and the rest play late", "[playback][script]")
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
        "    local spins = 0\n"
        "    while true do spins += 1 end");

    ScriptCompileResult compiled = compileTraversalScript(looping);

    REQUIRE(compiled.succeeded());

    const int rootId = createRoot(graph, 0, 0);

    createChild(graph, rootId, childOffset, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(NodeInfo::Id { rootId });

    const DispatchContext context { nodes, pool, midi, sampleRate };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    pool.script               = compiled.program.get();
    dueNote.nodeId            = rootNode->nodeID;
    dueNote.remainingSamples  = dueSample;
    dueNote.sound             = NoteScheduler::Sound::Silent;
    budget.eventsDeferred     = false;

    for (int runId = 1; runId <= walkCount; ++runId) {
        TraversalPool::Instance* const walk = pool.acquire(runId, rootNode->nodeID, rootNode->traversals.front());

        REQUIRE(walk != nullptr);

        walk->logic.begin(nodes, rootNode->nodeID, rootNode->graphLoopLimit);

        dueNote.runId = runId;

        eventManager.scheduler.restoreNote(dueNote);
    }

    eventManager.processEvents(blockSize, context);

    CHECK(budget.eventsDeferred);
}

TEST_CASE("a block rendered offline works through every due note, however many safepoints their scripts take", "[playback][script]")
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
        "    local spins = 0\n"
        "    while true do spins += 1 end");

    ScriptCompileResult compiled = compileTraversalScript(looping);

    REQUIRE(compiled.succeeded());

    const int rootId = createRoot(graph, 0, 0);

    createChild(graph, rootId, childOffset, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(NodeInfo::Id { rootId });

    DispatchContext context { nodes, pool, midi, sampleRate };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    pool.script              = compiled.program.get();
    dueNote.nodeId           = rootNode->nodeID;
    dueNote.remainingSamples = dueSample;
    dueNote.sound            = NoteScheduler::Sound::Silent;
    budget.eventsDeferred    = false;
    context.renderedOffline  = true;

    for (int runId = 1; runId <= walkCount; ++runId) {
        TraversalPool::Instance* const walk = pool.acquire(runId, rootNode->nodeID, rootNode->traversals.front());

        REQUIRE(walk != nullptr);

        walk->logic.begin(nodes, rootNode->nodeID, rootNode->graphLoopLimit);

        dueNote.runId = runId;

        eventManager.scheduler.restoreNote(dueNote);
    }

    eventManager.processEvents(blockSize, context);

    CHECK(! budget.eventsDeferred);
}
