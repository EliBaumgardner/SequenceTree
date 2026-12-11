#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include "CommandFifo.h"
#include <array>
#include <atomic>
#include <memory>

/*
    A virtual MIDI output port named after the plugin. It sends out a copy of the MIDI each block
    produces, in addition to what the plugin returns to the host, so any other app that reads MIDI
    ports can receive the notes. The processor leaves out the blocks of an offline render, whose
    notes are not played in real time.

    At the end of every processBlock, mirrorBlock copies the block's MIDI, with the time each
    message should play, into a CommandFifo, without locking or allocating. A sender thread of its
    own, running at realtime priority, takes those messages every millisecond, keeps each one until
    its time has come and then sends it to the port. Sending from that thread is what keeps a note
    on time while the machine is busy, when an ordinary thread would be kept waiting. The
    constructor picks a port name no other device is using, and the destructor turns off every note
    on every channel.

    The sender only runs while there is MIDI to send. Once nothing is waiting and nothing has
    arrived for a second it sleeps and uses no processor time, and the next block that carries MIDI
    wakes it. Waking it is the one call into the system the audio thread makes here: it neither
    locks nor waits, and it is made only when the sender is asleep, so a passage that keeps playing
    never makes it.

    A block's notes are timed from the clock at the moment the host hands the block over. A host
    sometimes hands one stretch of audio over as several calls back to back, as Ableton Live does
    where its loop wraps. A call that arrives before half of the previous block could have played
    is taken as the next piece of that stretch and timed from where the previous block ended, so
    its notes are not sent early. A block is never placed further ahead of the clock than one large
    device buffer lasts, which keeps a host that renders faster than real time from running the
    port's times away from the clock.

    If the port can't be created, it does nothing.
*/

class VirtualMidiOutput : private juce::Thread
{
public:
    VirtualMidiOutput();
    ~VirtualMidiOutput() override;

    void mirrorBlock(const juce::MidiBuffer& midiMessages, const int sampleCount, const double sampleRate) noexcept [[clang::nonblocking]];

private:

    juce::String availablePortName();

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

    static constexpr double maximumLeadMs     = 100.0;
    static constexpr double idleBeforeSleepMs = 1000.0;

    std::unique_ptr<juce::MidiOutput> port;

    CommandFifo<TimedMessage, capacity> messages;

    std::array<TimedMessage, capacity> waitingMessages {};

    PreviousBlock previousBlock;

    std::size_t waitingCount = 0;

    std::atomic<bool> senderAsleep { false };

    double awakeUntilMs = 0.0;
};
