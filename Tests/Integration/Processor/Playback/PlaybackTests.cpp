import "Libraries/JuceProcessor.h";
import "Support/Catch2.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

TEST_CASE("a graph with a chord, an alternative, a modulator, a flag, a dangling arrow and a cross root tree connection plays the notes it played before the dispatcher was split", "[graph][playback][parity]")
{
    const std::vector<PlayedNote> playedBeforeTheSplit {
        { 60, 60, 0 },      { 62, 60, 12000 },  { 67, 60, 12000 },  { 64, 60, 26400 },  { 60, 60, 38400 },  { 64, 60, 45600 },
        { 69, 60, 50400 },  { 67, 60, 50400 },  { 60, 60, 69600 },  { 64, 60, 74400 },  { 60, 60, 79200 },  { 62, 60, 81600 },
        { 67, 60, 81600 },  { 60, 60, 86400 },  { 64, 60, 96000 },  { 62, 60, 98400 },  { 67, 60, 98400 },  { 60, 60, 108000 },
        { 71, 60, 108000 }, { 64, 60, 112800 }, { 69, 60, 120000 }, { 67, 60, 120000 }, { 60, 60, 124800 }, { 69, 60, 136800 },
        { 67, 60, 136800 }, { 60, 60, 136800 }, { 64, 60, 144000 }, { 60, 60, 156000 }, { 64, 60, 160800 }, { 71, 60, 165600 },
        { 62, 60, 168000 }, { 67, 60, 168000 }, { 60, 60, 172800 }, { 64, 60, 182400 }, { 62, 60, 184800 }, { 67, 60, 184800 },
        { 60, 60, 194400 }, { 60, 60, 194400 }, { 64, 60, 199200 }
    };

    SequenceTreeAudioProcessor processor;

    addEveryPlaybackMechanic(processor);

    processor.snapshots.publishScript(nullptr);

    CHECK(playProcessor(processor) == playedBeforeTheSplit);
}

TEST_CASE("an orphaned note restarts its own walk, not the walk of the note swapped into its place", "[audio]")
{
    constexpr int childOffset   = 100;
    constexpr int orphanedRunId = 1;
    constexpr int keptRunId     = 2;
    constexpr int poolCapacity  = 4;
    constexpr int blockSize     = 512;

    constexpr double sampleRate        = 48000.0;
    constexpr double noteLengthSamples = 1.0e9;

    SequenceTreeAudioProcessor processor;

    GraphState&   graph        = processor.document.graphState;
    EventManager& eventManager = processor.playback.eventManager;

    TraversalPool pool(poolCapacity, NodeRowSlab::previewRowCapacity);

    juce::MidiBuffer midi;

    NoteScheduler::ActiveNote orphanedNote;
    NoteScheduler::ActiveNote keptNote;

    constexpr NodeInfo::Id deletedNodeId { 999 };

    const int storedRootId  = createRoot(graph, 0, 0);
    const int storedChildId = createChild(graph, storedRootId, childOffset, 0);

    const NodeInfo::Id rootId  { storedRootId };
    const NodeInfo::Id childId { storedChildId };

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(rootId);

    const DispatchContext context { nodes, pool, midi, sampleRate };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    TraversalPool::Instance* const orphanedWalk = pool.acquire(orphanedRunId, rootNode->nodeID, rootNode->traversals.front());
    TraversalPool::Instance* const keptWalk     = pool.acquire(keptRunId, rootNode->nodeID, rootNode->traversals.front());

    REQUIRE(orphanedWalk != nullptr);
    REQUIRE(keptWalk != nullptr);

    orphanedWalk->logic.begin(nodes, deletedNodeId, rootNode->graphLoopLimit);
    keptWalk->logic.begin(nodes, childId, rootNode->graphLoopLimit);

    orphanedNote.runId            = orphanedRunId;
    orphanedNote.nodeId           = deletedNodeId;
    orphanedNote.remainingSamples = noteLengthSamples;
    keptNote.runId                = keptRunId;
    keptNote.nodeId               = childId;
    keptNote.remainingSamples     = noteLengthSamples;

    eventManager.scheduler.restoreNote(orphanedNote);
    eventManager.scheduler.restoreNote(keptNote);

    eventManager.processEvents(blockSize, context);

    CHECK(orphanedWalk->logic.primary.target != deletedNodeId);
    CHECK(keptWalk->logic.primary.target == childId);
}

