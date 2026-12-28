import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

constexpr double renderSampleRate = 44100.0;
constexpr double renderTempo      = 90.0;

constexpr int renderBlockSize = 256;
constexpr int renderBlocks    = 700;
constexpr int columnStep      = 100;

TEST_CASE("a group inside a chain plays as recorded at 44.1 kHz, 90 bpm and 256 samples a block", "[graph][playback][render]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId   = createRoot(graph, 0, 0);
    const int firstId  = createChild(graph, rootId, columnStep, 0);
    const int secondId = createChild(graph, firstId, 2 * columnStep, 0);
    const int lastId   = createChild(graph, secondId, 3 * columnStep, 0);

    const int groupRepeats = 2;

    const std::vector<int> memberIds { firstId, secondId };

    const std::vector<PlayedNote> recorded { { 60, 60, 0 },     { 62, 60, 14700 },  { 64, 60, 29400 },  { 62, 60, 88200 }, { 64, 60, 102900 },
                                             { 65, 60, 117600 }, { 60, 60, 132300 }, { 62, 60, 147000 }, { 64, 60, 161700 } };

    setNodePitch(graph, firstId, 62);
    setNodePitch(graph, secondId, 64);
    setNodePitch(graph, lastId, 65);

    NodeFactory(graph, JuceKit::Edit::untracked).createEncapsulator(memberIds);

    NodeProperties(graph.nodeIndex.find(firstId)).subLoopCountLimit = groupRepeats;

    rebuildAndPublish(processor);

    HostedPlayback host(processor, renderSampleRate, renderBlockSize);

    host.start(renderTempo);
    host.play(renderBlocks);

    CHECK(host.played == recorded);
}

TEST_CASE("an arrow switched off for the root's voice plays as recorded: the voice never takes it", "[graph][playback][render]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId  = createRoot(graph, 0, 0);
    const int takenId = createChild(graph, rootId, columnStep, 0);
    const int offId   = createChild(graph, rootId, columnStep, columnStep);

    const juce::ValueTree voice = graph.nodeIndex.find(rootId).getChildWithName(ValueTreeIdentifiers::TraversalChildrenIds).getChild(0);

    juce::ValueTree switchedOff { ValueTreeIdentifiers::DisabledTraversalIds };

    const std::vector<PlayedNote> recorded { { 60, 60, 0 },      { 62, 60, 14700 },  { 60, 60, 29400 },  { 62, 60, 44100 },  { 60, 60, 58800 },
                                             { 62, 60, 73500 },  { 60, 60, 88200 },  { 62, 60, 102900 }, { 60, 60, 117600 }, { 62, 60, 132300 },
                                             { 60, 60, 147000 }, { 62, 60, 161700 }, { 60, 60, 176400 } };

    setNodePitch(graph, takenId, 62);
    setNodePitch(graph, offId, 64);

    switchedOff.appendChild(voice.createCopy(), nullptr);

    graph.getConnection(rootId, offId).appendChild(switchedOff, nullptr);

    rebuildAndPublish(processor);

    HostedPlayback host(processor, renderSampleRate, renderBlockSize);

    host.start(renderTempo);
    host.play(renderBlocks);

    CHECK(host.played == recorded);
}

TEST_CASE("a transpose typed for a voice while it plays moves its later notes, as recorded", "[graph][playback][render]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId = createRoot(graph, 0, 0);
    const int nextId = createChild(graph, rootId, columnStep, 0);

    const int blocksBeforeEdit = renderBlocks / 2;
    const int typedTranspose   = 5;

    const std::vector<PlayedNote> recorded { { 60, 60, 0 },      { 62, 60, 14700 },  { 60, 60, 29400 },  { 62, 60, 44100 },  { 60, 60, 58800 },
                                             { 62, 60, 73500 },  { 60, 60, 88200 },  { 67, 60, 102900 }, { 65, 60, 117600 }, { 67, 60, 132300 },
                                             { 65, 60, 147000 }, { 67, 60, 161700 }, { 65, 60, 176400 } };

    setNodePitch(graph, nextId, 62);

    rebuildAndPublish(processor);

    HostedPlayback host(processor, renderSampleRate, renderBlockSize);

    host.start(renderTempo);
    host.play(blocksBeforeEdit);

    TraversalProperties(graph.traversals.map.getChild(0)).transpose = typedTranspose;

    rebuildAndPublish(processor);

    host.play(blocksBeforeEdit);

    CHECK(host.played == recorded);
}

TEST_CASE("Reset during playback starts the voice at its root again, as recorded", "[graph][playback][render]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId   = createRoot(graph, 0, 0);
    const int firstId  = createChild(graph, rootId, columnStep, 0);
    const int secondId = createChild(graph, firstId, 2 * columnStep, 0);
    const int lastId   = createChild(graph, secondId, 3 * columnStep, 0);

    const int blocksBeforeReset = 250;

    const std::vector<PlayedNote> recorded { { 60, 60, 0 },     { 62, 60, 14700 }, { 64, 60, 29400 }, { 65, 60, 44100 },  { 60, 60, 58800 },
                                             { 60, 60, 64000 }, { 62, 60, 78700 }, { 64, 60, 93400 }, { 65, 60, 108100 }, { 60, 60, 122800 } };

    setNodePitch(graph, firstId, 62);
    setNodePitch(graph, secondId, 64);
    setNodePitch(graph, lastId, 65);

    rebuildAndPublish(processor);

    HostedPlayback host(processor, renderSampleRate, renderBlockSize);

    host.start(renderTempo);
    host.play(blocksBeforeReset);

    processor.playback.resetRequested.store(true);

    host.play(blocksBeforeReset);

    CHECK(host.played == recorded);
}
