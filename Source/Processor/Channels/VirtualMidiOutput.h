#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include "CommandFifo.h"
#include <array>
#include <memory>

/*
    A virtual MIDI output port named after the plugin. It sends out a copy of the MIDI each block
    produces, in addition to what the plugin returns to the host, so any other app that reads MIDI
    ports can receive the notes.

    At the end of every processBlock, mirrorBlock copies the block's MIDI, with the time each
    message should play, into a CommandFifo, without locking or allocating. A timer that runs every
    millisecond on a realtime thread takes those messages, keeps each one until its time has come
    and then sends it to the port. Sending from that thread is what keeps a note on time while the
    machine is busy, when an ordinary thread would be kept waiting. The constructor picks a port
    name no other device is using, and the destructor turns off every note on every channel.

    A block's notes are timed from the clock at the moment the host hands the block over. A host
    sometimes hands one stretch of audio over as several calls back to back, as Ableton Live does
    where its loop wraps. A call that arrives before half of the previous block could have played
    is taken as the next piece of that stretch and timed from where the previous block ended, so
    its notes are not sent early. A block is never placed further ahead of the clock than one large
    device buffer lasts, which keeps a host that renders faster than real time from running the
    port's times away from the clock.

    If the port can't be created, it does nothing.
*/

class VirtualMidiOutput : private juce::HighResolutionTimer
{
public:
    VirtualMidiOutput();
    ~VirtualMidiOutput() override;

    void mirrorBlock(const juce::MidiBuffer& midiMessages, const int sampleCount, const double sampleRate) noexcept [[clang::nonblocking]];

private:

    juce::String availablePortName();

    void hiResTimerCallback () override;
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

    static constexpr double maximumLeadMs = 100.0;

    std::unique_ptr<juce::MidiOutput> port;

    CommandFifo<TimedMessage, capacity> messages;

    std::array<TimedMessage, capacity> waitingMessages {};

    PreviousBlock previousBlock;

    std::size_t waitingCount = 0;
};
