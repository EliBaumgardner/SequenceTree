#pragma once

#include "Processor/PluginProcessor.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <vector>

/*
    HostedPlayback lets a test drive SequenceTreeAudioProcessor as a plugin host would.
    HostPlayHead supplies the tempo and position. A test can move the playhead or edit the graph
    between calls to HostedPlayback::play and inspect how many MIDI notes started and stopped.

    For tests that compare exact timing, playProcessor returns each note's pitch, velocity and
    starting sample.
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
