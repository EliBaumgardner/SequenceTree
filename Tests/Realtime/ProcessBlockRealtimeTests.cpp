import "Core/TrustedNonblocking.h";
import "Libraries/JuceProcessor.h";
import "Libraries/Scripting.h";
import "Support/Catch2.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

static juce::ValueTree buildOrnamentedGraph(SequenceTreeAudioProcessor& processor)
{
    GraphState&        graph     = processor.document.graphState;
    OrnamentLibraries& ornaments = processor.document.ornamentLibraries;

    juce::ValueTree library  = ornaments.addLibrary("Realtime tests", nullptr);
    juce::ValueTree ornament = ornaments.addOrnament(library, nullptr);
    juce::ValueTree grace    = OrnamentFigure::addNode(ornament, std::nullopt, { 0, 0 }, nullptr);

    const juce::ValueTree host = OrnamentFigure::addNode(ornament, grace.getProperty(KitUI::CanvasIdentifiers::Id), { 100, 0 }, nullptr);

    const juce::var ornamentUid = ornament.getProperty(ValueTreeIdentifiers::OrnamentUid);

    grace.setProperty(ValueTreeIdentifiers::OrnamentOffset, -1, nullptr);

    OrnamentFigure::addNode(ornament, host.getProperty(KitUI::CanvasIdentifiers::Id), { 150, 0 }, nullptr);

    OrnamentFigure::toggleHost(ornament, host.getProperty(KitUI::CanvasIdentifiers::Id), nullptr);

    NodeFactory(graph, nullptr).createRootNode(NodeInfo::Position { 0, 0, 25 });

    const int lastIndex = graph.nodeMap.getNumChildren() - 1;
    const int rootId    = graph.nodeMap.getChild(lastIndex).getProperty(KitUI::CanvasIdentifiers::Id);

    juce::ValueTree first = NodeFactory(graph, nullptr).createNode(rootId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 100, 0, 25 });

    const int firstId = first.getProperty(KitUI::CanvasIdentifiers::Id);

    NodeFactory(graph, nullptr).createNode(rootId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 150, 50, 25 });
    NodeFactory(graph, nullptr).createNode(firstId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 200, 0, 25 });

    first.setProperty(ValueTreeIdentifiers::OrnamentUid, ornamentUid, nullptr);

    graph.getNode(rootId).setProperty(ValueTreeIdentifiers::OrnamentUid, ornamentUid, nullptr);

    processor.rtGraphBuilder.rebuildAllGraphs();

    return first;
}

static const char* const scriptedTraversalSource =
    "local Traversal = {}\n"
    "function Traversal.initShared(shared)\n"
    "    shared.advancesTaken = 0\n"
    "end\n"
    "function Traversal.init(self)\n"
    "    self.visits = 1\n"
    "    self.history = {}\n"
    "end\n"
    "function Traversal.advance(self, numSteps)\n"
    "    shared.advancesTaken += 1\n"
    "    self.visits += 1\n"
    "    for _, child in children(current) do\n"
    "        if child ~= nil then return child end\n"
    "    end\n"
    "    return nil\n"
    "end\n"
    "function Traversal.main(self)\n"
    "    self.selectedNode = advance(1)\n"
    "    local node = self.selectedNode\n"
    "    if node == nil then return end\n"
    "    table.insert(self.history, { node, node.pitch })\n"
    "    if #self.history > 64 then self.history = {} end\n"
    "    local label = string.format('%d:%d', node.id, node.pitch) .. string.rep('-', self.visits % 16)\n"
    "    local scratch = { label, { node.duration }, label:upper() }\n"
    "    playNote(node, node.pitch, node.duration, node.velocity)\n"
    "end\n"
    "return Traversal\n";

