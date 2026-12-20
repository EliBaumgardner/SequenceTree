#include <catch2/catch_test_macros.hpp>
#include <juce_audio_processors/juce_audio_processors.h>

import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

TEST_CASE("a note that finds every note slot taken raises the dropped-notes warning", "[playback]")
{
    constexpr NodeInfo::Id playedNodeId { 1 };

    constexpr double sampleRate = 48000.0;

    SequenceTreeAudioProcessor processor;

    NoteScheduler& scheduler = processor.playback.eventManager.scheduler;
    NoteBudget&    budget    = processor.playback.noteBudget;

    TraversalPool pool(1, 1);

    juce::MidiBuffer midi;

    GraphSnapshot::NodeMap nodes;

    GraphSnapshot::Node node;

    NoteScheduler::ActiveNote heldNote;

    NoteScheduler::NoteTiming timing;

    NoteScheduler::NoteVoicing voicing;

    const DispatchContext context { nodes, pool, midi, sampleRate };

    const std::size_t noteSlots = scheduler.activeNotes.capacity();

    node.nodeID         = playedNodeId;
    heldNote.sound      = NoteScheduler::Sound::Silent;
    budget.notesDropped = false;

    for (std::size_t slot = 0; slot < noteSlots; ++slot) {
        scheduler.activeNotes.push(heldNote);
    }

    scheduler.scheduleNote(node, NoteScheduler::NoteRole::Stepping, NoteScheduler::NoteTrigger::Step, timing, context, voicing);

    CHECK(budget.notesDropped);
}

