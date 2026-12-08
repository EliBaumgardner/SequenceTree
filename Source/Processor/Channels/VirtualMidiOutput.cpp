#include "VirtualMidiOutput.h"
#include "Core/Model/NodeInfo.h"
#include "Core/Model/ArrowInfo.h"
#include "Core/Model/TrustedNonblocking.h"
#include <algorithm>

VirtualMidiOutput::VirtualMidiOutput()
{
    port = juce::MidiOutput::createNewDevice(availablePortName());

    if (port == nullptr) {
        return;
    }

    port->startBackgroundThread();

    startTimer(drainIntervalMs);
}

VirtualMidiOutput::~VirtualMidiOutput()
{
    stopTimer();

    if (port == nullptr) {
        return;
    }

    port->stopBackgroundThread();

    silenceAllChannels();
}

void VirtualMidiOutput::mirrorBlock(const juce::MidiBuffer& midiMessages, const double sampleRate) noexcept [[clang::nonblocking]]
{
    const double blockStartMs = TRUSTED_NONBLOCKING(juce::Time::getMillisecondCounterHiRes());

    if (port == nullptr) {
        return;
    }

    for (juce::MidiBufferIterator iterator = midiMessages.cbegin(); iterator != midiMessages.cend(); TRUSTED_NONBLOCKING(++iterator)) {
        const juce::MidiMessageMetadata metadata = TRUSTED_NONBLOCKING(*iterator);

        TimedMessage message;

        if (metadata.numBytes > static_cast<int>(message.bytes.size())) {
            continue;
        }

        std::copy_n(metadata.data, metadata.numBytes, message.bytes.begin());

        message.size   = metadata.numBytes;
        message.timeMs = blockStartMs + metadata.samplePosition * ArrowInfo::millisecondsPerSecond / sampleRate;

        messages.push(message);
    }
}

juce::String VirtualMidiOutput::availablePortName()
{
    const juce::Array<juce::MidiDeviceInfo> existingPorts = juce::MidiInput::getAvailableDevices();

    juce::String portName = JucePlugin_Name;

    int portNumber = 2;

    while (std::any_of(existingPorts.begin(), existingPorts.end(), [&portName](const juce::MidiDeviceInfo& existing) { return existing.name == portName; })) {
        portName = juce::String(JucePlugin_Name) + " " + juce::String(portNumber++);
    }

    return portName;
}

void VirtualMidiOutput::hiResTimerCallback()
{
    const bool droppedMessages = messages.overflowed.exchange(false);

    messages.drain([this](const TimedMessage& message) {
        outgoing.clear();
        outgoing.addEvent(message.bytes.data(), message.size, 0);

        port->sendBlockOfMessages(outgoing, message.timeMs, ArrowInfo::millisecondsPerSecond);
    });

    if (droppedMessages) {
        silenceAllChannels();
    }
}

void VirtualMidiOutput::silenceAllChannels()
{
    port->clearAllPendingMessages();

    for (int channel = NodeInfo::minimumMidiChannel; channel <= NodeInfo::maximumMidiChannel; ++channel) {
        port->sendMessageNow(juce::MidiMessage::allNotesOff(channel));
    }
}