TEST_CASE("a connection trigger whose target root was deleted is dropped without restarting the walk that fired it", "[audio]")
{
    constexpr int childOffset       = 100;
    constexpr int runId             = 1;
    constexpr int poolCapacity      = 4;
    constexpr int blockSize         = 512;
    constexpr int expectedStepNotes = 1;

    constexpr double sampleRate        = 48000.0;
    constexpr double noteLengthSamples = 1.0e9;

    SequenceTreeAudioProcessor processor;

    GraphState&   graph        = processor.document.graphState;
    EventManager& eventManager = processor.playback.eventManager;

    TraversalPool pool(poolCapacity, NodeRowSlab::previewRowCapacity);

    juce::MidiBuffer midi;

    NoteScheduler::ActiveNote steppingNote;
    NoteScheduler::ActiveNote connectionTrigger;

    constexpr NodeInfo::Id deletedRootId { 999 };

    const int storedRootId  = createRoot(graph, 0, 0);
    const int storedChildId = createChild(graph, storedRootId, childOffset, 0);

    const NodeInfo::Id rootId  { storedRootId };
    const NodeInfo::Id childId { storedChildId };

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(rootId);

    const DispatchContext context { nodes, pool, midi, sampleRate };

    auto isStepNoteOfWalk = [](const NoteScheduler::ActiveNote& note) { return note.runId == runId && ! note.isConnectionTrigger; };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    TraversalPool::Instance* const walk = pool.acquire(runId, rootNode->nodeID, rootNode->traversals.front());

    REQUIRE(walk != nullptr);

    walk->logic.begin(nodes, childId, rootNode->graphLoopLimit);

    steppingNote.runId                    = runId;
    steppingNote.nodeId                   = childId;
    steppingNote.remainingSamples         = noteLengthSamples;
    connectionTrigger.runId               = runId;
    connectionTrigger.nodeId              = deletedRootId;
    connectionTrigger.nodeType            = NodeInfo::Kind::Root;
    connectionTrigger.isConnectionTrigger = true;
    connectionTrigger.remainingSamples    = noteLengthSamples;

    eventManager.scheduler.restoreNote(steppingNote);
    eventManager.scheduler.restoreNote(connectionTrigger);

    eventManager.processEvents(blockSize, context);

    const auto stepNotes = std::ranges::count_if(eventManager.scheduler.notes, isStepNoteOfWalk);

    CHECK(walk->logic.primary.target == childId);
    CHECK(stepNotes == expectedStepNotes);
}

TEST_CASE("a node whose stored velocity is 0 sends no note", "[playback]")
{
    constexpr int mutedPitch = 72;

    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, 100, 0);

    setNodePitch(graph, childId, mutedPitch);

    NoteProperties childNote(graph.getMidiNotes(childId).getChild(0));

    childNote.midiVelocity.setValue(NodeInfo::silentMidiVelocity, nullptr);

    rebuildAndPublish(processor);

    const std::vector<PlayedNote> notes = playProcessor(processor);

    const bool mutedNoteSent = std::ranges::any_of(notes, [](const PlayedNote& note) { return note.pitch == mutedPitch; });

    REQUIRE_FALSE(notes.empty());

    CHECK_FALSE(mutedNoteSent);
}

TEST_CASE("a chain of thirty-second notes stays on the 120 BPM grid across blocks", "[playback]")
{
    constexpr int pixelsPerStep  = 25;
    constexpr int samplesPerStep = 3000;
    constexpr int stepCount      = 32;

    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    int parentId = createRoot(graph, 0, 0);

    for (int step = 1; step <= stepCount; ++step) {
        const int x = step * pixelsPerStep;

        parentId = createChild(graph, parentId, x, 0);
    }

    rebuildAndPublish(processor);

    const auto notes = playProcessor(processor);

    REQUIRE(notes.size() > stepCount);

    for (int step = 0; step <= stepCount; ++step) {
        CHECK(notes[step].sample == step * samplesPerStep);
    }
}

TEST_CASE("host interruptions release audible notes and playback resumes", "[playback]")
{
    constexpr double sampleRate = 48000.0;
    constexpr double bpm        = 120.0;

    SequenceTreeAudioProcessor processor;

    HostedPlayback host(processor, sampleRate, playedBlockSize);

    addPlayedChain(processor);

    host.playHead.position.setBpm(bpm);
    host.playHead.position.setIsPlaying(true);

    processor.setPlayHead(&host.playHead);
    processor.setNonRealtime(true);
    processor.prepareToPlay(sampleRate, playedBlockSize);

    host.play(1);

    REQUIRE(host.noteOns == 1);

    SECTION("release followed by prepare") {
        processor.releaseResources();
        processor.releaseResources();

        processor.prepareToPlay(sampleRate, playedBlockSize);

        host.play(1);

        CHECK(host.noteOffs == 1);
        CHECK(host.noteOns == 2);
    }

    SECTION("bypass sends the outstanding release once") {
        processor.processBlockBypassed(host.buffer, host.midi);

        REQUIRE(host.midi.getNumEvents() == 1);
        CHECK((*host.midi.begin()).getMessage().isNoteOff());

        processor.processBlockBypassed(host.buffer, host.midi);

        CHECK(host.midi.isEmpty());

        host.play(1);

        CHECK(host.noteOns == 2);
    }

    SECTION("jump during playback") {
        host.ppq = 0.25;

        host.play(1);

        CHECK(host.noteOns == 2);
        CHECK(host.noteOffs == 1);
    }

    SECTION("jump while stopped") {
        host.playHead.position.setIsPlaying(false);

        host.play(1);

        host.ppq = 0.25;

        host.play(1);

        CHECK(host.noteOns == 1);

        host.playHead.position.setIsPlaying(true);

        host.play(1);

        CHECK(host.noteOns == 2);
    }

    processor.setPlayHead(nullptr);
}

