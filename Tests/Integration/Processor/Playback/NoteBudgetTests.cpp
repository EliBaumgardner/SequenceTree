#include <catch2/catch_test_macros.hpp>

#include "Processor/PluginProcessor.h"
#include "Processor/Document/Graph/GraphState.h"
#include "Core/Traversal/TraversalPool.h"
#include "Support/ProcessorHarness.h"
#include "Support/GraphBuilders.h"

#include <vector>

TEST_CASE("a note that finds every note slot taken raises the dropped-notes warning", "[playback]")
{
    constexpr int playedNodeId = 1;

    constexpr double sampleRate = 48000.0;

    SequenceTreeAudioProcessor processor;

    NoteScheduler& scheduler = processor.playback.eventManager.scheduler;
    NoteBudget&    budget    = processor.playback.noteBudget;

    TraversalPool pool(1, 1, NativeTraversalRule::instance());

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

    scheduler.activeNotes.assign(noteSlots, heldNote);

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

    TraversalPool pool(poolCapacity, NodeRowSlab::previewRowCapacity, NativeTraversalRule::instance());

    juce::MidiBuffer midi;

    NoteScheduler::ActiveNote heldNote;

    const int rootId = createRoot(graph, 0, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(rootId);

    const DispatchContext context { nodes, pool, midi, sampleRate };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    TraversalPool::Instance* const walk = pool.acquire(runId, rootId, rootNode->traversals.front());

    REQUIRE(walk != nullptr);

    walk->logic.begin(nodes, rootId, rootNode->graphLoopLimit);

    const std::size_t noteSlots = eventManager.scheduler.activeNotes.capacity();

    heldNote.sound = NoteScheduler::Sound::Silent;

    eventManager.scheduler.activeNotes.assign(noteSlots, heldNote);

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
    constexpr int blockSize   = 512;
    constexpr int playedPitch = 60;

    constexpr double sampleRate       = 48000.0;
    constexpr double earlyVoiceSample = 10.0;
    constexpr double lateVoiceSample  = 20.0;

    constexpr std::size_t earlyVoiceCount = EventManager::maxEventsPerBlock;

    SequenceTreeAudioProcessor processor;

    GraphState&   graph        = processor.document.graphState;
    EventManager& eventManager = processor.playback.eventManager;
    NoteBudget&   budget       = processor.playback.noteBudget;

    TraversalPool pool(1, 1, NativeTraversalRule::instance());

    juce::MidiBuffer firstBlockMidi;
    juce::MidiBuffer secondBlockMidi;

    NoteScheduler::ActiveNote earlyVoice;
    NoteScheduler::ActiveNote lateVoice;

    const int rootId = createRoot(graph, 0, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const DispatchContext firstBlock  { nodes, pool, firstBlockMidi, sampleRate };
    const DispatchContext secondBlock { nodes, pool, secondBlockMidi, sampleRate };

    processor.prepareToPlay(sampleRate, blockSize);

    earlyVoice.role             = NoteScheduler::NoteRole::ChordVoice;
    earlyVoice.nodeId           = rootId;
    earlyVoice.remainingSamples = earlyVoiceSample;
    earlyVoice.sound            = NoteScheduler::Sound::Silent;
    lateVoice.role              = NoteScheduler::NoteRole::ChordVoice;
    lateVoice.nodeId            = rootId;
    lateVoice.remainingSamples  = lateVoiceSample;
    lateVoice.event.pitch       = playedPitch;
    budget.soundingNotes        = 1;
    budget.eventsDeferred       = false;

    eventManager.scheduler.activeNotes.assign(earlyVoiceCount, earlyVoice);
    eventManager.scheduler.activeNotes.push_back(lateVoice);

    eventManager.processEvents(blockSize, firstBlock);

    REQUIRE(eventManager.scheduler.activeNotes.size() == 1);

    CHECK(budget.eventsDeferred);
    CHECK(firstBlockMidi.isEmpty());

    budget.eventsDeferred = false;

    eventManager.processEvents(blockSize, secondBlock);

    REQUIRE(secondBlockMidi.getNumEvents() == 1);

    CHECK_FALSE(budget.eventsDeferred);

    CHECK(eventManager.scheduler.activeNotes.empty());
    CHECK(secondBlockMidi.getFirstEventTime() == 0);
}

TEST_CASE("a block whose notes due fill exactly the passes it may make raises no late-notes flag", "[playback]")
{
    constexpr int blockSize = 512;

    constexpr double sampleRate       = 48000.0;
    constexpr double earlyVoiceSample = 10.0;

    constexpr std::size_t dueVoiceCount = EventManager::maxEventsPerBlock;

    SequenceTreeAudioProcessor processor;

    GraphState&   graph        = processor.document.graphState;
    EventManager& eventManager = processor.playback.eventManager;
    NoteBudget&   budget       = processor.playback.noteBudget;

    TraversalPool pool(1, 1, NativeTraversalRule::instance());

    juce::MidiBuffer midi;

    NoteScheduler::ActiveNote dueVoice;

    const int rootId = createRoot(graph, 0, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const DispatchContext context { nodes, pool, midi, sampleRate };

    processor.prepareToPlay(sampleRate, blockSize);

    dueVoice.role             = NoteScheduler::NoteRole::ChordVoice;
    dueVoice.nodeId           = rootId;
    dueVoice.remainingSamples = earlyVoiceSample;
    dueVoice.sound            = NoteScheduler::Sound::Silent;
    budget.eventsDeferred     = false;

    eventManager.scheduler.activeNotes.assign(dueVoiceCount, dueVoice);

    eventManager.processEvents(blockSize, context);

    CHECK_FALSE(budget.eventsDeferred);

    CHECK(eventManager.scheduler.activeNotes.empty());
}

TEST_CASE("a played block with more notes due than it may work through raises the late-notes warning on the bridge", "[playback]")
{
    constexpr int blockSize = 512;

    constexpr double sampleRate       = 48000.0;
    constexpr double hostBpm          = 120.0;
    constexpr double secondsPerMinute = 60.0;
    constexpr double earlyVoiceSample = 10.0;
    constexpr double secondBlockPpq   = blockSize / sampleRate * hostBpm / secondsPerMinute;

    constexpr std::size_t dueVoiceCount = EventManager::maxEventsPerBlock + 1;

    SequenceTreeAudioProcessor processor;

    GraphState&                             graph       = processor.document.graphState;
    std::vector<NoteScheduler::ActiveNote>& activeNotes =processor.playback.eventManager.scheduler.activeNotes;

    HostPlayHead playHead;

    juce::AudioBuffer<float> buffer(2, blockSize);

    juce::MidiBuffer midi;

    NoteScheduler::ActiveNote dueVoice;

    const int rootId = createRoot(graph, 0, 0);

    rebuildAndPublish(processor);

    playHead.position.setIsPlaying(true);
    playHead.position.setBpm(hostBpm);
    playHead.position.setPpqPosition(0.0);

    midi.ensureSize(NoteBudget::hostReserveBytes);

    processor.setPlayHead(&playHead);
    processor.prepareToPlay(sampleRate, blockSize);
    processor.processBlock(buffer, midi);

    processor.bridge.eventsDeferred.store(false);

    dueVoice.role             = NoteScheduler::NoteRole::ChordVoice;
    dueVoice.nodeId           = rootId;
    dueVoice.remainingSamples = earlyVoiceSample;
    dueVoice.sound            = NoteScheduler::Sound::Silent;

    activeNotes.insert(activeNotes.end(), dueVoiceCount, dueVoice);

    playHead.position.setPpqPosition(secondBlockPpq);

    processor.processBlock(buffer, midi);
    processor.setPlayHead(nullptr);

    CHECK(processor.bridge.eventsDeferred.load());
}
