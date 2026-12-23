export module SequenceTree.Processor:VirtualMidiOutput;

import "Libraries/JuceProcessor.h";
import std;

import :CommandFifo;

/*
    VirtualMidiOutput creates a virtual MIDI port through which other
    applications can receive notes played or previewed in SequenceTree.

    Each call to SequenceTreeAudioProcessor::processBlock covers a short
    interval of audio called an audio block. During playback and note
    previews, processBlock passes the MIDI messages for the current
    audio block to VirtualMidiOutput::mirrorBlock.

    SequenceTreeAudioProcessor::prepareToPlay opens the port through
    VirtualMidiOutput::openPort, so a plugin that a host only scans or loads
    without playing adds no port to the system.

    MIDI messages within the same audio block can occur at different
    times. VirtualMidiOutput calculates when to send each MIDI message
    from its position within the audio block. Some hosts deliver several
    blocks at once and then pause, so while notes are sounding each block
    is scheduled to start where the block before it ends, and note lengths
    stay as they were written. That leaves the port behind the host after
    such a burst, so while notes are sounding, each block that does not
    arrive early starts up to catchUpShare of its length sooner until the
    port has caught up. With nothing sounding, only a block that arrives
    early is scheduled after the block before it, and any other block is
    scheduled from the moment it arrives. So is a block whose predecessor
    ends in the past or more than maximumLeadMs ahead. The first messages
    of a block can then fall due before the last messages of the block
    before it, so the sender sends messages only in the order they were
    produced, and a message waits until every message before it has been
    sent.

    VirtualMidiOutput runs a dedicated sender thread that sends each
    MIDI message at its scheduled time through SequenceTree's virtual
    MIDI port to applications that have selected the virtual MIDI port
    as a MIDI input.

    Each port takes the first free name among SequenceTree, SequenceTree 2
    and so on (VirtualMidiOutput::portName). CoreMIDI reports a new port to
    the device list only later, so VirtualMidiOutput::claimPortName also
    skips the names held by the other ports in this process, and two
    instances loaded together never share a name.
*/

export class VirtualMidiOutput : private juce::Thread
{
public:
    VirtualMidiOutput();
    ~VirtualMidiOutput() override;

    void openPort   ();
    void mirrorBlock(const juce::MidiBuffer& midiMessages, const int sampleCount, const double sampleRate) noexcept [[clang::nonblocking]];

    juce::String portName;

private:

    static juce::String claimPortName  ();
    static void         releasePortName(const juce::String& name);

    void queueBlock         (const juce::MidiBuffer& midiMessages, const double blockStartMs, const double sampleRate) noexcept [[clang::nonblocking]];
    void run                () override;
    void forwardMessages    (const double nowMs);
    void sendDueMessages    (const double nowMs);
    void silenceAllChannels ();

    struct TimedMessage
    {
        static constexpr std::size_t maximumBytes = 3;

        std::array<juce::uint8, maximumBytes> bytes {};

        int size = 0;

        double timeMs = 0.0;
    };

    struct PreviousBlock
    {
        double halfwayMs = 0.0;
        double endMs     = 0.0;
    };

    static constexpr int capacity        = 4096;
    static constexpr int drainIntervalMs = 1;
    static constexpr int noStopTimeout   = -1;

    static constexpr double maximumLeadMs     = 1000.0;
    static constexpr double idleBeforeSleepMs = 1000.0;

    static constexpr double catchUpShare = 0.1;

    std::unique_ptr<juce::MidiOutput> port;

    CommandFifo<TimedMessage, capacity> messages;

    std::array<TimedMessage, capacity> waitingMessages {};

    PreviousBlock previousBlock;

    int heldNotes = 0;

    double lastQueuedMs = 0.0;

    std::size_t waitingCount = 0;

    std::atomic<bool> senderAsleep { false };

    double awakeUntilMs = 0.0;

    static std::set<juce::String> claimedPortNames;
    static std::mutex             claimedPortNamesLock;
};
