export module SequenceTree.Processor:VirtualMidiOutput;

import "JuceKit/InlineVector.h";
import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import std;

/*
    VirtualMidiOutput delivers live MIDI to instruments in other applications. The audio thread
    queues events for a separate thread to send when due. Unevenly spaced blocks can give a
    repeated note an earlier timestamp than the preceding release. Sending events in queue order
    keeps that release from cutting off the repeat. On overflow the sender silences all channels.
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

        JuceKit::InlineVector<juce::uint8, maximumBytes> bytes;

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

    JuceKit::CommandFifo<TimedMessage, capacity>  messages;
    JuceKit::InlineVector<TimedMessage, capacity> waitingMessages;

    PreviousBlock previousBlock;

    int heldNotes = 0;

    double lastQueuedMs = 0.0;

    std::atomic<bool> senderAsleep { false };

    double awakeUntilMs = 0.0;

    static std::set<juce::String> claimedPortNames;
    static std::mutex             claimedPortNamesLock;
};
