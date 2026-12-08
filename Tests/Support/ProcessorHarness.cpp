#include "Support/ProcessorHarness.h"
#include "Support/GraphBuilders.h"

#include <catch2/catch_test_macros.hpp>

#include "Processor/AudioModel/RTGraphBuilder.h"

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
            if (event.getMessage().isNoteOn()) {
                ++noteOns;
            }

            if (event.getMessage().isNoteOff()) {
                ++noteOffs;
            }
        }
    }
}

const GraphSnapshot::NodeMap& rebuildAndPublish(SequenceTreeAudioProcessor& processor)
{
    processor.rtGraphBuilder.rebuildAllGraphs();

    const Snapshot* snapshot = processor.snapshots.getPublished();

    REQUIRE(snapshot != nullptr);
    REQUIRE(snapshot->globalNodes != nullptr);

    return *snapshot->globalNodes;
}

std::unique_ptr<SequenceTreeAudioProcessor> makeProcessor(juce::AudioProcessor::WrapperType wrapperType)
{
    juce::AudioProcessor::setTypeOfNextNewPlugin(wrapperType);

    auto processor = std::make_unique<SequenceTreeAudioProcessor>();

    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);

    return processor;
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
