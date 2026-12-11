#include <catch2/catch_test_macros.hpp>

#include "Processor/PluginProcessor.h"
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>
#include "Core/Traversal/TraversalLogic.h"
#include "Core/Traversal/TraversalPool.h"
#include "Processor/Document/Graph/NodeFactory.h"
#include "Support/ProcessorHarness.h"
#include "Support/GraphBuilders.h"

#include <vector>
#include <algorithm>

static void addEveryPlaybackMechanic(SequenceTreeAudioProcessor& processor)
{
    constexpr int flagTraversalType = 2;

    GraphState& graph = processor.document.graphState;

    NodeFactory factory(graph, nullptr);

    const int rootId      = createRoot(graph, 0, 0);
    const int hostId      = createChild(graph, rootId, 200, 0);
    const int stepId      = createChild(graph, hostId, 440, 0);
    const int chordId     = createChild(graph, hostId, 200, 160);
    const int otherRootId = createRoot(graph, 0, 1200);
    const int otherStepId = createChild(graph, otherRootId, 240, 1200);

    const juce::ValueTree alternative   = factory.createNode(hostId, ValueTreeIdentifiers::AlternativeNodeData, NodeInfo::Position { 200, 300, 25 });
    const juce::ValueTree flag          = factory.createTraversalFlagNode(stepId, NodeInfo::Position { 600, 0, 25 });
    const juce::ValueTree modulatorRoot = factory.createModulatorNode(NodeInfo::Kind::ModulatorRoot, rootId, NodeInfo::Position { 0, 400, 25 });

    const int alternativeId   = alternative.getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int modulatorRootId = modulatorRoot.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    factory.createModulatorNode(NodeInfo::Kind::Modulator, modulatorRootId, NodeInfo::Position { 200, 400, 25 });
    factory.createDanglingArrow(graph.getNode(stepId), { 200, 0 }, ArrowInfo::Settings {});

    graph.connectNodes(stepId, otherRootId, nullptr);

    juce::ValueTree(flag).setProperty(ValueTreeIdentifiers::TraversalFlagValue, flagTraversalType, nullptr);

    setNodePitch(graph, hostId, 62);
    setNodePitch(graph, stepId, 64);
    setNodePitch(graph, chordId, 67);
    setNodePitch(graph, alternativeId, 69);
    setNodePitch(graph, otherStepId, 71);

    rebuildAndPublish(processor);
}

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
    constexpr int deletedNodeId = 999;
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

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, childOffset, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(rootId);

    const DispatchContext context { nodes, pool, midi, sampleRate };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    TraversalPool::Instance* const orphanedWalk = pool.acquire(orphanedRunId, rootId, rootNode->traversals.front());
    TraversalPool::Instance* const keptWalk     = pool.acquire(keptRunId, rootId, rootNode->traversals.front());

    REQUIRE(orphanedWalk != nullptr);
    REQUIRE(keptWalk != nullptr);

    orphanedWalk->logic.primary.target = deletedNodeId;
    orphanedWalk->logic.state          = TraversalLogic::TraversalState::Active;
    keptWalk->logic.primary.target     = childId;
    keptWalk->logic.state              = TraversalLogic::TraversalState::Active;
    orphanedNote.runId                 = orphanedRunId;
    orphanedNote.nodeId                = deletedNodeId;
    orphanedNote.remainingSamples      = noteLengthSamples;
    keptNote.runId                     = keptRunId;
    keptNote.nodeId                    = childId;
    keptNote.remainingSamples          = noteLengthSamples;

    eventManager.scheduler.activeNotes.push(orphanedNote);
    eventManager.scheduler.activeNotes.push(keptNote);

    eventManager.processEvents(blockSize, context);

    CHECK(orphanedWalk->logic.primary.target != deletedNodeId);
    CHECK(keptWalk->logic.primary.target == childId);
}