TEST_CASE("restoring another patch during playback ends the old walk's note and starts the new patch from its root", "[playback]")
{
    constexpr double sampleRate = 48000.0;
    constexpr double bpm        = 120.0;

    SequenceTreeAudioProcessor processor;
    SequenceTreeAudioProcessor other;

    HostedPlayback host(processor, sampleRate, playedBlockSize);

    juce::MemoryBlock otherState;

    juce::TemporaryFile otherPatchFile { StateJson::patchExtension };

    addPlayedChain(processor);
    addPlayedChain(other);

    other.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, otherPatchFile.getFile().getFullPathName(), nullptr);
    other.getStateInformation(otherState);

    host.playHead.position.setBpm(bpm);
    host.playHead.position.setIsPlaying(true);

    processor.setPlayHead(&host.playHead);
    processor.setNonRealtime(true);
    processor.prepareToPlay(sampleRate, playedBlockSize);

    host.play(1);

    REQUIRE(host.noteOns == 1);
    REQUIRE(host.noteOffs == 0);

    const int otherStateSize = static_cast<int>(otherState.getSize());

    processor.setStateInformation(otherState.getData(), otherStateSize);

    host.play(1);

    CHECK(host.noteOffs == 1);
    CHECK(host.noteOns == 2);

    processor.setPlayHead(nullptr);
}

TEST_CASE("a patch loaded during playback starts from its own first root, even when the old walk's root exists in it", "[playback]")
{
    constexpr int otherPitch = 91;
    constexpr int sharedY    = 400;

    constexpr double sampleRate = 48000.0;

    SequenceTreeAudioProcessor processor;
    SequenceTreeAudioProcessor other;

    HostedPlayback host(processor, sampleRate, playedBlockSize);

    juce::MemoryBlock otherState;

    GraphState& graph      = processor.document.graphState;
    GraphState& otherGraph = other.document.graphState;

    const int removedRoot = createRoot(graph, 0, 0);
    const int playingRoot = createRoot(graph, 0, sharedY);
    const int firstRoot   = createRoot(otherGraph, 0, 0);
    const int sharedRoot  = createRoot(otherGraph, 0, sharedY);

    REQUIRE(sharedRoot == playingRoot);

    graph.removeNode(removedRoot, nullptr);

    setNodePitch(otherGraph, firstRoot, otherPitch);

    rebuildAndPublish(processor);

    other.getStateInformation(otherState);

    host.playHead.position.setBpm(120.0);
    host.playHead.position.setIsPlaying(true);

    processor.setPlayHead(&host.playHead);
    processor.setNonRealtime(true);
    processor.prepareToPlay(sampleRate, playedBlockSize);

    host.play(1);

    REQUIRE(host.noteOns == 1);

    const std::uint64_t generationBefore = processor.snapshots.getPublished()->generation;

    const int otherStateSize = static_cast<int>(otherState.getSize());

    processor.setStateInformation(otherState.getData(), otherStateSize);

    CHECK(processor.snapshots.getPublished()->generation == generationBefore + 1);

    host.play(1);

    CHECK(host.noteOns == 2);
    CHECK(host.noteOffs == 1);

    std::vector<int> pitches;

    for (const auto event : host.midi) {
        if (event.getMessage().isNoteOn()) {
            pitches.push_back(event.getMessage().getNoteNumber());
        }
    }

    CHECK(pitches == std::vector<int> { otherPitch });

    processor.setPlayHead(nullptr);
}

TEST_CASE("loading a patch ends a preview and the walk the preview tool paused", "[playback][preview]")
{
    constexpr double sampleRate = 48000.0;

    SequenceTreeAudioProcessor processor;

    HostedPlayback host(processor, sampleRate, playedBlockSize);

    juce::MemoryBlock state;

    TraversalSession& session = processor.playback.traversalSession;

    addPlayedChain(processor);

    processor.getStateInformation(state);

    const NodeInfo::Id rootId = *processor.snapshots.getPublished()->globalNodes->startRootId;

    host.playHead.position.setBpm(120.0);
    host.playHead.position.setIsPlaying(true);

    processor.setPlayHead(&host.playHead);
    processor.setNonRealtime(true);
    processor.prepareToPlay(sampleRate, playedBlockSize);

    host.play(1);

    session.previewToolActive.store(true);
    session.previewRequests.push({ .kind = EditorCommands::Preview::Kind::Start, .nodeId = rootId, .traversal = {} });

    host.play(1);

    REQUIRE_FALSE(session.traversals.empty());
    REQUIRE_FALSE(session.previewTraversals.empty());

    const int stateSize = static_cast<int>(state.getSize());

    processor.setStateInformation(state.getData(), stateSize);

    host.play(1);

    CHECK(session.traversals.empty());
    CHECK(session.previewTraversals.empty());
    CHECK(host.noteOffs == host.noteOns);

    processor.setPlayHead(nullptr);
}

TEST_CASE("a tempo change inside a block does not count as the host moving", "[playback]")
{
    constexpr double sampleRate    = 48000.0;
    constexpr double slowBpm       = 60.0;
    constexpr double fastBpm       = 300.0;
    constexpr double blockMinutes  = playedBlockSize / sampleRate / 60.0;
    constexpr double beatsAtChange = blockMinutes * (slowBpm + fastBpm) / 2.0;

    SequenceTreeAudioProcessor processor;

    HostedPlayback host(processor, sampleRate, playedBlockSize);

    addPlayedChain(processor);

    host.playHead.position.setBpm(slowBpm);
    host.playHead.position.setIsPlaying(true);

    processor.setPlayHead(&host.playHead);
    processor.setNonRealtime(true);
    processor.prepareToPlay(sampleRate, playedBlockSize);

    host.play(1);

    REQUIRE(host.noteOns == 1);

    host.ppq = beatsAtChange;

    host.playHead.position.setBpm(fastBpm);

    host.play(1);

    CHECK(host.noteOns == 1);
    CHECK(host.noteOffs == 0);

    processor.setPlayHead(nullptr);
}

