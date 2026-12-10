#include "VirtualMidiOutput.h"
#include "Core/Model/NodeInfo.h"
#include "Core/TrustedNonblocking.h"
#include <algorithm>

VirtualMidiOutput::VirtualMidiOutput()
{
    port = juce::MidiOutput::createNewDevice(availablePortName());

    if (port == nullptr) {
        return;
    }

    startTimer(drainIntervalMs);
}

VirtualMidiOutput::~VirtualMidiOutput()
{
    stopTimer();

    if (port == nullptr) {
        return;
    }

    silenceAllChannels();
}

void VirtualMidiOutput::mirrorBlock(const juce::MidiBuffer& midiMessages, const int sampleCount, const double sampleRate) noexcept [[clang::nonblocking]]
{
    const double clockMs         = TRUSTED_NONBLOCKING(juce::Time::getMillisecondCounterHiRes());
    const double blockDurationMs = sampleCount * NodeInfo::millisecondsPerSecond / sampleRate;
    const double leadMs          = previousBlock.endMs - clockMs;

    const bool continuesPreviousBlock = clockMs < previousBlock.halfwayMs && leadMs <= maximumLeadMs;

    double blockStartMs = clockMs;

    if (port == nullptr) {
        return;
    }

    if (continuesPreviousBlock) {
        blockStartMs = previousBlock.endMs;
    }

    previousBlock.halfwayMs = clockMs + blockDurationMs / 2;
    previousBlock.endMs     = blockStartMs + blockDurationMs;

    for (juce::MidiBufferIterator iterator = midiMessages.cbegin(); iterator != midiMessages.cend(); TRUSTED_NONBLOCKING(++iterator)) {
        const juce::MidiMessageMetadata metadata = TRUSTED_NONBLOCKING(*iterator);

        TimedMessage message;

        if (metadata.numBytes > static_cast<int>(message.bytes.size())) {
            continue;
        }

        std::copy_n(metadata.data, metadata.numBytes, message.bytes.begin());

        message.size   = metadata.numBytes;
        message.timeMs = blockStartMs + metadata.samplePosition * NodeInfo::millisecondsPerSecond / sampleRate;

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
    const double nowMs = juce::Time::getMillisecondCounterHiRes();

    bool droppedMessages = messages.overflowed.exchange(false);

    messages.drain([this, &droppedMessages](const TimedMessage& message) {
        if (waitingCount == waitingMessages.size()) {
            droppedMessages = true;

            return;
        }

        waitingMessages[waitingCount] = message;
        ++waitingCount;
    });

    sendDueMessages(nowMs);

    if (droppedMessages) {
        silenceAllChannels();
    }
}

void VirtualMidiOutput::sendDueMessages(const double nowMs)
{
    std::size_t keptCount = 0;

    for (std::size_t index = 0; index < waitingCount; ++index) {
        const TimedMessage& message = waitingMessages[index];

        if (message.timeMs <= nowMs) {
            const juce::MidiMessage dueMessage(message.bytes.data(), message.size);

            port->sendMessageNow(dueMessage);
        }
        else {
            waitingMessages[keptCount] = message;
            ++keptCount;
        }
    }

    waitingCount = keptCount;
}

void VirtualMidiOutput::silenceAllChannels()
{
    waitingCount = 0;

    for (int channel = NodeInfo::minimumMidiChannel; channel <= NodeInfo::maximumMidiChannel; ++channel) {
        port->sendMessageNow(juce::MidiMessage::allNotesOff(channel));
    }
}
