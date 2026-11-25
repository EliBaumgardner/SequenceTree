#include <catch2/catch_session.hpp>
#include <catch2/catch_test_macros.hpp>

#include "Processor/PluginProcessor.h"
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/AudioModel/RTGraphBuilder.h"
#include "Processor/Document/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>
#include "Processor/Document/Graph/NodeFactory.h"
#include "Processor/Document/Ornaments/OrnamentLibraries.h"
#include "Processor/Document/Ornaments/OrnamentFigure.h"
#include "Core/Traversal/TraversalPool.h"

int main(int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;

    return Catch::Session().run(argc, argv);
}

struct HostPlayHead : juce::AudioPlayHead
{
    PositionInfo position;

    juce::Optional<PositionInfo> getPosition() const override
    {
        return position;
    }
};

struct TemporaryLibraryFolder
{
    juce::File folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("RealtimeTestsOrnaments", "", false);

    ~TemporaryLibraryFolder()
    {
        folder.deleteRecursively();
    }
};

TEST_CASE("claiming, reading and giving back shared node state rows stays realtime-safe", "[realtime]")
{
    const int poolCapacity = 8;
    const int nodeTotal    = 2000;
    const int rootId       = 1;
    const int erasedRunId  = 1;

    const int rowsAfterErase = nodeTotal * (poolCapacity - 1);

    TraversalPool pool;

    pool.prepare(poolCapacity, NodeRowSlab::playbackRowCapacity, NativeTraversalRule::instance());

    for (int runId = 1; runId <= poolCapacity; ++runId) {
        TraversalPool::Instance* const instance = pool.acquire(runId, rootId, TraversalInfo::Settings {});

        REQUIRE(instance != nullptr);

        NodeStateTable& nodeState = instance->logic.childSelector.nodeState;

        for (int nodeId = 0; nodeId < nodeTotal; ++nodeId) {
            nodeState.increment(NodeStateSlot::Count, nodeId);

            nodeState.ref(NodeStateSlot::CrossTree, nodeId) = runId;
        }
    }

    pool.erase(erasedRunId);

    CHECK(pool.nodeStateRows.rowsInUse == rowsAfterErase);

    pool.clear();

    CHECK(pool.nodeStateRows.rowsInUse == 0);
}

