#pragma once

#include "Processor/PluginProcessor.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <vector>

/*
    How the integration tests drive a real processor the way a host would: build it under a given
    plugin format, publish its graph to the audio side, and play it block by block behind a
    playhead the test controls, collecting every note it sends out with the sample it starts on.

    Playing runs at a fixed sample rate, block size and tempo for a fixed number of blocks, so two
    runs of the same graph give the same notes at the same samples and can be compared directly.

    A test that steers the host itself between stretches of playing - changing tempo, stopping,
    jumping the position, editing the graph - holds the playhead, buffers and running counts in
    one place and plays as many blocks at a time as it wants, moving the host's position on by
    each block's length, so it reads as the sequence of things the host and the user do. While
    the host is stopped its position holds, as a real host's does, unless the test asks for a
    host that keeps moving it, which reaches the processor's handling of a stopped host that
    relocates.

    It also builds the graphs more than one test file plays: a short chain, and one graph that uses
    every playback mechanic at once, whose ids a test can use to change it further.
*/

constexpr int playedBlockSize  = 512;
constexpr int playedBlockCount = 400;

struct HostPlayHead : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override;

    PositionInfo position;
};

class HostedPlayback
{
public:

    HostedPlayback(SequenceTreeAudioProcessor& processor, double sampleRate, int blockSize);

    void play(int blockCount);

    enum class StoppedPosition
    {
        Holds,
        Advances
    };

    HostPlayHead     playHead;
    juce::MidiBuffer midi;

    juce::AudioBuffer<float> buffer;

    StoppedPosition stoppedPosition = StoppedPosition::Holds;

    int noteOns           = 0;
    int noteOffs          = 0;
    int largestBlockBytes = 0;

    double ppq = 0.0;

private:

    static constexpr double secondsPerMinute = 60.0;

    SequenceTreeAudioProcessor& processor;

    const double sampleRate;

    const int blockSize;
};

struct PlayedNote
{
    bool operator==(const PlayedNote&) const = default;

    int pitch    = 0;
    int velocity = 0;
    int sample   = 0;
};

struct PlaybackMechanicIds
{
    int hostId      = -1;
    int stepId      = -1;
    int otherRootId = -1;
    int otherStepId = -1;
};

const GraphSnapshot::NodeMap& rebuildAndPublish(SequenceTreeAudioProcessor& processor);

std::unique_ptr<SequenceTreeAudioProcessor> makeProcessor(juce::AudioProcessor::WrapperType wrapperType);

std::vector<PlayedNote> playProcessor(SequenceTreeAudioProcessor& processor, int toolFromBlock = 0, int toolUntilBlock = 0);

void addPlayedChain(SequenceTreeAudioProcessor& processor);

PlaybackMechanicIds addEveryPlaybackMechanic(SequenceTreeAudioProcessor& processor);
