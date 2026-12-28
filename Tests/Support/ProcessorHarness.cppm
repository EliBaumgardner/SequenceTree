export module SequenceTree.ProcessorTestSupport:ProcessorHarness;

import "JuceKit/JuceProcessor.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

/*
    ProcessorHarness lets tests run the processor against a simulated host one audio block at a
    time. Tests can publish a graph before the first block, move the playhead and compare MIDI
    note starts at exact sample positions. This catches late notes even when the note count is
    correct. HostedPlayback keeps every note it has played with the sample it started on, counted
    from the first block, so a test can edit the patch between two runs of blocks and still read
    one sequence at the sample rate, tempo and block size it chose.
*/

export constexpr int playedBlockSize  = 512;
export constexpr int playedBlockCount = 400;

export struct HostPlayHead : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override;

    PositionInfo position;
};

export struct PlayedNote
{
    bool operator==(const PlayedNote&) const = default;

    int pitch    = 0;
    int velocity = 0;
    int sample   = 0;
};

export class HostedPlayback
{
public:

    HostedPlayback(SequenceTreeAudioProcessor& processor, double sampleRate, int blockSize);
    ~HostedPlayback();

    void start(double bpm);
    void play (int blockCount);

    enum class StoppedPosition
    {
        Holds,
        Advances
    };

    HostPlayHead     playHead;
    juce::MidiBuffer midi;

    juce::AudioBuffer<float> buffer;

    StoppedPosition stoppedPosition = StoppedPosition::Holds;

    std::vector<PlayedNote> played;

    int noteOns           = 0;
    int noteOffs          = 0;
    int largestBlockBytes = 0;
    int blocksPlayed      = 0;

    double ppq = 0.0;

private:

    static constexpr double secondsPerMinute = 60.0;

    SequenceTreeAudioProcessor& processor;

    const double sampleRate;

    const int blockSize;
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