static void addTreeWithModulator(GraphState& graph)
{
    NodeFactory(graph, nullptr).createRootNode(NodeInfo::Position { 0, 0, 25 });

    const int rootId = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1).getProperty(KitUI::CanvasIdentifiers::Id);

    const juce::ValueTree first = NodeFactory(graph, nullptr).createNode(rootId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 100, 0, 25 });

    const int firstId = first.getProperty(KitUI::CanvasIdentifiers::Id);

    NodeFactory(graph, nullptr).createNode(firstId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 200, 0, 25 });
    NodeFactory(graph, nullptr).createNode(rootId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 150, 50, 25 });

    const juce::ValueTree modulatorRoot = NodeFactory(graph, nullptr).createModulatorNode(NodeInfo::Kind::ModulatorRoot, rootId, NodeInfo::Position { 0, 200, 25 });

    const int modulatorRootId = modulatorRoot.getProperty(KitUI::CanvasIdentifiers::Id);

    NodeFactory(graph, nullptr).createModulatorNode(NodeInfo::Kind::Modulator, modulatorRootId, NodeInfo::Position { 100, 200, 25 });
}

TEST_CASE("claiming, reading and giving back shared node state rows stays realtime-safe", "[realtime]")
{
    const int poolCapacity   = 8;
    const int nodeTotal      = 2000;
    const int erasedRunId    = 1;
    const int rowsAfterErase = nodeTotal * (poolCapacity - 1);

    const NodeInfo::Id rootId { 1 };

    TraversalPool pool(poolCapacity, NodeRowSlab::playbackRowCapacity);

    for (int runId = 1; runId <= poolCapacity; ++runId) {
        TraversalPool::Instance* const instance = pool.acquire(runId, rootId, TraversalInfo::Settings {});

        REQUIRE(instance != nullptr);

        NodeStateTable& nodeState = instance->logic.childSelector.nodeState;

        for (int node = 0; node < nodeTotal; ++node) {
            const NodeInfo::Id nodeId { node };

            nodeState.increment(NodeStateSlot::Count, nodeId);
            nodeState.ref(NodeStateSlot::CrossTree, nodeId) = runId;
        }
    }

    pool.erase(erasedRunId);

    CHECK(pool.nodeStateRows.rowsInUse == rowsAfterErase);

    pool.clear();

    CHECK(pool.nodeStateRows.rowsInUse == 0);
}

TEST_CASE("looping back to an encapsulated root stays realtime-safe", "[realtime][traversal]")
{
    constexpr int loopLimit = 2;

    constexpr NodeInfo::Id rootId { 1 };

    GraphSnapshot::Node    root;
    GraphSnapshot::NodeMap nodes;

    TraversalPool pool(1, NodeRowSlab::playbackRowCapacity);

    TraversalPool::Instance* const walk = pool.acquire(1, rootId, TraversalInfo::Settings {});

    REQUIRE(walk != nullptr);

    root.nodeType             = NodeInfo::Kind::Root;
    root.nodeID               = rootId;
    root.graphID              = rootId;
    root.encapsulationEntryId = rootId;
    root.countLimit           = 1;
    root.switchCountLimit     = 1;
    root.subLoopCountLimit    = loopLimit;

    nodes.sortedById.push_back(std::make_shared<const GraphSnapshot::Node>(root));

    walk->logic.begin(nodes, rootId, loopLimit);

    const TraversalLogic::StepResult step = walk->logic.handleNodeEvent(nodes);

    CHECK(step.kind == TraversalLogic::StepResult::Kind::LoopedToRoot);
    CHECK(step.enteredId == rootId);
    CHECK(walk->logic.primary.subLoops.depth == 1);
    CHECK(walk->logic.primary.subLoops.nodeIds[0] == rootId);
}

