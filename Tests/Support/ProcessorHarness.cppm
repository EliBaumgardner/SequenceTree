module;

#include <cstddef>
#include <vector>

export module SequenceTree.ProcessorTestSupport:ProcessorHarness;

import SequenceTree.Core;
import SequenceTree.Libraries;
import SequenceTree.Processor;

/*
    HostedPlayback lets a test drive SequenceTreeAudioProcessor as a plugin host would.
    HostPlayHead supplies the tempo and position. A test can move the playhead or edit the graph
    between calls to HostedPlayback::play and inspect how many MIDI notes started and stopped.

    For tests that compare exact timing, playProcessor returns each note's pitch, velocity and
    starting sample.
*/

export constexpr int playedBlockSize  = 512;
export constexpr int playedBlockCount = 400;

export struct HostPlayHead : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override;

    PositionInfo position;
};

export class HostedPlayback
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

export struct PlayedNote
{
    bool operator==(const PlayedNote&) const = default;

    int pitch    = 0;
    int velocity = 0;
    int sample   = 0;
};

export struct PlaybackMechanicIds
{
    int hostId      = -1;
    int stepId      = -1;
    int otherRootId = -1;
    int otherStepId = -1;
};

export const GraphSnapshot::NodeMap& rebuildAndPublish(SequenceTreeAudioProcessor& processor);

export std::vector<PlayedNote> playProcessor(SequenceTreeAudioProcessor& processor, int toolFromBlock = 0, int toolUntilBlock = 0);

export void addPlayedChain(SequenceTreeAudioProcessor& processor);

export PlaybackMechanicIds addEveryPlaybackMechanic(SequenceTreeAudioProcessor& processor);
