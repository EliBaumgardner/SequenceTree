module SequenceTree.ProcessorTestSupport;

import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;

juce::Optional<juce::AudioPlayHead::PositionInfo> HostPlayHead::getPosition() const
{
    return position;
}

HostedPlayback::HostedPlayback(SequenceTreeAudioProcessor& processor, double sampleRate, int blockSize)
    : buffer    (2, blockSize),
      processor (processor),
      sampleRate(sampleRate),
      blockSize (blockSize)
{
}

HostedPlayback::~HostedPlayback()
{
    processor.setPlayHead(nullptr);
}

void HostedPlayback::start(double bpm)
{
    playHead.position.setBpm(bpm);
    playHead.position.setIsPlaying(true);

    processor.setPlayHead(&playHead);
    processor.prepareToPlay(sampleRate, blockSize);
}

void HostedPlayback::play(int blockCount)
{
    for (int block = 0; block < blockCount; ++block) {
        playHead.position.setPpqPosition(ppq);

        processor.processBlock(buffer, midi);

        const bool positionMoves = playHead.position.getIsPlaying() || stoppedPosition == StoppedPosition::Advances;

        if (positionMoves) {
            ppq += blockSize / sampleRate * *playHead.position.getBpm() / secondsPerMinute;
        }

        largestBlockBytes = juce::jmax(largestBlockBytes, midi.data.size());

        for (const auto event : midi) {
            const juce::MidiMessage message = event.getMessage();

            const int startSample = blocksPlayed * blockSize + event.samplePosition;

            if (message.isNoteOn()) {
                ++noteOns;

                played.push_back({ message.getNoteNumber(), message.getVelocity(), startSample });
            }

            if (message.isNoteOff()) {
                ++noteOffs;
            }
        }

        ++blocksPlayed;
    }
}

const GraphSnapshot::NodeMap& rebuildAndPublish(SequenceTreeAudioProcessor& processor)
{
    processor.rtGraphBuilder.handleUpdateNowIfNeeded();

    const Snapshot* snapshot = processor.snapshots.handOff.published.get();

    REQUIRE(snapshot != nullptr);
    REQUIRE(snapshot->globalNodes != nullptr);

    return *snapshot->globalNodes;
}

std::vector<PlayedNote> playProcessor(SequenceTreeAudioProcessor& processor, int toolFromBlock, int toolUntilBlock)
{
    constexpr double sampleRate = 48000.0;

    constexpr int blockSize  = playedBlockSize;
    constexpr int blockCount = playedBlockCount;

    HostPlayHead playHead;

    juce::AudioBuffer<float> buffer(2, blockSize);

    juce::MidiBuffer midi;

    std::vector<PlayedNote> played;

    double ppq = 0.0;

    playHead.position.setIsPlaying(true);
    playHead.position.setBpm(120.0);

    processor.setPlayHead(&playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    midi.ensureSize(2048);

    for (int block = 0; block < blockCount; ++block) {
        const bool toolInUse = block >= toolFromBlock && block < toolUntilBlock;

        processor.playback.traversalSession.previewToolActive.store(toolInUse);

        playHead.position.setPpqPosition(ppq);

        processor.processBlock(buffer, midi);

        ppq += blockSize / sampleRate * *playHead.position.getBpm() / 60.0;

        for (const auto event : midi) {
            if (event.getMessage().isNoteOn()) {
                played.push_back({ event.getMessage().getNoteNumber(), event.getMessage().getVelocity(),
                                   block * blockSize + event.samplePosition });
            }
        }
    }

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    return played;
}

void addPlayedChain(SequenceTreeAudioProcessor& processor)
{
    GraphState& graph = processor.document.graphState;

    const int rootId  = createRoot(graph, 0, 0);
    const int firstId = createChild(graph, rootId, 100, 0);

    createChild(graph, firstId, 220, 0);

    rebuildAndPublish(processor);
}

PlaybackMechanicIds addEveryPlaybackMechanic(SequenceTreeAudioProcessor& processor)
{
    constexpr int flagTraversalType = 2;

    GraphState& graph = processor.document.graphState;

    NodeFactory factory(graph, JuceKit::Edit::untracked);

    const int rootId      = createRoot(graph, 0, 0);
    const int hostId      = createChild(graph, rootId, 200, 0);
    const int stepId      = createChild(graph, hostId, 440, 0);
    const int chordId     = createChild(graph, hostId, 200, 160);
    const int otherRootId = createRoot(graph, 0, 1200);
    const int otherStepId = createChild(graph, otherRootId, 240, 1200);

    const juce::ValueTree alternative   = factory.createNode(hostId, ValueTreeIdentifiers::AlternativeNodeData, NodeInfo::Position { 200, 300, 25 });
    const juce::ValueTree flag          = factory.createTraversalFlagNode(stepId, NodeInfo::Position { 600, 0, 25 });
    const juce::ValueTree modulatorRoot = factory.createModulatorNode(NodeInfo::Kind::ModulatorRoot, rootId, NodeInfo::Position { 0, 400, 25 });

    const int alternativeId   = alternative.getProperty(JuceKit::CanvasIdentifiers::Id);
    const int modulatorRootId = modulatorRoot.getProperty(JuceKit::CanvasIdentifiers::Id);

    factory.createModulatorNode(NodeInfo::Kind::Modulator, modulatorRootId, NodeInfo::Position { 200, 400, 25 });
    factory.createDanglingArrow(graph.nodeIndex.find(stepId), { 200, 0 }, ArrowInfo::Settings {});

    graph.connectNodes(stepId, otherRootId, JuceKit::Edit::untracked);

    juce::ValueTree(flag).setProperty(ValueTreeIdentifiers::TraversalFlagValue, flagTraversalType, nullptr);

    setNodePitch(graph, hostId, 62);
    setNodePitch(graph, stepId, 64);
    setNodePitch(graph, chordId, 67);
    setNodePitch(graph, alternativeId, 69);
    setNodePitch(graph, otherStepId, 71);

    rebuildAndPublish(processor);

    return { .hostId = hostId, .stepId = stepId, .otherRootId = otherRootId, .otherStepId = otherStepId };
}