TEST_CASE("processBlock stays realtime-safe while playing, editing, retiming, relocating and resetting", "[realtime]")
{
    constexpr double sampleRate = 48000.0;
    constexpr int    blockSize  = 512;

    TemporaryLibraryFolder     temporary;
    SequenceTreeAudioProcessor processor;
    GraphState&                graph     = processor.document.graphState;
    OrnamentLibraries&         ornaments = processor.document.ornamentLibraries;

    ornaments.load(temporary.folder);

    juce::ValueTree       ornament = ornaments.addOrnament(ornaments.addLibrary("Realtime tests", nullptr), nullptr);
    juce::ValueTree       grace    = OrnamentFigure::addNode(ornament, -1, { 0, 0 }, nullptr);
    const juce::ValueTree host     = OrnamentFigure::addNode(ornament, grace.getProperty(ArsNovaUI::CanvasIdentifiers::Id), { 100, 0 }, nullptr);

    grace.setProperty(ValueTreeIdentifiers::OrnamentOffset, -1, nullptr);

    OrnamentFigure::addNode(ornament, host.getProperty(ArsNovaUI::CanvasIdentifiers::Id), { 150, 0 }, nullptr);
    OrnamentFigure::toggleHost(ornament, host.getProperty(ArsNovaUI::CanvasIdentifiers::Id), nullptr);
    OrnamentFigure::publish(ornament, nullptr);

    NodeFactory(graph, nullptr).createRootNode(NodeInfo::Position { 0, 0, 25 });

    const int rootId = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1)
                                    .getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    juce::ValueTree first = NodeFactory(graph, nullptr).createNode(rootId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 100, 0, 25 });

    const int firstId = first.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    NodeFactory(graph, nullptr).createNode(rootId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 150, 50, 25 });
    NodeFactory(graph, nullptr).createNode(firstId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 200, 0, 25 });

    first.setProperty(ValueTreeIdentifiers::OrnamentUid, ornament.getProperty(ValueTreeIdentifiers::OrnamentUid), nullptr);
    graph.getNode(rootId).setProperty(ValueTreeIdentifiers::OrnamentUid, ornament.getProperty(ValueTreeIdentifiers::OrnamentUid), nullptr);

    processor.rtGraphBuilder.rebuildAllGraphs();

    HostPlayHead playHead;
    playHead.position.setIsPlaying(true);
    playHead.position.setBpm(120.0);

    processor.setPlayHead(&playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    juce::AudioBuffer<float> buffer(2, blockSize);
    juce::MidiBuffer         midi;
    int                      noteOns = 0;
    double                   ppq     = 0.0;

    midi.ensureSize(2048);

    auto playBlocks = [&](int blockCount) {
        for (int block = 0; block < blockCount; ++block) {
            playHead.position.setPpqPosition(ppq);
            processor.processBlock(buffer, midi);

            ppq += blockSize / sampleRate * *playHead.position.getBpm() / 60.0;

            for (const auto event : midi) {
                if (event.getMessage().isNoteOn()) {
                    ++noteOns;
                }
            }
        }
    };

    playBlocks(200);

    graph.setNodePosition(first, NodeInfo::Position { 300, 100, 25 }, nullptr);
    processor.rtGraphBuilder.rebuildAllGraphs();
    playBlocks(100);

    playHead.position.setBpm(187.0);
    playBlocks(100);

    NodeFactory(graph, nullptr).createNode(firstId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 400, -50, 25 });
    processor.rtGraphBuilder.rebuildAllGraphs();
    playBlocks(100);

    graph.removeNode(firstId, nullptr);
    processor.rtGraphBuilder.rebuildAllGraphs();
    playBlocks(100);

    ppq = 96.0;
    playBlocks(100);

    ppq = 4.0;
    playBlocks(100);

    processor.playback.resetRequested.store(true);
    playBlocks(100);

    playHead.position.setIsPlaying(false);
    playBlocks(50);

    playHead.position.setIsPlaying(true);
    playBlocks(100);

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    REQUIRE(noteOns > 0);
}

TEST_CASE("processBlock stays realtime-safe while the note preview tool pauses the live walk, synced to the host and not", "[realtime][preview]")
{
    constexpr double sampleRate = 48000.0;
    constexpr int    blockSize  = 512;

    SequenceTreeAudioProcessor processor;
    GraphState&                graph = processor.document.graphState;

    NodeFactory(graph, nullptr).createRootNode(NodeInfo::Position { 0, 0, 25 });

    const int rootId = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1)
                                    .getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    NodeFactory(graph, nullptr).createNode(rootId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 100, 0, 25 });

    processor.rtGraphBuilder.rebuildAllGraphs();

    HostPlayHead playHead;
    playHead.position.setIsPlaying(true);
    playHead.position.setBpm(120.0);

    processor.setPlayHead(&playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    juce::AudioBuffer<float> buffer(2, blockSize);
    juce::MidiBuffer         midi;
    int                      noteOns = 0;
    double                   ppq     = 0.0;

    midi.ensureSize(2048);

    auto playBlocks = [&](int blockCount) {
        for (int block = 0; block < blockCount; ++block) {
            playHead.position.setPpqPosition(ppq);
            processor.processBlock(buffer, midi);

            ppq += blockSize / sampleRate * *playHead.position.getBpm() / 60.0;

            for (const auto event : midi) {
                if (event.getMessage().isNoteOn()) {
                    ++noteOns;
                }
            }
        }
    };

    std::atomic<bool>& previewToolActive = processor.playback.traversalSession.previewToolActive;

    for (const float hostSync : { 1.0f, 0.0f }) {
        processor.hostSyncParameter.store(hostSync);
        playBlocks(100);

        previewToolActive.store(true);
        playBlocks(50);

        previewToolActive.store(false);
        playBlocks(100);
    }

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    REQUIRE(noteOns > 0);
}