TEST_CASE("processBlock stays realtime-safe when the host's MIDI buffer comes with no room reserved", "[realtime]")
{
    constexpr double sampleRate = 48000.0;
    constexpr double hostBpm    = 120.0;

    constexpr int blockSize    = 512;
    constexpr int playedBlocks = 200;

    SequenceTreeAudioProcessor processor;

    HostedPlayback host(processor, sampleRate, blockSize);

    buildOrnamentedGraph(processor);

    host.playHead.position.setIsPlaying(true);
    host.playHead.position.setBpm(hostBpm);

    processor.setPlayHead(&host.playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    host.play(playedBlocks);

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    REQUIRE(host.noteOns > 0);
}

TEST_CASE("processBlock stays realtime-safe when a block's MIDI wakes the port's sleeping sender", "[realtime]")
{
    constexpr double sampleRate = 48000.0;
    constexpr double hostBpm    = 120.0;

    constexpr int blockSize    = 512;
    constexpr int playedBlocks = 200;
    constexpr int quietMs      = 200;

    SequenceTreeAudioProcessor processor;

    HostedPlayback host(processor, sampleRate, blockSize);

    buildOrnamentedGraph(processor);

    host.playHead.position.setIsPlaying(true);
    host.playHead.position.setBpm(hostBpm);

    processor.setPlayHead(&host.playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    juce::Thread::sleep(quietMs);

    host.play(playedBlocks);

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    REQUIRE(host.noteOns > 0);
}

TEST_CASE("processBlock stays realtime-safe while playing, editing, retiming, relocating and resetting", "[realtime]")
{
    constexpr double sampleRate = 48000.0;

    constexpr int blockSize = 512;

    SequenceTreeAudioProcessor processor;

    HostedPlayback host(processor, sampleRate, blockSize);

    GraphState& graph = processor.document.graphState;

    juce::ValueTree first = buildOrnamentedGraph(processor);

    const int firstId = first.getProperty(KitUI::CanvasIdentifiers::Id);

    host.playHead.position.setIsPlaying(true);
    host.playHead.position.setBpm(120.0);

    processor.setPlayHead(&host.playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    host.midi.ensureSize(2048);

    host.stoppedPosition = HostedPlayback::StoppedPosition::Advances;
    host.play(200);

    graph.setNodePosition(first, NodeInfo::Position { 300, 100, 25 }, nullptr);

    processor.rtGraphBuilder.rebuildAllGraphs();

    host.play(100);

    host.playHead.position.setBpm(187.0);

    host.play(100);

    NodeFactory(graph, nullptr).createNode(firstId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 400, -50, 25 });

    processor.rtGraphBuilder.rebuildAllGraphs();

    host.play(100);

    graph.removeNode(firstId, nullptr);

    processor.rtGraphBuilder.rebuildAllGraphs();

    host.play(100);
    host.ppq = 96.0;
    host.play(100);
    host.ppq = 4.0;
    host.play(100);

    processor.playback.resetRequested.store(true);

    host.play(100);

    host.playHead.position.setIsPlaying(false);

    host.play(50);

    host.playHead.position.setIsPlaying(true);

    host.play(100);

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    REQUIRE(host.noteOns > 0);
}

TEST_CASE("processBlock stays realtime-safe while the note preview tool pauses the live walk, synced to the host and not", "[realtime][preview]")
{
    constexpr double sampleRate = 48000.0;

    constexpr int blockSize = 512;

    SequenceTreeAudioProcessor processor;

    HostedPlayback host(processor, sampleRate, blockSize);

    GraphState&        graph             = processor.document.graphState;
    std::atomic<bool>& previewToolActive = processor.playback.traversalSession.previewToolActive;

    NodeFactory(graph, nullptr).createRootNode(NodeInfo::Position { 0, 0, 25 });

    const int rootId = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1)
                                    .getProperty(KitUI::CanvasIdentifiers::Id);

    NodeFactory(graph, nullptr).createNode(rootId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 100, 0, 25 });

    processor.rtGraphBuilder.rebuildAllGraphs();

    host.playHead.position.setIsPlaying(true);
    host.playHead.position.setBpm(120.0);

    processor.setPlayHead(&host.playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    host.midi.ensureSize(2048);

    for (const float hostSync : { 1.0f, 0.0f }) {
        processor.hostSyncParameter.store(hostSync);

        host.play(100);

        previewToolActive.store(true);

        host.play(50);

        previewToolActive.store(false);

        host.play(100);
    }

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    REQUIRE(host.noteOns > 0);
}

TEST_CASE("processBlock and processBlockBypassed stay realtime-safe while the host bypasses the plugin and a preview works through many earlier visits", "[realtime][preview]")
{
    constexpr double sampleRate = 48000.0;
    constexpr double hostBpm    = 120.0;

    constexpr int blockSize     = 512;
    constexpr int playedBlocks  = 100;
    constexpr int previewBlocks = playedBlocks * 4;
    constexpr int bypassedTotal = 20;
    constexpr int previewVisits = 100000;

    SequenceTreeAudioProcessor processor;

    HostedPlayback host(processor, sampleRate, blockSize);

    TraversalSession& session = processor.playback.traversalSession;

    const juce::ValueTree first = buildOrnamentedGraph(processor);

    const NodeInfo::Id previewedId { static_cast<int>(first.getProperty(KitUI::CanvasIdentifiers::Id)) };

    host.playHead.position.setIsPlaying(true);
    host.playHead.position.setBpm(hostBpm);

    processor.setPlayHead(&host.playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    host.midi.ensureSize(NoteBudget::hostReserveBytes);

    host.play(playedBlocks);

    const int notesBeforeBypass = host.noteOns;

    for (int block = 0; block < bypassedTotal; ++block) {
        processor.processBlockBypassed(host.buffer, host.midi);
    }

    host.play(playedBlocks);

    CHECK(host.noteOns > notesBeforeBypass);

    session.previewToolActive.store(true);

    session.previewRequests.push({ EditorCommands::Preview::Kind::Start, previewedId, previewVisits, TraversalInfo::Settings {}, false });

    const int notesBeforePreview = host.noteOns;

    host.play(previewBlocks);

    CHECK(host.noteOns > notesBeforePreview);

    for (int block = 0; block < bypassedTotal; ++block) {
        processor.processBlockBypassed(host.buffer, host.midi);
    }

    session.previewToolActive.store(false);

    processor.releaseResources();
    processor.setPlayHead(nullptr);
}

TEST_CASE("a chord wider than a block's MIDI room stays realtime-safe", "[realtime]")
{
    constexpr double sampleRate = 48000.0;

    constexpr int blockSize    = 512;
    constexpr int playedBlocks = 50;
    constexpr int chordVoices  = 400;
    constexpr int voiceSpacing = 10;

    SequenceTreeAudioProcessor processor;

    HostedPlayback host(processor, sampleRate, blockSize);

    GraphState& graph = processor.document.graphState;

    NodeFactory(graph, nullptr).createRootNode(NodeInfo::Position { 0, 0, 25 });

    const int rootId = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1)
                                    .getProperty(KitUI::CanvasIdentifiers::Id);

    for (int voice = 1; voice <= chordVoices; ++voice) {
        const int voiceY = voice * voiceSpacing;

        NodeFactory(graph, nullptr).createNode(rootId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 0, voiceY, 25 });
    }

    processor.rtGraphBuilder.rebuildAllGraphs();

    host.playHead.position.setIsPlaying(true);
    host.playHead.position.setBpm(120.0);

    processor.setPlayHead(&host.playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    host.midi.ensureSize(NoteBudget::hostReserveBytes);

    host.play(playedBlocks);

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    REQUIRE(host.noteOns > 0);
}

TEST_CASE("starting a walk stays realtime-safe with more root-bound arrows than the scratch reserve", "[realtime]")
{
    constexpr double sampleRate = 48000.0;

    constexpr int blockSize       = 512;
    constexpr int rootBoundArrows = 257;

    SequenceTreeAudioProcessor processor;

    HostedPlayback host(processor, sampleRate, blockSize);

    GraphState& graph = processor.document.graphState;

    NodeFactory(graph, nullptr).createRootNode(NodeInfo::Position { 0, 0, 25 });

    const int sourceRootId = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1)
                                          .getProperty(KitUI::CanvasIdentifiers::Id);

    NodeFactory(graph, nullptr).createRootNode(NodeInfo::Position { 0, 600, 25 });

    const int targetRootId = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1)
                                          .getProperty(KitUI::CanvasIdentifiers::Id);

    for (int i = 0; i < rootBoundArrows; ++i) {
        const juce::ValueTree child = NodeFactory(graph, nullptr).createNode(sourceRootId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 100 + 10 * i, 40 * (i % 8) - 140, 25 });

        graph.connectNodes(child.getProperty(KitUI::CanvasIdentifiers::Id), targetRootId, nullptr);
    }

    processor.rtGraphBuilder.rebuildAllGraphs();

    host.playHead.position.setIsPlaying(true);
    host.playHead.position.setBpm(120.0);

    processor.setPlayHead(&host.playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    host.midi.ensureSize(2048);

    host.play(50);
    host.ppq = 16.0;
    host.play(50);

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    REQUIRE(host.noteOns > 0);
}