TEST_CASE("a block of no samples neither ends nor restarts the sounding note", "[playback]")
{
    constexpr double sampleRate = 48000.0;
    constexpr double bpm        = 120.0;

    constexpr int outputChannels = 2;

    SequenceTreeAudioProcessor processor;

    HostedPlayback host(processor, sampleRate, playedBlockSize);

    juce::AudioBuffer<float> emptyBuffer(outputChannels, 0);

    addPlayedChain(processor);

    host.playHead.position.setBpm(bpm);
    host.playHead.position.setIsPlaying(true);

    processor.setPlayHead(&host.playHead);
    processor.setNonRealtime(true);
    processor.prepareToPlay(sampleRate, playedBlockSize);

    host.play(1);

    REQUIRE(host.noteOns == 1);

    processor.processBlock(emptyBuffer, host.midi);

    CHECK(host.midi.isEmpty());

    host.play(1);

    CHECK(host.noteOns == 1);
    CHECK(host.noteOffs == 0);

    processor.setPlayHead(nullptr);
}

TEST_CASE("a host tempo that is not a finite number keeps the tempo the host gave before", "[playback]")
{
    constexpr double sampleRate = 48000.0;
    constexpr double bpm        = 120.0;

    constexpr int playedBlocks = 100;
    constexpr int blocksAfter  = playedBlocks - 1;

    SequenceTreeAudioProcessor steadyProcessor;
    SequenceTreeAudioProcessor brokenProcessor;

    HostedPlayback steadyHost(steadyProcessor, sampleRate, playedBlockSize);
    HostedPlayback brokenHost(brokenProcessor, sampleRate, playedBlockSize);

    addPlayedChain(steadyProcessor);
    addPlayedChain(brokenProcessor);

    steadyHost.playHead.position.setBpm(bpm);
    steadyHost.playHead.position.setIsPlaying(true);
    brokenHost.playHead.position.setBpm(bpm);
    brokenHost.playHead.position.setIsPlaying(true);

    steadyProcessor.setPlayHead(&steadyHost.playHead);
    steadyProcessor.setNonRealtime(true);
    steadyProcessor.prepareToPlay(sampleRate, playedBlockSize);
    brokenProcessor.setPlayHead(&brokenHost.playHead);
    brokenProcessor.setNonRealtime(true);
    brokenProcessor.prepareToPlay(sampleRate, playedBlockSize);

    steadyHost.play(playedBlocks);
    brokenHost.play(1);

    brokenHost.playHead.position.setBpm(std::numeric_limits<double>::infinity());

    brokenHost.play(blocksAfter);

    CHECK(brokenHost.noteOns == steadyHost.noteOns);

    steadyProcessor.setPlayHead(nullptr);
    brokenProcessor.setPlayHead(nullptr);
}

TEST_CASE("a host count-in starts the first note at beat zero inside the block", "[playback]")
{
    constexpr int leadSamples = 128;

    constexpr double sampleRate     = 48000.0;
    constexpr double samplesPerBeat = 24000.0;

    SequenceTreeAudioProcessor processor;

    HostedPlayback host(processor, sampleRate, playedBlockSize);

    addPlayedChain(processor);

    processor.setPlayHead(&host.playHead);
    processor.prepareToPlay(sampleRate, playedBlockSize);

    host.playHead.position.setBpm(120.0);
    host.playHead.position.setIsPlaying(true);

    host.ppq = -(playedBlockSize + leadSamples) / samplesPerBeat;

    host.play(1);

    CHECK(host.midi.isEmpty());

    host.play(1);

    REQUIRE(host.noteOns == 1);
    CHECK((*host.midi.begin()).samplePosition == leadSamples);

    host.play(1);

    CHECK(host.noteOns == 1);
    CHECK(host.noteOffs == 0);

    processor.setPlayHead(nullptr);
}

TEST_CASE("preparing to play again keeps the per-node counts of the walks that carry on through it", "[playback]")
{
    constexpr int blockSize    = 512;
    constexpr int changedBlock = 256;
    constexpr int runId        = 1;
    constexpr int countSoFar   = 3;

    constexpr double sampleRate = 48000.0;

    SequenceTreeAudioProcessor processor;

    GraphState&    graph = processor.document.graphState;
    TraversalPool& walks = processor.playback.traversalSession.traversals;

    const int storedRootId  = createRoot(graph, 0, 0);
    const int storedChildId = createChild(graph, storedRootId, 100, 0);

    const NodeInfo::Id rootId  { storedRootId };
    const NodeInfo::Id childId { storedChildId };

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(rootId);

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    TraversalPool::Instance* const walk = walks.acquire(runId, rootId, rootNode->traversals.front());

    REQUIRE(walk != nullptr);

    walk->logic.childSelector.nodeState.set(NodeStateSlot::Count, childId, countSoFar);

    processor.prepareToPlay(sampleRate, changedBlock);

    REQUIRE(walks.find(runId) == walk);

    CHECK(walk->logic.childSelector.nodeState.get(NodeStateSlot::Count, childId) == countSoFar);
}