TEST_CASE("a chord wider than a block's MIDI room stays realtime-safe", "[realtime]")
{
    constexpr double sampleRate       = 48000.0;
    constexpr int    blockSize        = 512;
    constexpr int    playedBlocks     = 50;
    constexpr int    chordVoices      = 400;
    constexpr int    voiceSpacing     = 10;

    SequenceTreeAudioProcessor processor;
    GraphState& graph = processor.document.graphState;

    HostPlayHead             playHead;
    juce::AudioBuffer<float> buffer(2, blockSize);
    juce::MidiBuffer         midi;

    int noteOns = 0;

    double ppq = 0.0;

    NodeFactory(graph, nullptr).createRootNode(NodeInfo::Position { 0, 0, 25 });

    const int rootId = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1)
                                    .getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    for (int voice = 1; voice <= chordVoices; ++voice) {
        const int voiceY = voice * voiceSpacing;

        NodeFactory(graph, nullptr).createNode(rootId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 0, voiceY, 25 });
    }

    processor.rtGraphBuilder.rebuildAllGraphs();

    playHead.position.setIsPlaying(true);
    playHead.position.setBpm(120.0);

    processor.setPlayHead(&playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    midi.ensureSize(NoteBudget::hostReserveBytes);

    for (int block = 0; block < playedBlocks; ++block) {
        playHead.position.setPpqPosition(ppq);
        processor.processBlock(buffer, midi);

        ppq += blockSize / sampleRate * *playHead.position.getBpm() / 60.0;

        for (const auto event : midi) {
            if (event.getMessage().isNoteOn()) {
                ++noteOns;
            }
        }
    }

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    REQUIRE(noteOns > 0);
}

TEST_CASE("starting a walk stays realtime-safe with more root-bound arrows than the scratch reserve", "[realtime]")
{
    constexpr double sampleRate      = 48000.0;
    constexpr int    blockSize       = 512;
    constexpr int    rootBoundArrows = 257;

    SequenceTreeAudioProcessor processor;
    GraphState& graph = processor.document.graphState;

    HostPlayHead             playHead;
    juce::AudioBuffer<float> buffer(2, blockSize);
    juce::MidiBuffer         midi;
    int                      noteOns = 0;
    double                   ppq     = 0.0;

    NodeFactory(graph, nullptr).createRootNode(NodeInfo::Position { 0, 0, 25 });

    const int sourceRootId = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1)
                                          .getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    NodeFactory(graph, nullptr).createRootNode(NodeInfo::Position { 0, 600, 25 });

    const int targetRootId = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1)
                                          .getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    for (int i = 0; i < rootBoundArrows; ++i) {
        const juce::ValueTree child = NodeFactory(graph, nullptr).createNode(sourceRootId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 100 + 10 * i, 40 * (i % 8) - 140, 25 });

        graph.connectNodes(child.getProperty(ArsNovaUI::CanvasIdentifiers::Id), targetRootId, nullptr);
    }

    processor.rtGraphBuilder.rebuildAllGraphs();

    playHead.position.setIsPlaying(true);
    playHead.position.setBpm(120.0);

    processor.setPlayHead(&playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    midi.ensureSize(2048);

    auto playBlocks = [&](int blockCount) {
        for (int block = 0; block < blockCount; ++block) {
            playHead.position.setPpqPosition(ppq);
            processor.processBlock(buffer, midi);

            ppq += blockSize / sampleRate * *playHead.position.getBpm() / 60.0;

            for (const auto event : midi) {
                if (event.getMessage().isNoteOn()) {
                    ++noteOns;
                }
            }
        }
    };

    playBlocks(50);

    ppq = 16.0;
    playBlocks(50);

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    REQUIRE(noteOns > 0);
}