TEST_CASE("a walk whose next note finds every note slot taken ends instead of waiting for a note that never sounds", "[playback]")
{
    constexpr int runId        = 1;
    constexpr int poolCapacity = 4;
    constexpr int blockSize    = 512;

    constexpr double sampleRate = 48000.0;

    SequenceTreeAudioProcessor processor;

    GraphState&   graph        = processor.document.graphState;
    EventManager& eventManager = processor.playback.eventManager;

    TraversalPool pool(poolCapacity, NodeRowSlab::previewRowCapacity);

    juce::MidiBuffer midi;

    NoteScheduler::ActiveNote heldNote;

    const int rootId = createRoot(graph, 0, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(NodeInfo::Id { rootId });

    const DispatchContext context { nodes, pool, midi, sampleRate };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    TraversalPool::Instance* const walk = pool.acquire(runId, rootNode->nodeID, rootNode->traversals.front());

    REQUIRE(walk != nullptr);

    walk->logic.begin(nodes, rootNode->nodeID, rootNode->graphLoopLimit);

    const std::size_t noteSlots = eventManager.scheduler.activeNotes.capacity();

    heldNote.sound = NoteScheduler::Sound::Silent;

    for (std::size_t slot = 0; slot < noteSlots; ++slot) {
        eventManager.scheduler.activeNotes.push(heldNote);
    }

    eventManager.dispatcher.pushNote(*rootNode, runId, context, 0.0);

    CHECK(pool.find(runId) == nullptr);
}

TEST_CASE("a chord wider than a block's MIDI room drops its extra voices, stays inside the host's reserve and leaves no note sounding", "[playback]")
{
    constexpr double sampleRate = 48000.0;

    constexpr int blockSize     = 512;
    constexpr int playedBlocks  = 50;
    constexpr int stoppedBlocks = 5;
    constexpr int chordVoices   = 400;
    constexpr int voiceSpacing  = 10;

    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    HostedPlayback host(processor, sampleRate, blockSize);

    const int rootId = createRoot(graph, 0, 0);

    for (int voice = 1; voice <= chordVoices; ++voice) {
        const int voiceY = voice * voiceSpacing;

        createChild(graph, rootId, 0, voiceY);
    }

    rebuildAndPublish(processor);

    host.playHead.position.setIsPlaying(true);
    host.playHead.position.setBpm(120.0);

    processor.setPlayHead(&host.playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    host.midi.ensureSize(NoteBudget::hostReserveBytes);

    host.play(playedBlocks);

    host.playHead.position.setIsPlaying(false);

    host.play(stoppedBlocks);

    processor.setPlayHead(nullptr);

    CHECK(host.noteOns > 0);
    CHECK(host.noteOns < chordVoices);
    CHECK(host.noteOffs == host.noteOns);
    CHECK(host.largestBlockBytes <= NoteBudget::hostReserveBytes);
    CHECK(processor.bridge.notesDropped.load());
}

TEST_CASE("a block with more notes due than it may work through plays the rest at the start of the next block and raises the late-notes flag", "[playback]")
{
    constexpr int childOffset = 100;
    constexpr int runId       = 1;
    constexpr int lateBlock   = EventManager::maxEventsPerBlock + 2;

    constexpr double sampleRate        = 48000.0;
    constexpr double oneSampleNoteRate = 1.0;

    SequenceTreeAudioProcessor processor;

    GraphState&   graph        = processor.document.graphState;
    EventManager& eventManager = processor.playback.eventManager;
    NoteBudget&   budget       = processor.playback.noteBudget;

    TraversalPool pool(1, NodeRowSlab::previewRowCapacity);

    juce::MidiBuffer firstBlockMidi;
    juce::MidiBuffer secondBlockMidi;

    const int rootId = createRoot(graph, 0, 0);

    createChild(graph, rootId, childOffset, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(NodeInfo::Id { rootId });

    const DispatchContext firstBlock  { nodes, pool, firstBlockMidi, oneSampleNoteRate };
    const DispatchContext secondBlock { nodes, pool, secondBlockMidi, oneSampleNoteRate };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, lateBlock);

    TraversalPool::Instance* const walk = pool.acquire(runId, rootNode->nodeID, rootNode->traversals.front());

    REQUIRE(walk != nullptr);

    walk->logic.begin(nodes, rootNode->nodeID, rootNode->graphLoopLimit);

    budget.eventsDeferred = false;

    eventManager.dispatcher.pushNote(*rootNode, runId, firstBlock, 0.0);

    eventManager.processEvents(lateBlock, firstBlock);

    CHECK(budget.eventsDeferred);

    budget.blockBytes = 0;

    eventManager.processEvents(lateBlock, secondBlock);

    REQUIRE(secondBlockMidi.getNumEvents() > 0);

    CHECK(secondBlockMidi.getFirstEventTime() == 0);
}

TEST_CASE("a block whose notes due fill exactly the passes it may make raises no late-notes flag", "[playback]")
{
    constexpr int childOffset = 100;
    constexpr int runId       = 1;
    constexpr int fullBlock   = EventManager::maxEventsPerBlock + 1;

    constexpr double sampleRate        = 48000.0;
    constexpr double oneSampleNoteRate = 1.0;

    SequenceTreeAudioProcessor processor;

    GraphState&   graph        = processor.document.graphState;
    EventManager& eventManager = processor.playback.eventManager;
    NoteBudget&   budget       = processor.playback.noteBudget;

    TraversalPool pool(1, NodeRowSlab::previewRowCapacity);

    juce::MidiBuffer midi;

    const int rootId = createRoot(graph, 0, 0);

    createChild(graph, rootId, childOffset, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(NodeInfo::Id { rootId });

    const DispatchContext context { nodes, pool, midi, oneSampleNoteRate };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, fullBlock);

    TraversalPool::Instance* const walk = pool.acquire(runId, rootNode->nodeID, rootNode->traversals.front());

    REQUIRE(walk != nullptr);

    walk->logic.begin(nodes, rootNode->nodeID, rootNode->graphLoopLimit);

    budget.eventsDeferred = false;

    eventManager.dispatcher.pushNote(*rootNode, runId, context, 0.0);

    eventManager.processEvents(fullBlock, context);

    CHECK_FALSE(budget.eventsDeferred);
}

TEST_CASE("a played block with more notes due than it may work through raises the late-notes warning on the bridge", "[playback]")
{
    constexpr int childOffset   = 100;
    constexpr int longBlockSize = EventManager::maxEventsPerBlock * 2;

    constexpr double oneSampleNoteRate = 1.0;
    constexpr double hostBpm           = 120.0;

    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    HostPlayHead playHead;

    juce::AudioBuffer<float> buffer(2, longBlockSize);

    juce::MidiBuffer midi;

    const int rootId = createRoot(graph, 0, 0);

    createChild(graph, rootId, childOffset, 0);

    rebuildAndPublish(processor);

    playHead.position.setIsPlaying(true);
    playHead.position.setBpm(hostBpm);
    playHead.position.setPpqPosition(0.0);

    processor.setPlayHead(&playHead);
    processor.prepareToPlay(oneSampleNoteRate, longBlockSize);
    processor.processBlock(buffer, midi);
    processor.setPlayHead(nullptr);

    CHECK(processor.bridge.eventsDeferred.load());
}