TEST_CASE("overlapping notes of one pitch stay audible until the final holder releases", "[playback]")
{
    constexpr int pitch    = 60;
    constexpr int velocity = 80;

    constexpr int retrigger  = 100;
    constexpr int noteLength = 200;
    constexpr int firstEnd   = noteLength;
    constexpr int lastEnd    = retrigger + noteLength;

    constexpr double sampleRate   = 48000.0;
    constexpr double noteLengthMs = noteLength * NodeInfo::millisecondsPerSecond / sampleRate;

    SequenceTreeAudioProcessor processor;

    GraphSnapshot::NodeMap nodes;

    juce::MidiBuffer midi;

    DispatchContext context { nodes, processor.playback.traversalSession.traversals, midi, sampleRate };

    auto& scheduler = processor.playback.eventManager.scheduler;

    GraphSnapshot::Node node;

    const NoteScheduler::NoteTiming first  { .duration = noteLengthMs, .sample = 0.0 };
    const NoteScheduler::NoteTiming second { .duration = noteLengthMs, .sample = retrigger };

    node.notes = { GraphSnapshot::Note { .pitch = pitch, .velocity = velocity } };

    scheduler.scheduleNote(node, NoteScheduler::NoteRole::Voice, NoteScheduler::NoteTrigger::Step, first, context, {});
    scheduler.scheduleNote(node, NoteScheduler::NoteRole::Voice, NoteScheduler::NoteTrigger::Step, second, context, {});

    midi.clear();

    REQUIRE(scheduler.nextToExpire() != nullptr);

    scheduler.expireNext(midi, firstEnd);

    CHECK(midi.isEmpty());

    REQUIRE(scheduler.nextToExpire() != nullptr);

    scheduler.expireNext(midi, lastEnd);

    REQUIRE(midi.getNumEvents() == 1);
    CHECK((*midi.begin()).getMessage().isNoteOff());
    CHECK((*midi.begin()).samplePosition == lastEnd);
}

TEST_CASE("a full traversal pool reports a dropped walk and preserves the existing ones", "[playback]")
{
    constexpr double sampleRate = 48000.0;

    SequenceTreeAudioProcessor processor;

    juce::MidiBuffer midi;

    auto& session = processor.playback.traversalSession;

    addPlayedChain(processor);

    const auto& nodes = rebuildAndPublish(processor);

    DispatchContext context { nodes, session.traversals, midi, sampleRate };

    const NodeInfo::Id root = nodes.startRootId.value();

    const TraversalInfo::Settings settings;

    int acquired = 0;

    while (session.traversals.acquire(session.traversals.nextRunId(), root, settings) != nullptr) {
        ++acquired;
    }

    REQUIRE(acquired > 0);
    REQUIRE_FALSE(processor.bridge.traversalsDropped.load());

    session.startTraversalsFromFirstRoot(context);

    CHECK(processor.bridge.traversalsDropped.load());
    CHECK(std::ranges::distance(session.traversals.entries()) == acquired);
}

TEST_CASE("a loop wrap restores its walk and only replays the distance beyond it", "[playback]")
{
    constexpr double sampleRate  = 48000.0;
    constexpr double loopStart   = 192.0 * sampleRate;
    constexpr double laterTarget = loopStart + playedBlockSize;

    SequenceTreeAudioProcessor processor;

    TraversalSession& session = processor.playback.traversalSession;

    juce::MidiBuffer midi;

    addPlayedChain(processor);

    processor.prepareToPlay(sampleRate, playedBlockSize);

    const Snapshot* const snapshot = processor.snapshots.getPublished();

    DispatchContext context { *snapshot->globalNodes, session.traversals, midi, sampleRate };

    context.graphGeneration = snapshot->generation;
    context.renderedOffline = true;

    session.renderingOffline = true;

    session.setTraversalScript(snapshot->traversalScript.get());

    session.beginReplay(context, loopStart, true);

    REQUIRE(session.continueReplay(context, playedBlockSize, true) == TraversalSession::Playback::Live);

    SECTION("the next wrap is ready at once") {
        session.beginReplay(context, loopStart, true);

        CHECK(session.replayRemainingSamples == 0.0);
    }

    SECTION("a later seek skips the saved prefix") {
        session.beginReplay(context, laterTarget, true);

        CHECK(session.replayRemainingSamples == playedBlockSize);
    }

    SECTION("a graph edit discards the old walk") {
        ++context.graphGeneration;

        session.beginReplay(context, loopStart, true);

        CHECK(session.replayRemainingSamples == loopStart);
    }
}