TEST_CASE("processBlock stays realtime-safe while a restored state waits for the message thread", "[realtime]")
{
    constexpr double sampleRate = 48000.0;
    constexpr int    blockSize  = 512;
    constexpr int    blockCount = 20;

    SequenceTreeAudioProcessor processor;

    HostPlayHead playHead;

    juce::AudioBuffer<float> buffer(2, blockSize);

    juce::MidiBuffer midi;

    NodeFactory(processor.document.graphState, nullptr).createRootNode(NodeInfo::Position { 0, 0, 25 });

    processor.rtGraphBuilder.rebuildAllGraphs();

    playHead.position.setIsPlaying(true);
    playHead.position.setBpm(120.0);

    processor.setPlayHead(&playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    midi.ensureSize(2048);

    processor.pendingRestoreState = juce::ValueTree(ValueTreeIdentifiers::NodeMap);

    for (int block = 0; block < blockCount; ++block) {
        processor.processBlock(buffer, midi);
    }

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    REQUIRE(processor.pendingRestoreState.isValid());
}

static const char* const scriptedTraversalSource =
    "int advancesTaken = 0;\n"
    "class Traversal : defaultTraversal {\n"
    "public:\n"
    "    int visits = 1;\n"
    "    Node selectedNode;\n"
    "    Node advance(int numSteps) {\n"
    "        advancesTaken += 1;\n"
    "        visits += 1;\n"
    "        for child in children { if child.eligible { return child; } }\n"
    "        return none;\n"
    "    }\n"
    "    void main() {\n"
    "        selectedNode = advance(1);\n"
    "        int pitch    = selectedNode.pitch;\n"
    "        int duration = selectedNode.duration;\n"
    "        int velocity = selectedNode.velocity;\n"
    "        playNote(selectedNode, pitch, duration, velocity);\n"
    "    }\n"
    "};\n";

static void addTreeWithModulator(GraphState& graph)
{
    NodeFactory(graph, nullptr).createRootNode(NodeInfo::Position { 0, 0, 25 });

    const int rootId = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const juce::ValueTree first = NodeFactory(graph, nullptr).createNode(rootId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 100, 0, 25 });

    const int firstId = first.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    NodeFactory(graph, nullptr).createNode(firstId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 200, 0, 25 });
    NodeFactory(graph, nullptr).createNode(rootId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 150, 50, 25 });

    const juce::ValueTree modulatorRoot = NodeFactory(graph, nullptr).createModulatorNode(NodeInfo::Kind::ModulatorRoot, rootId, NodeInfo::Position { 0, 200, 25 });

    const int modulatorRootId = modulatorRoot.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    NodeFactory(graph, nullptr).createModulatorNode(NodeInfo::Kind::Modulator, modulatorRootId, NodeInfo::Position { 100, 200, 25 });
}

TEST_CASE("processBlock stays realtime-safe while a script with globals, members and its own advance plays and is replaced", "[realtime][script]")
{
    constexpr double sampleRate = 48000.0;
    constexpr int    blockSize  = 512;

    SequenceTreeAudioProcessor processor;

    TraversalRuleState& rules = processor.document.traversalRuleState;

    HostPlayHead             playHead;
    juce::AudioBuffer<float> buffer(2, blockSize);
    juce::MidiBuffer         midi;
    int                      noteOns = 0;
    double                   ppq     = 0.0;

    const std::string scriptedSource    = scriptedTraversalSource;
    const std::string replacementSource = scriptedSource + "int marker = 3;\n";

    const int defaultRuleId = rules.activeRuleId;

    addTreeWithModulator(processor.document.graphState);

    const int scriptedRuleId    = rules.addRule(0, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int replacementRuleId = rules.addRule(0, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    rules.setRuleSource(scriptedRuleId,    scriptedSource,    nullptr);
    rules.setRuleSource(replacementRuleId, replacementSource, nullptr);

    rules.activeRuleId.setValue(scriptedRuleId, nullptr);

    processor.rtGraphBuilder.rebuildAllGraphs();

    const RTScript* const scripted = processor.snapshots.getPublished()->traversalScript.get();

    REQUIRE(scripted != nullptr);
    REQUIRE(scripted->mainFunction != -1);
    REQUIRE(scripted->advanceFunction != -1);

    playHead.position.setIsPlaying(true);
    playHead.position.setBpm(120.0);

    processor.setPlayHead(&playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    midi.ensureSize(2048);

    auto playBlocks = [&](int blockCount) {
        for (int block = 0; block < blockCount; ++block) {
            playHead.position.setPpqPosition(ppq);
            processor.processBlock(buffer, midi);

            ppq += blockSize / sampleRate * *playHead.position.getBpm() / 60.0;

            for (const auto event : midi) {
                if (event.getMessage().isNoteOn()) {
                    ++noteOns;
                }
            }
        }
    };

    playBlocks(200);

    rules.activeRuleId.setValue(replacementRuleId, nullptr);
    playBlocks(100);

    rules.activeRuleId.setValue(defaultRuleId, nullptr);
    playBlocks(100);

    rules.activeRuleId.setValue(scriptedRuleId, nullptr);
    playBlocks(100);

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    REQUIRE(noteOns > 0);
}