TEST_CASE("a connection trigger whose target root was deleted is dropped without restarting the walk that fired it", "[audio]")
{
    constexpr int childOffset       = 100;
    constexpr int deletedRootId     = 999;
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

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, childOffset, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(rootId);

    const DispatchContext context { nodes, pool, midi, sampleRate };

    auto isStepNoteOfWalk = [](const NoteScheduler::ActiveNote& note) { return note.runId == runId && ! note.isConnectionTrigger; };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    TraversalPool::Instance* const walk = pool.acquire(runId, rootId, rootNode->traversals.front());

    REQUIRE(walk != nullptr);

    walk->logic.primary.target            = childId;
    walk->logic.state                     = TraversalLogic::TraversalState::Active;
    steppingNote.runId                    = runId;
    steppingNote.nodeId                   = childId;
    steppingNote.remainingSamples         = noteLengthSamples;
    connectionTrigger.runId               = runId;
    connectionTrigger.nodeId              = deletedRootId;
    connectionTrigger.nodeType            = NodeInfo::Kind::Root;
    connectionTrigger.isConnectionTrigger = true;
    connectionTrigger.remainingSamples    = noteLengthSamples;

    eventManager.scheduler.activeNotes.push(steppingNote);
    eventManager.scheduler.activeNotes.push(connectionTrigger);

    eventManager.processEvents(blockSize, context);

    const auto stepNotes = std::ranges::count_if(eventManager.scheduler.activeNotes, isStepNoteOfWalk);

    CHECK(walk->logic.primary.target == childId);
    CHECK(stepNotes == expectedStepNotes);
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

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, 100, 0);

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
    session.beginReplay(context, replaySamples);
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

    auto isNoteOfDeletedNode = [childId](const NoteScheduler::ActiveNote& note) { return note.nodeId == childId; };

    const GraphSnapshot::NodeMap& playedNodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = playedNodes.find(rootId);

    DispatchContext playedBlock { playedNodes, pool, midi, sampleRate };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    TraversalPool::Instance* const walk = pool.acquire(runId, rootId, rootNode->traversals.front());

    REQUIRE(walk != nullptr);

    walk->logic.primary.target   = childId;
    walk->logic.state            = TraversalLogic::TraversalState::Active;
    heldNote.runId               = runId;
    heldNote.nodeId              = childId;
    heldNote.remainingSamples    = noteLengthSamples;
    playedBlock.graphGeneration  = processor.snapshots.getPublished()->generation;

    eventManager.scheduler.activeNotes.push(heldNote);

    eventManager.processEvents(blockSize, playedBlock);

    REQUIRE(std::ranges::any_of(eventManager.scheduler.activeNotes, isNoteOfDeletedNode));

    graph.removeNode(childId, nullptr);

    const GraphSnapshot::NodeMap& editedNodes = rebuildAndPublish(processor);

    DispatchContext editedBlock { editedNodes, pool, midi, sampleRate };

    editedBlock.graphGeneration = processor.snapshots.getPublished()->generation;

    eventManager.processEvents(blockSize, editedBlock);

    CHECK(std::ranges::none_of(eventManager.scheduler.activeNotes, isNoteOfDeletedNode));
}

TEST_CASE("a delayed flag that finds every waiting place taken starts its traversal at once and raises the warning", "[playback]")
{
    constexpr int flagTraversalType = 2;
    constexpr int poolCapacity      = 4;
    constexpr int hostRunId         = 1;
    constexpr int hostCount         = 1;

    constexpr double sampleRate = 48000.0;

    SequenceTreeAudioProcessor processor;

    GraphState&    graph         = processor.document.graphState;
    FlagScheduler& flagScheduler = processor.playback.eventManager.dispatcher.flagScheduler;

    NodeFactory factory(graph, nullptr);

    TraversalPool pool(poolCapacity, NodeRowSlab::previewRowCapacity);

    juce::MidiBuffer midi;

    NoteScheduler::NoteTiming timing;

    const int rootId = createRoot(graph, 0, 0);
    const int stepId = createChild(graph, rootId, 200, 0);

    juce::ValueTree flag = factory.createTraversalFlagNode(stepId, NodeInfo::Position { 400, 0, 25 });

    flag.setProperty(ValueTreeIdentifiers::TraversalFlagValue, flagTraversalType, nullptr);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const stepNode = nodes.find(stepId);

    const DispatchContext context { nodes, pool, midi, sampleRate };

    REQUIRE(stepNode != nullptr);

    for (FlagScheduler::PendingStart& waiting : flagScheduler.pendingStarts) {
        waiting.active = true;
    }

    timing.runId = hostRunId;

    flagScheduler.dispatchFlags(*stepNode, TraversalInfo::Key {}, hostCount, timing, context);

    CHECK(processor.bridge.flagStartsRushed.load());
    CHECK_FALSE(pool.empty());
}
