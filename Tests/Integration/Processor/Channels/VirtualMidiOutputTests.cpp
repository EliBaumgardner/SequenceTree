#include <catch2/catch_test_macros.hpp>
#include <juce_audio_devices/juce_audio_devices.h>

#if JUCE_MAC
#include <CoreFoundation/CoreFoundation.h>
#endif

import SequenceTree.Processor;
import std;

struct PortListener : juce::MidiInputCallback
{
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message) override
    {
        const juce::ScopedLock lock(orderLock);

        if (message.isNoteOn()) {
            ++noteOns;

            order.add("on");
        }

        if (message.isNoteOff()) {
            order.add("off");
        }

        orderedCount = order.size();
    }

    juce::CriticalSection orderLock;

    juce::StringArray order;

    std::atomic<int> noteOns      { 0 };
    std::atomic<int> orderedCount { 0 };
};

static juce::MidiDeviceInfo newPortSince(const juce::Array<juce::MidiDeviceInfo>& portsBefore)
{
    constexpr int refreshAttempts = 400;

#if JUCE_MAC
    constexpr CFTimeInterval refreshPollSeconds = 0.005;
#else
    constexpr int refreshPollMs = 5;
#endif

    juce::MidiDeviceInfo ownPort;

    for (int attempt = 0; attempt < refreshAttempts && ownPort.identifier.isEmpty(); ++attempt) {
#if JUCE_MAC
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, refreshPollSeconds, true);
#else
        juce::Thread::sleep(refreshPollMs);
#endif

        for (const juce::MidiDeviceInfo& candidate : juce::MidiInput::getAvailableDevices()) {
            if (! portsBefore.contains(candidate)) {
                ownPort = candidate;
            }
        }
    }

    return ownPort;
}

TEST_CASE("two ports opened together take different names", "[graph][midiport]")
{
    VirtualMidiOutput first;
    VirtualMidiOutput second;

    CHECK(first.portName != second.portName);
}

TEST_CASE("a note sent after the port has gone quiet still reaches the port", "[graph][midiport]")
{
    constexpr int blockSize      = 512;
    constexpr int channel        = 1;
    constexpr int pitch          = 60;
    constexpr int quietMs        = 200;
    constexpr int pollMs         = 5;
    constexpr int arrivalLimitMs = 2000;

    constexpr double sampleRate = 48000.0;

    constexpr juce::uint8 velocity = 100;

    const juce::MidiMessage noteOn = juce::MidiMessage::noteOn(channel, pitch, velocity);



    const juce::Array<juce::MidiDeviceInfo> portsBefore = juce::MidiInput::getAvailableDevices();

    VirtualMidiOutput output;

    PortListener listener;

    juce::MidiBuffer block;

    const juce::MidiDeviceInfo ownPort = newPortSince(portsBefore);

    REQUIRE(ownPort.identifier.isNotEmpty());

    const std::unique_ptr<juce::MidiInput> input = juce::MidiInput::openDevice(ownPort.identifier, &listener);

    REQUIRE(input != nullptr);

    input->start();

    block.addEvent(noteOn, 0);

    juce::Thread::sleep(quietMs);

    output.mirrorBlock(block, blockSize, sampleRate);

    const juce::uint32 arrivalDeadlineMs = juce::Time::getMillisecondCounter() + arrivalLimitMs;

    while (listener.noteOns.load() == 0 && juce::Time::getMillisecondCounter() < arrivalDeadlineMs) {
        juce::Thread::sleep(pollMs);
    }

    input->stop();

    CHECK(listener.noteOns.load() == 1);
}

TEST_CASE("a block that starts late never sends its note before the previous block's note of the same pitch ends", "[graph][midiport]")
{
    constexpr int blockSize      = 48000;
    constexpr int lastSample     = blockSize - 1;
    constexpr int channel        = 1;
    constexpr int pitch          = 60;
    constexpr int lateStartMs    = 600;
    constexpr int pollMs         = 5;
    constexpr int arrivalLimitMs = 3000;
    constexpr int expectedCount  = 3;

    constexpr double sampleRate = 48000.0;

    constexpr juce::uint8 velocity = 100;

    const juce::MidiMessage noteOn  = juce::MidiMessage::noteOn(channel, pitch, velocity);
    const juce::MidiMessage noteOff = juce::MidiMessage::noteOff(channel, pitch);


    const juce::Array<juce::MidiDeviceInfo> portsBefore = juce::MidiInput::getAvailableDevices();

    VirtualMidiOutput output;

    PortListener listener;

    juce::MidiBuffer heldNote;
    juce::MidiBuffer lateNote;

    const juce::MidiDeviceInfo ownPort = newPortSince(portsBefore);

    REQUIRE(ownPort.identifier.isNotEmpty());

    const std::unique_ptr<juce::MidiInput> input = juce::MidiInput::openDevice(ownPort.identifier, &listener);

    REQUIRE(input != nullptr);

    input->start();

    heldNote.addEvent(noteOn, 0);
    heldNote.addEvent(noteOff, lastSample);
    lateNote.addEvent(noteOn, 0);

    output.mirrorBlock(heldNote, blockSize, sampleRate);

    juce::Thread::sleep(lateStartMs);

    output.mirrorBlock(lateNote, blockSize, sampleRate);

    const juce::uint32 arrivalDeadlineMs = juce::Time::getMillisecondCounter() + arrivalLimitMs;

    while (listener.orderedCount.load() < expectedCount &&juce::Time::getMillisecondCounter() < arrivalDeadlineMs) {
        juce::Thread::sleep(pollMs);
    }

    input->stop();

    const juce::ScopedLock lock(listener.orderLock);

    CHECK(listener.order.joinIntoString(" ").startsWith("on off on"));
}