TEST_CASE("processBlock stays realtime-safe while a restored state waits for the message thread", "[realtime]")
{
    constexpr double sampleRate = 48000.0;

    constexpr int blockSize  = 512;
    constexpr int blockCount = 20;

    SequenceTreeAudioProcessor processor;

    HostPlayHead playHead;

    juce::AudioBuffer<float> buffer(2, blockSize);

    juce::MidiBuffer midi;

    NodeFactory(processor.document.graphState, nullptr).createRootNode(NodeInfo::Position { 0, 0, 25 });

    processor.rtGraphBuilder.rebuildAllGraphs();

    playHead.position.setIsPlaying(true);
    playHead.position.setBpm(120.0);

    midi.ensureSize(2048);

    processor.setPlayHead(&playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    std::thread restore([&processor] { processor.setStateInformation(nullptr, 0); });

    restore.join();

    for (int block = 0; block < blockCount; ++block) {
        processor.processBlock(buffer, midi);
    }

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    REQUIRE(processor.document.graphState.nodeMap.getNumChildren() > 0);

    processor.applyRestoredState();

    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 0);
}

TEST_CASE("processBlock stays realtime-safe while a script prints, is traced step by step, runs past its budget and past its memory cap", "[realtime][script][console]")
{
    constexpr double sampleRate = 48000.0;

    constexpr int blockSize = 512;

    SequenceTreeAudioProcessor processor;

    HostedPlayback host(processor, sampleRate, blockSize);

    TraversalRuleState& rules = processor.document.traversalRuleState;

    const std::string printingSource =
        "local Traversal = {}\n"
        "function Traversal.main(self)\n"
        "    local node = advance(1)\n"
        "    if node == nil then return end\n"
        "    print('step', node.pitch, 0.5, node, { 1 })\n"
        "    playNote(node, node.pitch, node.duration, node.velocity)\n"
        "end\n"
        "return Traversal\n";

    const std::string loopingSource =
        "local Traversal = {}\n"
        "function Traversal.main(self)\n"
        "    local spins = 0\n"
        "    while true do print(spins) spins += 1 end\n"
        "end\n"
        "return Traversal\n";

    const std::string growingSource =
        "local Traversal = {}\n"
        "function Traversal.main(self)\n"
        "    advance(1)\n"
        "    local items = {}\n"
        "    for index = 1, 8000 do items[index] = { index } end\n"
        "end\n"
        "return Traversal\n";

    const int printingRuleId = rules.addRule(0, nullptr).getProperty(KitUI::CanvasIdentifiers::Id);
    const int loopingRuleId  = rules.addRule(0, nullptr).getProperty(KitUI::CanvasIdentifiers::Id);
    const int growingRuleId  = rules.addRule(0, nullptr).getProperty(KitUI::CanvasIdentifiers::Id);

    int faultCount = 0;

    addTreeWithModulator(processor.document.graphState);

    rules.setRuleSource(printingRuleId, printingSource, nullptr);
    rules.setRuleSource(loopingRuleId,  loopingSource,  nullptr);
    rules.setRuleSource(growingRuleId,  growingSource,  nullptr);

    rules.activeRuleId.setValue(printingRuleId, nullptr);

    processor.rtGraphBuilder.rebuildAllGraphs();
    processor.bridge.runtimeTraceEnabled.store(true);

    host.playHead.position.setIsPlaying(true);
    host.playHead.position.setBpm(120.0);

    processor.setPlayHead(&host.playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    host.midi.ensureSize(2048);

    host.play(200);

    rules.activeRuleId.setValue(loopingRuleId, nullptr);

    host.play(200);

    rules.activeRuleId.setValue(growingRuleId, nullptr);

    host.play(200);

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    processor.bridge.faults.drain([&faultCount](const BridgeCommands::RuntimeFaultCommand&) { ++faultCount; });

    REQUIRE(host.noteOns > 0);
    REQUIRE(faultCount > 0);
}

TEST_CASE("processBlock stays realtime-safe while a script with shared and own variables, growing tables, built text and its own advance plays and is replaced", "[realtime][script]")
{
    constexpr double sampleRate = 48000.0;

    constexpr int blockSize = 512;

    SequenceTreeAudioProcessor processor;

    HostedPlayback host(processor, sampleRate, blockSize);

    TraversalRuleState& rules = processor.document.traversalRuleState;

    const std::string scriptedSource    = scriptedTraversalSource;
    const std::string replacementSource = scriptedSource + "-- marker\n";

    const int defaultRuleId     = rules.activeRuleId;
    const int scriptedRuleId    = rules.addRule(0, nullptr).getProperty(KitUI::CanvasIdentifiers::Id);
    const int replacementRuleId = rules.addRule(0, nullptr).getProperty(KitUI::CanvasIdentifiers::Id);

    addTreeWithModulator(processor.document.graphState);

    rules.setRuleSource(scriptedRuleId,    scriptedSource,    nullptr);
    rules.setRuleSource(replacementRuleId, replacementSource, nullptr);

    rules.activeRuleId.setValue(scriptedRuleId, nullptr);

    processor.rtGraphBuilder.rebuildAllGraphs();

    const ScriptProgram* const scripted = processor.snapshots.getPublished()->traversalScript.get();

    REQUIRE(scripted != nullptr);
    REQUIRE(scripted->mainRef != LUA_NOREF);
    REQUIRE(scripted->advanceRef != LUA_NOREF);

    host.playHead.position.setIsPlaying(true);
    host.playHead.position.setBpm(120.0);

    processor.setPlayHead(&host.playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    host.midi.ensureSize(2048);

    host.play(200);

    rules.activeRuleId.setValue(replacementRuleId, nullptr);

    host.play(100);

    rules.activeRuleId.setValue(defaultRuleId, nullptr);

    host.play(100);

    rules.activeRuleId.setValue(scriptedRuleId, nullptr);

    host.play(100);

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    REQUIRE(host.noteOns > 0);
}

TEST_CASE("processBlock stays realtime-safe while a script turns text into numbers, formats, matches patterns, sorts, traces and catches its own errors", "[realtime][script]")
{
    constexpr double sampleRate = 48000.0;

    constexpr int blockSize = 512;

    SequenceTreeAudioProcessor processor;

    HostedPlayback host(processor, sampleRate, blockSize);

    TraversalRuleState& rules = processor.document.traversalRuleState;

    const std::string libraryCallsSource =
        "local Traversal = {}\n"
        "local function numbersFromText()\n"
        "    local text = '10'\n"
        "    local exponent = '2.5e3'\n"
        "    local easy = tonumber('1.5')\n"
        "    local long = tonumber('3.14159265358979323846264338327950288')\n"
        "    local tiny = tonumber('1e-320')\n"
        "    local huge = tonumber('1.7976931348623157e308')\n"
        "    local hex = tonumber('0x1F')\n"
        "    local base16 = tonumber('ff', 16)\n"
        "    local base36 = tonumber('zz', 36)\n"
        "    local padded = tonumber('  12  ')\n"
        "    local word = tonumber('abc')\n"
        "    local sum = text + 5\n"
        "    local product = exponent * 2\n"
        "    return easy + long + tiny + huge + hex + base16 + base36 + padded + sum + product, word\n"
        "end\n"
        "local function textFromValues(node)\n"
        "    local third = tostring(1 / 3)\n"
        "    local large = tostring(1e100)\n"
        "    local nodeText = tostring(node)\n"
        "    local tableText = tostring({})\n"
        "    local flag = tostring(true)\n"
        "    local formatted = string.format('%d %5.2f %g %e %x %X %o %c %s %q %i %u %5s %-5s|', 42, 3.14159, 0.1, 12345.678, 255, 255, 8, 65, 'text', 'quoted\\n', 7, 9, 'ab', 'cd')\n"
        "    local precise = string.format('%.14g', 0.1)\n"
        "    local wide = string.format('%10.3f', -1e15)\n"
        "    return third .. large .. nodeText .. tableText .. flag .. formatted .. precise .. wide\n"
        "end\n"
        "local function stringCalls()\n"
        "    local upper = string.upper('Mixed Text')\n"
        "    local lower = string.lower('Mixed Text')\n"
        "    local repeated = string.rep('ab', 50)\n"
        "    local part = string.sub(repeated, 3, 9)\n"
        "    local code = string.byte('A')\n"
        "    local letters = string.char(72, 105)\n"
        "    local reversed = string.reverse('abc')\n"
        "    local length = string.len(repeated)\n"
        "    local pieces = string.split('a,b,c', ',')\n"
        "    local first, last = string.find('word12 ,x7f', '%a+%d*%s?%p?%w+%x')\n"
        "    local matched = string.match('word12 ,x7f', '%a+%d*%s?%p?%w+%x')\n"
        "    local replaced, count = string.gsub('one two three', '%a+', '<%0>')\n"
        "    local shouted = string.gsub('one two three', '%a+', function(word) return string.upper(word) end)\n"
        "    local words = 0\n"
        "    for word in string.gmatch('one two three', '%a+') do words += 1 end\n"
        "    return upper .. lower .. part .. code .. letters .. reversed .. length .. #pieces .. first .. last .. matched .. replaced .. count .. shouted .. words\n"
        "end\n"
        "local function tableCalls()\n"
        "    local list = {}\n"
        "    for index = 1, 50 do table.insert(list, 's' .. index) end\n"
        "    table.insert(list, 1, 'first')\n"
        "    local removed = table.remove(list)\n"
        "    local joined = table.concat(list, ',')\n"
        "    table.sort(list)\n"
        "    table.sort(list, function(left, right) return left > right end)\n"
        "    local position = table.find(list, 's10')\n"
        "    local copy = table.clone(list)\n"
        "    local one, two, three = table.unpack({ 1, 2, 3 })\n"
        "    local packed = table.pack(1, 2, 3)\n"
        "    return removed .. #joined .. position .. #copy .. one .. two .. three .. packed.n\n"
        "end\n"
        "local function mathCalls()\n"
        "    local mantissa, power = math.frexp(8)\n"
        "    local rebuilt = math.ldexp(mantissa, power)\n"
        "    local masked = bit32.band(0xFF, 0x0F)\n"
        "    local shifted = bit32.lshift(1, 4)\n"
        "    local umlaut = utf8.char(228, 8364)\n"
        "    local characters = utf8.len(umlaut)\n"
        "    local point = utf8.codepoint(umlaut, 1)\n"
        "    local bytes = buffer.create(64)\n"
        "    buffer.writeu32(bytes, 0, 123456)\n"
        "    local stored = buffer.readu32(bytes, 0)\n"
        "    local direction = vector.create(1, 2, 3)\n"
        "    local size = vector.magnitude(direction)\n"
        "    local total = math.floor(2.7) + math.sin(0.5) + math.pow(2, 10) + math.fmod(7, 3) + math.noise(0.5, 1.5) + math.clamp(5, 0, 3) + math.round(2.5)\n"
        "    return total + rebuilt + masked + shifted + characters + point + stored + size\n"
        "end\n"
        "local function caughtErrors()\n"
        "    local trace = debug.traceback()\n"
        "    local okText, textError = pcall(function() error('caught on purpose') end)\n"
        "    local okTable, tableError = pcall(function() error({ code = 1 }) end)\n"
        "    local okIndex, indexError = pcall(function() local missing = nil; return missing.x end)\n"
        "    local okHandled, handled = xpcall(function() error('handled') end, function(message) return 'handled: ' .. tostring(message) end)\n"
        "    return trace, okText, textError, okTable, tableError.code, okIndex, indexError, okHandled, handled\n"
        "end\n"
        "local function dive(remaining)\n"
        "    if remaining == 0 then error('deep error', 0) end\n"
        "    return dive(remaining - 1) + 1\n"
        "end\n"
        "function Traversal.main(self)\n"
        "    local node = advance(1)\n"
        "    if node == nil then return end\n"
        "    local total, word = numbersFromText()\n"
        "    local text = textFromValues(node)\n"
        "    local strings = stringCalls()\n"
        "    local tables = tableCalls()\n"
        "    local maths = mathCalls()\n"
        "    local trace, okText, textError, okTable, code, okIndex, indexError, okHandled, handled = caughtErrors()\n"
        "    print(total, word, text, strings, tables, maths)\n"
        "    print(trace, okText, textError, okTable, code, okIndex, indexError, okHandled, handled)\n"
        "    playNote(node, node.pitch, node.duration, node.velocity)\n"
        "    local okDeep, deepError = pcall(dive, 128)\n"
        "    assert(not okDeep and deepError == 'deep error')\n"
        "    print(okDeep, deepError)\n"
        "end\n"
        "return Traversal\n";

    const int libraryCallsRuleId = rules.addRule(0, nullptr).getProperty(KitUI::CanvasIdentifiers::Id);

    addTreeWithModulator(processor.document.graphState);

    rules.setRuleSource(libraryCallsRuleId, libraryCallsSource, nullptr);

    rules.activeRuleId.setValue(libraryCallsRuleId, nullptr);

    processor.rtGraphBuilder.rebuildAllGraphs();

    host.playHead.position.setIsPlaying(true);
    host.playHead.position.setBpm(120.0);

    processor.setPlayHead(&host.playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    host.midi.ensureSize(2048);

    host.play(200);

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    processor.bridge.faults.drain([](const BridgeCommands::RuntimeFaultCommand& command) {
        FAIL("Unexpected script fault: " << command.fault.message.data());
    });

    REQUIRE(host.noteOns > 0);
}

TEST_CASE("processBlock stays realtime-safe through flags, alternatives, groups, tree jumps, dangling arrows, a note preview, offline rendering and the note-offs a release leaves", "[realtime][preview]")
{
    constexpr double sampleRate = 48000.0;
    constexpr double hostBpm    = 120.0;
    constexpr double jumpedPpq  = 32.0;

    constexpr int blockSize     = 512;
    constexpr int playedBlocks  = 200;
    constexpr int previewVisits = 3;

    constexpr int groupedX   = 360;
    constexpr int groupedY   = 1200;
    constexpr int groupLoops = 3;

    SequenceTreeAudioProcessor processor;

    HostedPlayback host(processor, sampleRate, blockSize);

    GraphState&       graph   = processor.document.graphState;
    TraversalSession& session = processor.playback.traversalSession;

    const PlaybackMechanicIds mechanics = addEveryPlaybackMechanic(processor);

    const NodeInfo::Id previewedHostId { mechanics.hostId };

    const juce::ValueTree jumpArrow = graph.getConnection(mechanics.stepId, mechanics.otherRootId);

    const int groupedId = createChild(graph, mechanics.otherStepId, groupedX, groupedY);

    const std::vector<int> groupMembers { mechanics.otherStepId, groupedId };

    ArrowInfo::Settings jumpInfo = ArrowBindingOps::getArrowInfo(jumpArrow);

    jumpInfo.type = ArrowInfo::Type::Traversal;

    ArrowBindingOps::setArrowInfo(jumpArrow, jumpInfo, nullptr);

    NodeFactory(graph, nullptr).createEncapsulator(groupMembers);

    graph.getNode(mechanics.otherStepId).setProperty(ValueTreeIdentifiers::SubLoopCountLimit, groupLoops, nullptr);

    processor.rtGraphBuilder.rebuildAllGraphs();

    host.playHead.position.setIsPlaying(true);
    host.playHead.position.setBpm(hostBpm);

    processor.setPlayHead(&host.playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    host.midi.ensureSize(NoteBudget::hostReserveBytes);

    host.play(playedBlocks);

    session.previewToolActive.store(true);

    session.previewRequests.push({ EditorCommands::Preview::Kind::Start, previewedHostId, previewVisits, TraversalInfo::Settings {}, false });

    host.play(playedBlocks);

    session.previewToolActive.store(false);

    session.previewRequests.push({ .kind = EditorCommands::Preview::Kind::Stop });

    host.play(playedBlocks);

    processor.setNonRealtime(true);

    host.ppq = jumpedPpq;

    host.play(playedBlocks);

    processor.setNonRealtime(false);
    processor.releaseResources();
    processor.prepareToPlay(sampleRate, blockSize);

    host.play(playedBlocks);

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    REQUIRE(host.noteOns > 0);
}