TEST_CASE("a note preview started while a replay is catching up shows its highlight at once and leaves the replay recording", "[playback]")
{
    constexpr int blockSize = 512;

    constexpr double sampleRate    = 48000.0;
    constexpr double replaySeconds = 60.0;

    SequenceTreeAudioProcessor processor;

    TraversalSession& session = processor.playback.traversalSession;

    juce::MidiBuffer midi;

    std::vector<BridgeCommands::HighlightCommand> shown;

    addPlayedChain(processor);

    processor.prepareToPlay(sampleRate, blockSize);

    const Snapshot* const snapshot = processor.snapshots.getPublished();

    const NodeInfo::Id previewedId = snapshot->globalNodes->startRootId.value();

    const double replayedSamples = replaySeconds * sampleRate;

    DispatchContext context        { *snapshot->globalNodes, session.traversals,        midi, sampleRate };
    DispatchContext previewContext { *snapshot->globalNodes, session.previewTraversals, midi, sampleRate };

    context.graphGeneration = snapshot->generation;

    session.setTraversalScript(snapshot->traversalScript.get());
    session.beginReplay(context, replayedSamples, false);

    REQUIRE(session.playback == TraversalSession::Playback::Replaying);

    processor.bridge.highlights.drain([](const BridgeCommands::HighlightCommand&) {});

    session.previewRequests.push({ EditorCommands::Preview::Kind::Start, previewedId, 1, TraversalInfo::Settings {}, false });
    session.playPreview(previewContext, blockSize);

    processor.bridge.highlights.drain([&shown](const BridgeCommands::HighlightCommand& command) {
        if (command.kind == BridgeCommands::HighlightKind::Show) {
            shown.push_back(command);
        }
    });

    CHECK(std::ranges::any_of(shown, [previewedId](const BridgeCommands::HighlightCommand& command) { return command.nodeId == previewedId; }));
    CHECK(processor.playback.eventManager.writer.delivery == CommandDelivery::Record);
}

TEST_CASE("a replay that is not heard leaves the block's MIDI room to the notes that are", "[playback]")
{
    constexpr int blockSize = 512;

    constexpr double sampleRate    = 48000.0;
    constexpr double replaySeconds = 60.0;

    SequenceTreeAudioProcessor processor;

    TraversalSession& session = processor.playback.traversalSession;
    NoteBudget&       budget  = processor.playback.noteBudget;

    juce::MidiBuffer midi;

    const double replaySamples = replaySeconds * sampleRate;

    addPlayedChain(processor);

    processor.prepareToPlay(sampleRate, blockSize);

    const Snapshot* const snapshot = processor.snapshots.getPublished();

    DispatchContext context { *snapshot->globalNodes, session.traversals, midi, sampleRate };

    context.graphGeneration  = snapshot->generation;
    budget.blockBytes        = 0;
    session.renderingOffline = true;
    session.beginReplay(context, replaySamples, true);
    session.continueReplay(context, blockSize, true);

    REQUIRE(session.playback == TraversalSession::Playback::Live);

    CHECK(budget.blockBytes == 0);
}

TEST_CASE("starting the host after a replay made while it was stopped plays on from the replayed walk without replaying again", "[playback]")
{
    constexpr int blockSize = 512;

    constexpr double sampleRate = 48000.0;
    constexpr double hostBpm    = 120.0;
    constexpr double jumpedPpq  = 16.0;

    SequenceTreeAudioProcessor processor;

    PlaybackEngine&   playback = processor.playback;
    TraversalSession& session  = playback.traversalSession;

    HostPlayHead playHead;

    juce::MidiBuffer midi;

    std::vector<int> replayedRunIds;
    std::vector<int> resumedRunIds;

    const PlaybackEngine::BlockInfo block { .playHead = &playHead, .numSamples = blockSize, .followsHost = true, .syncedToHost = true, .offline = true };

    addPlayedChain(processor);

    processor.prepareToPlay(sampleRate, blockSize);

    playHead.position.setBpm(hostBpm);
    playHead.position.setIsPlaying(false);
    playHead.position.setPpqPosition(0.0);

    playback.processBlock(processor.snapshots.getPublished(), midi, block);

    playHead.position.setPpqPosition(jumpedPpq);

    playback.processBlock(processor.snapshots.getPublished(), midi, block);

    for (const auto& [runId, instance] : session.traversals.entries()) {
        replayedRunIds.push_back(runId);
    }

    playHead.position.setIsPlaying(true);

    playback.processBlock(processor.snapshots.getPublished(), midi, block);

    for (const auto& [runId, instance] : session.traversals.entries()) {
        resumedRunIds.push_back(runId);
    }

    REQUIRE_FALSE(replayedRunIds.empty());

    CHECK(session.playback == TraversalSession::Playback::Live);
    CHECK(resumedRunIds == replayedRunIds);
}

