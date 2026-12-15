#include <catch2/catch_test_macros.hpp>

#include "Processor/PluginProcessor.h"
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/Schema/TypedProperties.h"
#include "Core/Model/ArrowInfo.h"
#include "Support/ProcessorHarness.h"
#include "Support/GraphBuilders.h"

struct ChainTiming
{
    int rootOn  = -1;
    int rootOff = -1;
    int nextOn  = -1;
};

static ChainTiming playChainWithDurationRatio(double durationRatio)
{
    constexpr int blockSize  = 512;
    constexpr int blockCount = 80;
    constexpr int rootPitch  = 60;
    constexpr int nextPitch  = 64;
    constexpr int nextX      = 100;

    constexpr double sampleRate = 48000.0;
    constexpr double hostBpm    = 120.0;

    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    HostedPlayback host(processor, sampleRate, blockSize);

    ChainTiming timing;

    const int rootId = createRoot(graph, 0, 0);
    const int nextId = createChild(graph, rootId, nextX, 0);

    ArrowProperties rootArrow(graph.getConnection(rootId, nextId));

    setNodePitch(graph, rootId, rootPitch);
    setNodePitch(graph, nextId, nextPitch);

    rootArrow.durationRatio.setValue(durationRatio, nullptr);

    rebuildAndPublish(processor);

    host.playHead.position.setIsPlaying(true);
    host.playHead.position.setBpm(hostBpm);

    processor.setPlayHead(&host.playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    host.midi.ensureSize(NoteBudget::hostReserveBytes);

    for (int block = 0; block < blockCount; ++block) {
        const int blockStart = block * blockSize;

        host.play(1);

        for (const auto event : host.midi) {
            const juce::MidiMessage message = event.getMessage();

            const int sample = blockStart + event.samplePosition;
            const int pitch  = message.getNoteNumber();

            if (message.isNoteOn() && pitch == rootPitch && timing.rootOn < 0) {
                timing.rootOn = sample;
            }

            if (message.isNoteOff() && pitch == rootPitch && timing.rootOff < 0) {
                timing.rootOff = sample;
            }

            if (message.isNoteOn() && pitch == nextPitch && timing.nextOn < 0) {
                timing.nextOn = sample;
            }
        }
    }

    processor.setPlayHead(nullptr);

    return timing;
}

TEST_CASE("an arrow's duration ratio sets how long the note leaving it sounds and leaves when the next note starts", "[playback]")
{
    constexpr double halfRatio    = 0.5;
    constexpr double ringingRatio = 1.5;

    const ChainTiming whole   = playChainWithDurationRatio(ArrowInfo::defaultDurationRatio);
    const ChainTiming half    = playChainWithDurationRatio(halfRatio);
    const ChainTiming ringing = playChainWithDurationRatio(ringingRatio);

    const int step          = whole.nextOn - whole.rootOn;
    const int halfLength    = static_cast<int>(step * halfRatio);
    const int ringingLength = static_cast<int>(step * ringingRatio);

    REQUIRE(whole.rootOn >= 0);
    REQUIRE(step > 0);

    CHECK(whole.rootOff == whole.nextOn);

    CHECK(half.nextOn  == whole.nextOn);
    CHECK(half.rootOff == whole.rootOn + halfLength);

    CHECK(ringing.nextOn  == whole.nextOn);
    CHECK(ringing.rootOff == whole.rootOn + ringingLength);
}

TEST_CASE("a voice that ends on the same sample as a step ends before the step moves the walk on", "[playback]")
{
    constexpr double endingSample = 100.0;

    NoteBudget budget;

    NoteScheduler scheduler(budget);

    NoteScheduler::ActiveNote step;
    NoteScheduler::ActiveNote voice;

    step.role              = NoteScheduler::NoteRole::Stepping;
    step.remainingSamples  = endingSample;
    voice.role             = NoteScheduler::NoteRole::Voice;
    voice.remainingSamples = endingSample;

    scheduler.activeNotes.push(step);
    scheduler.activeNotes.push(voice);

    const NoteScheduler::ActiveNote* const firstToEnd = scheduler.nextToExpire();

    REQUIRE(firstToEnd != nullptr);

    CHECK(firstToEnd->role == NoteScheduler::NoteRole::Voice);
}
