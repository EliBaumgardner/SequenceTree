#include <catch2/catch_test_macros.hpp>

#include "Processor/Channels/VirtualMidiOutput.h"

#include <atomic>
#include <memory>

struct PortListener : juce::MidiInputCallback
{
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message) override
    {
        if (message.isNoteOn()) {
            ++noteOns;
        }
    }

    std::atomic<int> noteOns { 0 };
};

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

    juce::MidiBuffer     block;
    juce::MidiDeviceInfo ownPort;

    for (const juce::MidiDeviceInfo& candidate : juce::MidiInput::getAvailableDevices()) {
        if (! portsBefore.contains(candidate)) {
            ownPort = candidate;
        }
    }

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
