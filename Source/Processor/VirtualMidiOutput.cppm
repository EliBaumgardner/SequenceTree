export module SequenceTree.Processor:VirtualMidiOutput;

import "JuceKit/InlineVector.h";
import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

import :BlockClock;

/*
    VirtualMidiOutput delivers live MIDI to instruments in other applications. The audio thread
    queues events for a separate thread to send when due; BlockClock decides when each block
    starts. Unevenly spaced blocks can give a repeated note an earlier timestamp than the
    preceding release. Sending events in queue order keeps that release from cutting off the
    repeat. The sender remembers which notes it has started. When the host releases or resets the
    plugin or renders offline, the blocks that would end those notes may never come, so the
    sender ends them itself. On overflow it also silences all channels.
*/

export class VirtualMidiOutput : private juce::Thread
{
public:
    VirtualMidiOutput();
    ~VirtualMidiOutput() override;

    void openPort        ();
    void mirrorBlock     (const juce::MidiBuffer& midiMessages, const int sampleCount, const double sampleRate) noexcept [[clang::nonblocking]];
    void releaseHeldNotes() noexcept [[clang::nonblocking]];

    std::function<void(const juce::MidiMessage&)> sendToPort;

    juce::String portName;

private:

    static juce::String claimPortName  ();
    static void         releasePortName(const juce::String& name);

    void queueBlock         (const juce::MidiBuffer& midiMessages, const double blockStartMs, const double sampleRate) noexcept [[clang::nonblocking]];
    void run                () override;
    void forwardMessages    (const double nowMs);
    void sendDueMessages    (const double nowMs);
    void endSoundingNotes   ();
    void silenceAllChannels ();

    struct TimedMessage
    {
        enum class Kind { Midi, ReleaseHeldNotes };

        static constexpr std::size_t maximumBytes = 3;

        JuceKit::InlineVector<juce::uint8, maximumBytes> bytes;

        double timeMs = 0.0;

        Kind kind = Kind::Midi;
    };

    static constexpr int capacity        = 4096;
    static constexpr int drainIntervalMs = 1;
    static constexpr int noStopTimeout   = -1;

    static constexpr int channelCount      = NodeInfo::maximumMidiChannel - NodeInfo::minimumMidiChannel + 1;
    static constexpr int pitchesPerChannel = NodeInfo::maximumMidiPitch + 1;

    static constexpr std::size_t noteSlotCount = static_cast<std::size_t>(channelCount * pitchesPerChannel);

    static constexpr double idleBeforeSleepMs = 1000.0;

    std::unique_ptr<juce::MidiOutput> port;

    JuceKit::CommandFifo<TimedMessage, capacity>  messages;
    JuceKit::InlineVector<TimedMessage, capacity> waitingMessages;

    std::bitset<noteSlotCount> soundingNotes;

    BlockClock blockClock;

    int heldNotes = 0;

    double lastQueuedMs = 0.0;

    std::atomic<bool> senderAsleep { false };

    double awakeUntilMs = 0.0;

    static std::set<juce::String> claimedPortNames;
    static std::mutex             claimedPortNamesLock;
};
