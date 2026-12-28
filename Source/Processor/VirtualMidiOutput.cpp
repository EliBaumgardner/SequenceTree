module SequenceTree.Processor;

import "JuceKit/TrustedNonblocking.h";

std::set<juce::String> VirtualMidiOutput::claimedPortNames;
std::mutex             VirtualMidiOutput::claimedPortNamesLock;

VirtualMidiOutput::VirtualMidiOutput()
    : juce::Thread(JucePlugin_Name " MIDI port")
{
}

VirtualMidiOutput::~VirtualMidiOutput()
{
    signalThreadShouldExit();

    senderAsleep.store(false);
    senderAsleep.notify_one();

    stopThread(noStopTimeout);

    if (portName.isNotEmpty()) {
        releasePortName(portName);
    }

    if (sendToPort == nullptr) {
        return;
    }

    silenceAllChannels();
}

void VirtualMidiOutput::openPort()
{
    const juce::Thread::RealtimeOptions senderTiming = juce::Thread::RealtimeOptions().withPeriodMs(drainIntervalMs);

    if (isThreadRunning()) {
        return;
    }

    if (sendToPort == nullptr) {
        if (portName.isEmpty()) {
            portName = claimPortName();
        }

        port = juce::MidiOutput::createNewDevice(portName);

        if (port == nullptr) {
            return;
        }

        sendToPort = [this](const juce::MidiMessage& message) { port->sendMessageNow(message); };
    }

    if (startRealtimeThread(senderTiming) || startThread(juce::Thread::Priority::highest)) {
        return;
    }

    sendToPort = nullptr;

    port.reset();
}

void VirtualMidiOutput::mirrorBlock(const juce::MidiBuffer& midiMessages, const int sampleCount, const double sampleRate) noexcept [[clang::nonblocking]]
{
    const double clockMs         = TRUSTED_NONBLOCKING(juce::Time::getMillisecondCounterHiRes());
    const double blockDurationMs = sampleCount * NodeInfo::millisecondsPerSecond / sampleRate;

    const bool noteUnfinished = heldNotes > 0 || lastQueuedMs > clockMs;

    if (sendToPort == nullptr) {
        return;
    }

    const double blockStartMs = blockClock.startBlock(clockMs, blockDurationMs, noteUnfinished);

    queueBlock(midiMessages, blockStartMs, sampleRate);

    TRUSTED_NONBLOCKING(const bool messagesWaiting = messages.hasPending());

    if (messagesWaiting && senderAsleep.exchange(false)) {
        TRUSTED_NONBLOCKING(senderAsleep.notify_one());
    }
}

void VirtualMidiOutput::releaseHeldNotes() noexcept [[clang::nonblocking]]
{
    TimedMessage release;

    release.kind = TimedMessage::Kind::ReleaseHeldNotes;

    if (sendToPort == nullptr || heldNotes == 0) {
        return;
    }

    heldNotes = 0;

    messages.push(release);

    if (senderAsleep.exchange(false)) {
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

        const std::size_t messageSize = static_cast<std::size_t>(metadata.numBytes);

        if (messageSize > TimedMessage::maximumBytes) {
            continue;
        }

        for (const juce::uint8 byte : std::span(metadata.data, messageSize)) {
            message.bytes.push(byte);
        }

        TRUSTED_NONBLOCKING(const juce::MidiMessage note = metadata.getMessage());

        TRUSTED_NONBLOCKING(const bool startsNote = note.isNoteOn());
        TRUSTED_NONBLOCKING(const bool endsNote   = note.isNoteOff());

        message.timeMs = blockStartMs + metadata.samplePosition * NodeInfo::millisecondsPerSecond / sampleRate;
        lastQueuedMs   = message.timeMs;

        if (startsNote) {
            ++heldNotes;
        }

        if (endsNote && heldNotes > 0) {
            --heldNotes;
        }

        messages.push(message);
    }
}

void VirtualMidiOutput::run()
{
    while (! threadShouldExit()) {
        const double nowMs = juce::Time::getMillisecondCounterHiRes();

        forwardMessages(nowMs);

        if (! waitingMessages.empty() || nowMs < awakeUntilMs) {
            wait(drainIntervalMs);

            continue;
        }

        // Mark the MIDI sender asleep before checking the queue. Otherwise the audio thread could
        // queue a note, see the sender as awake and let it go to sleep with a note waiting.
        senderAsleep.store(true);

        if (! messages.hasPending() && ! threadShouldExit()) {
            senderAsleep.wait(true);
        }

        senderAsleep.store(false);
    }
}

void VirtualMidiOutput::forwardMessages(const double nowMs)
{
    bool droppedMessages = messages.takeDroppedCount() > 0;

    if (messages.hasPending()) {
        awakeUntilMs = nowMs + idleBeforeSleepMs;
    }

    messages.drain([this, &droppedMessages](const TimedMessage& message) {
        if (message.kind == TimedMessage::Kind::ReleaseHeldNotes) {
            endSoundingNotes();
        }
        else if (! waitingMessages.push(message)) {
            droppedMessages = true;
        }
    });

    sendDueMessages(nowMs);

    if (droppedMessages) {
        silenceAllChannels();
    }
}

void VirtualMidiOutput::sendDueMessages(const double nowMs)
{
    std::size_t dueCount = 0;

    while (dueCount < waitingMessages.size() && waitingMessages[dueCount].timeMs <= nowMs) {
        const TimedMessage& message = waitingMessages[dueCount];

        const int messageSize = static_cast<int>(message.bytes.size());

        const juce::MidiMessage dueMessage(message.bytes.begin(), messageSize);

        const int channelIndex = dueMessage.getChannel() - NodeInfo::minimumMidiChannel;

        const std::size_t noteSlot = static_cast<std::size_t>(channelIndex * pitchesPerChannel + dueMessage.getNoteNumber());

        const bool startsNote = dueMessage.isNoteOn();

        sendToPort(dueMessage);

        if (dueMessage.isNoteOnOrOff()) {
            soundingNotes.set(noteSlot, startsNote);
        }

        ++dueCount;
    }

    waitingMessages.removeFirst(dueCount);
}

void VirtualMidiOutput::endSoundingNotes()
{
    waitingMessages.clear();

    for (std::size_t noteSlot = 0; noteSlot < soundingNotes.size(); ++noteSlot) {
        const int slotIndex = static_cast<int>(noteSlot);

        const int channel = NodeInfo::minimumMidiChannel + slotIndex / pitchesPerChannel;
        const int pitch   = slotIndex % pitchesPerChannel;

        if (soundingNotes.test(noteSlot)) {
            sendToPort(juce::MidiMessage::noteOff(channel, pitch));
        }
    }

    soundingNotes.reset();
}

void VirtualMidiOutput::silenceAllChannels()
{
    endSoundingNotes();

    for (int channel = NodeInfo::minimumMidiChannel; channel <= NodeInfo::maximumMidiChannel; ++channel) {
        sendToPort(juce::MidiMessage::allNotesOff(channel));
    }
}
