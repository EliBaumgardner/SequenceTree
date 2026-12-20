module;

#include "Core/TrustedNonblocking.h"

module SequenceTree.Processor;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

std::set<juce::String> VirtualMidiOutput::claimedPortNames;
std::mutex             VirtualMidiOutput::claimedPortNamesLock;

VirtualMidiOutput::VirtualMidiOutput()
    : juce::Thread(JucePlugin_Name " MIDI port"),
      portName    (claimPortName())
{
    const juce::Thread::RealtimeOptions senderTiming = juce::Thread::RealtimeOptions().withPeriodMs(drainIntervalMs);

    port = juce::MidiOutput::createNewDevice(portName);

    if (port == nullptr) {
        return;
    }

    if (! startRealtimeThread(senderTiming)) {
        startThread(juce::Thread::Priority::highest);
    }
}

VirtualMidiOutput::~VirtualMidiOutput()
{
    signalThreadShouldExit();

    senderAsleep.store(false);
    senderAsleep.notify_one();

    stopThread(noStopTimeout);

    releasePortName(portName);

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

    queueBlock(midiMessages, blockStartMs, sampleRate);

    TRUSTED_NONBLOCKING(const bool messagesWaiting = messages.hasPending());

    if (messagesWaiting && senderAsleep.exchange(false)) {
        TRUSTED_NONBLOCKING(senderAsleep.notify_one());
    }
}

juce::String VirtualMidiOutput::claimPortName()
{
    const juce::Array<juce::MidiDeviceInfo> existingPorts = juce::MidiInput::getAvailableDevices();

    const std::scoped_lock lock(claimedPortNamesLock);

    juce::String name = JucePlugin_Name;

    int portNumber = 2;

    const auto taken = [&existingPorts, &name]() {
        const auto sameName = [&name](const juce::MidiDeviceInfo& existing) { return existing.name == name; };

        return claimedPortNames.contains(name) || std::ranges::any_of(existingPorts, sameName);
    };

    while (taken()) {
        name = juce::String(JucePlugin_Name) + " " + juce::String(portNumber++);
    }

    claimedPortNames.insert(name);

    return name;
}

void VirtualMidiOutput::releasePortName(const juce::String& name)
{
    const std::scoped_lock lock(claimedPortNamesLock);

    claimedPortNames.erase(name);
}

void VirtualMidiOutput::queueBlock(const juce::MidiBuffer& midiMessages, const double blockStartMs, const double sampleRate) noexcept [[clang::nonblocking]]
{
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

void VirtualMidiOutput::run()
{
    while (! threadShouldExit()) {
        const double nowMs = juce::Time::getMillisecondCounterHiRes();

        forwardMessages(nowMs);

        if (waitingCount > 0 || nowMs < awakeUntilMs) {
            wait(drainIntervalMs);

            continue;
        }

        senderAsleep.store(true);

        if (! messages.hasPending() && ! threadShouldExit()) {
            senderAsleep.wait(true);
        }

        senderAsleep.store(false);
    }
}

void VirtualMidiOutput::forwardMessages(const double nowMs)
{
    bool droppedMessages = messages.overflowed.exchange(false);

    if (messages.hasPending()) {
        awakeUntilMs = nowMs + idleBeforeSleepMs;
    }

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
    std::size_t dueCount = 0;

    while (dueCount < waitingCount && waitingMessages[dueCount].timeMs <= nowMs) {
        const TimedMessage& message = waitingMessages[dueCount];

        const juce::MidiMessage dueMessage(message.bytes.data(), message.size);

        port->sendMessageNow(dueMessage);

        ++dueCount;
    }

    for (std::size_t index = dueCount; index < waitingCount; ++index) {
        waitingMessages[index - dueCount] = waitingMessages[index];
    }

    waitingCount -= dueCount;
}

void VirtualMidiOutput::silenceAllChannels()
{
    waitingCount = 0;

    for (int channel = NodeInfo::minimumMidiChannel; channel <= NodeInfo::maximumMidiChannel; ++channel) {
        port->sendMessageNow(juce::MidiMessage::allNotesOff(channel));
    }
}