TEST_CASE("starting the host after it was stopped and moved back to the start plays the first root's note at once", "[playback]")
{
    constexpr int blockSize    = 512;
    constexpr int playedBlocks = 100;

    constexpr double sampleRate = 48000.0;
    constexpr double hostBpm    = 120.0;
    constexpr double startPpq   = 0.0;

    constexpr float syncedToHost = 1.0f;

    SequenceTreeAudioProcessor processor;

    HostedPlayback host(processor, sampleRate, blockSize);

    std::vector<int> pitchesAtStart;

    addPlayedChain(processor);

    const GraphSnapshot::NodeMap& nodes = *processor.snapshots.getPublished()->globalNodes;

    const int rootPitch = nodes.find(nodes.startRootId)->notes.front().pitch;

    processor.hostSyncParameter.store(syncedToHost);

    host.playHead.position.setIsPlaying(true);
    host.playHead.position.setBpm(hostBpm);

    processor.setPlayHead(&host.playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    host.midi.ensureSize(NoteBudget::hostReserveBytes);

    host.play(playedBlocks);

    host.playHead.position.setIsPlaying(false);

    host.play(1);

    host.ppq = startPpq;

    host.play(1);

    host.playHead.position.setIsPlaying(true);

    host.play(1);

    for (const auto event : host.midi) {
        const juce::MidiMessage message = event.getMessage();

        if (message.isNoteOn() && event.samplePosition == 0) {
            pitchesAtStart.push_back(message.getNoteNumber());
        }
    }

    processor.setPlayHead(nullptr);

    CHECK(pitchesAtStart == std::vector<int> { rootPitch });
}

TEST_CASE("resuming after a pause sends nothing for a note whose node was deleted while paused", "[playback]")
{
    constexpr int deletedNodeId = 1;
    constexpr int noteDuration  = 1000;
    constexpr int blockSize     = 512;

    constexpr double sampleRate = 48000.0;

    SequenceTreeAudioProcessor processor;

    TraversalSession& session      = processor.playback.traversalSession;
    EventManager&     eventManager = processor.playback.eventManager;

    TraversalPool pool(1, 1);

    juce::MidiBuffer midi;

    GraphSnapshot::NodeMap nodesAfterDelete;

    GraphSnapshot::Node deletedNode;

    NoteScheduler::NoteTiming timing;

    NoteScheduler::NoteVoicing voicing;

    const DispatchContext resumedBlock { nodesAfterDelete, pool, midi, sampleRate };

    deletedNode.nodeID = NodeInfo::Id { deletedNodeId };
    timing.duration    = noteDuration;

    eventManager.scheduler.scheduleNote(deletedNode, NoteScheduler::NoteRole::Stepping, NoteScheduler::NoteTrigger::Step, timing, resumedBlock, voicing);

    session.suspendActiveNotes(midi);

    midi.clear();

    eventManager.scheduler.resumeNotes(resumedBlock);

    eventManager.processEvents(blockSize, resumedBlock);

    CHECK(midi.getNumEvents() == 0);
}

TEST_CASE("a note whose node is deleted after its first block is ended by the first block that plays the changed graph", "[audio]")
{
    constexpr int childOffset  = 100;
    constexpr int runId        = 1;
    constexpr int poolCapacity = 4;
    constexpr int blockSize    = 512;

    constexpr double sampleRate        = 48000.0;
    constexpr double noteLengthSamples = 1.0e9;

    SequenceTreeAudioProcessor processor;

    GraphState&   graph        = processor.document.graphState;
    EventManager& eventManager = processor.playback.eventManager;

    TraversalPool pool(poolCapacity, NodeRowSlab::previewRowCapacity);

    juce::MidiBuffer midi;

    NoteScheduler::ActiveNote heldNote;

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, childOffset, 0);

    const NodeInfo::Id childNodeId { childId };

    auto isNoteOfDeletedNode = [childNodeId](const NoteScheduler::ActiveNote& note) { return note.nodeId == childNodeId; };

    const GraphSnapshot::NodeMap& playedNodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = playedNodes.find(NodeInfo::Id { rootId });

    DispatchContext playedBlock { playedNodes, pool, midi, sampleRate };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    TraversalPool::Instance* const walk = pool.acquire(runId, rootNode->nodeID, rootNode->traversals.front());

    REQUIRE(walk != nullptr);

    walk->logic.begin(playedNodes, childNodeId, rootNode->graphLoopLimit);

    heldNote.runId              = runId;
    heldNote.nodeId             = childNodeId;
    heldNote.remainingSamples   = noteLengthSamples;
    playedBlock.graphGeneration = processor.snapshots.getPublished()->generation;

    eventManager.scheduler.restoreNote(heldNote);

    eventManager.processEvents(blockSize, playedBlock);

    REQUIRE(std::ranges::any_of(eventManager.scheduler.notes, isNoteOfDeletedNode));

    graph.removeNode(childId, nullptr);

    const GraphSnapshot::NodeMap& editedNodes = rebuildAndPublish(processor);

    DispatchContext editedBlock { editedNodes, pool, midi, sampleRate };

    editedBlock.graphGeneration = processor.snapshots.getPublished()->generation;

    eventManager.processEvents(blockSize, editedBlock);

    CHECK(std::ranges::none_of(eventManager.scheduler.notes, isNoteOfDeletedNode));
}

TEST_CASE("two notes joined by chord arrows both ways each sound once", "[graph][playback]")
{
    constexpr int firstPitch  = 61;
    constexpr int secondPitch = 66;

    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    std::map<std::pair<int, int>, int> strikes;

    const int rootId   = createRoot(graph, 0, 0);
    const int firstId  = createChild(graph, rootId, 200, 0);
    const int secondId = createChild(graph, firstId, 200, 100);

    graph.connectNodes(secondId, firstId, nullptr);

    setNodePitch(graph, firstId, firstPitch);
    setNodePitch(graph, secondId, secondPitch);

    rebuildAndPublish(processor);

    for (const PlayedNote& note : playProcessor(processor)) {
        ++strikes[{ note.sample, note.pitch }];
    }

    const auto strikesTwice = [](const auto& strike) { return strike.second > 1; };
    const auto isChordNote  = [](const auto& strike) { return strike.first.second == secondPitch; };

    CHECK(std::ranges::none_of(strikes, strikesTwice));
    CHECK(std::ranges::any_of(strikes, isChordNote));
}

TEST_CASE("a stop flag ends the traversal it names after its arrow's delay, wherever that traversal is playing", "[graph][playback]")
{
    constexpr int startedType  = 2;
    constexpr int startedPitch = 71;
    constexpr int stopNoteAt   = 48000;
    constexpr int stopDelay    = 24000;

    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    NodeFactory factory(graph, nullptr);

    std::vector<int> startedNotes;

    const int rootId      = createRoot(graph, 0, 0);
    const int startHostId = createChild(graph, rootId, 200, 0);
    const int stopHostId  = createChild(graph, startHostId, 400, 0);
    const int otherRootId = createRoot(graph, 0, 1200);
    const int otherStepId = createChild(graph, otherRootId, 60, 1200);

    juce::ValueTree startFlag = factory.createTraversalFlagNode(startHostId, NodeInfo::Position { 220, 200, 25 });
    juce::ValueTree stopFlag  = factory.createTraversalFlagNode(stopHostId, NodeInfo::Position { 600, 200, 25 });

    const int startFlagId = startFlag.getProperty(KitUI::CanvasIdentifiers::Id);

    graph.connectNodes(startFlagId, otherRootId, nullptr);

    startFlag.setProperty(ValueTreeIdentifiers::TraversalFlagValue, startedType, nullptr);
    stopFlag.setProperty(ValueTreeIdentifiers::TraversalFlagValue, -startedType, nullptr);
    stopFlag.setProperty(ValueTreeIdentifiers::TraversalInstance, startFlag.getProperty(ValueTreeIdentifiers::TraversalInstance), nullptr);

    graph.getNode(rootId).setProperty(ValueTreeIdentifiers::LoopLimit, 1, nullptr);

    setNodePitch(graph, otherRootId, startedPitch);
    setNodePitch(graph, otherStepId, startedPitch);

    rebuildAndPublish(processor);

    for (const PlayedNote& note : playProcessor(processor)) {
        if (note.pitch == startedPitch) {
            startedNotes.push_back(note.sample);
        }
    }

    REQUIRE_FALSE(startedNotes.empty());

    CHECK(startedNotes.back() > stopNoteAt);
    CHECK(startedNotes.back() <= stopNoteAt + stopDelay);
}

TEST_CASE("a flag with a probability of 0 never fires", "[graph][playback]")
{
    constexpr int startedType  = 2;
    constexpr int startedPitch = 71;

    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    NodeFactory factory(graph, nullptr);

    const int rootId      = createRoot(graph, 0, 0);
    const int hostId      = createChild(graph, rootId, 200, 0);
    const int otherRootId = createRoot(graph, 0, 1200);

    juce::ValueTree flag = factory.createTraversalFlagNode(hostId, NodeInfo::Position { 220, 200, 25 });

    const int flagId = flag.getProperty(KitUI::CanvasIdentifiers::Id);

    graph.connectNodes(flagId, otherRootId, nullptr);

    flag.setProperty(ValueTreeIdentifiers::TraversalFlagValue, startedType, nullptr);
    flag.setProperty(ValueTreeIdentifiers::Probability, 0, nullptr);

    setNodePitch(graph, otherRootId, startedPitch);

    rebuildAndPublish(processor);

    const std::vector<PlayedNote> played = playProcessor(processor);

    const auto isStartedNote = [](const PlayedNote& note) { return note.pitch == startedPitch; };

    CHECK_FALSE(played.empty());
    CHECK(std::ranges::none_of(played, isStartedNote));
}

TEST_CASE("a delayed flag that finds every waiting place taken starts its traversal at once and raises the warning", "[playback]")
{
    constexpr int flagTraversalType = 2;
    constexpr int poolCapacity      = 4;
    constexpr int hostCount         = 1;

    constexpr double sampleRate = 48000.0;

    SequenceTreeAudioProcessor processor;

    GraphState&    graph         = processor.document.graphState;
    FlagScheduler& flagScheduler = processor.playback.eventManager.dispatcher.flagScheduler;

    NodeFactory factory(graph, nullptr);

    TraversalPool pool(poolCapacity, NodeRowSlab::previewRowCapacity);

    juce::MidiBuffer midi;

    NodeRowSlab rows(NodeRowSlab::previewRowCapacity);

    TraversalLogic host;

    const int rootId = createRoot(graph, 0, 0);
    const int stepId = createChild(graph, rootId, 200, 0);

    juce::ValueTree flag = factory.createTraversalFlagNode(stepId, NodeInfo::Position { 400, 0, 25 });

    flag.setProperty(ValueTreeIdentifiers::TraversalFlagValue, flagTraversalType, nullptr);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const stepNode = nodes.find(NodeInfo::Id { stepId });

    const DispatchContext context { nodes, pool, midi, sampleRate };

    REQUIRE(stepNode != nullptr);

    for (FlagScheduler::PendingFlag& waiting : flagScheduler.pendingFlags) {
        waiting.active = true;
    }

    host.childSelector.nodeState.bind(rows, 0);

    host.reset(NodeInfo::Id { rootId }, TraversalInfo::Settings {});

    flagScheduler.dispatchFlags({ .node = *stepNode, .traversal = host }, hostCount, context);

    CHECK(processor.bridge.flagStartsRushed.load());
    CHECK_FALSE(pool.empty());
}
