import "JuceKit/JuceProcessor.h";
import "JuceKit/System.h";
import "JuceKit/Catch2.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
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

        arrivalSeconds.push_back(message.getTimeStamp());

        orderedCount = order.size();
    }

    juce::CriticalSection orderLock;

    juce::StringArray order;

    std::vector<double> arrivalSeconds;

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

TEST_CASE("blocks handed over in a burst are due end to end, and a block after a pause is due when it arrives", "[graph][blockclock]")
{
    BlockClock clock;

    const double blockMs  = 10.0;
    const double burstMs  = 100.0;
    const double pausedMs = 500.0;

    const double firstStart  = clock.startBlock(burstMs, blockMs, false);
    const double secondStart = clock.startBlock(burstMs, blockMs, false);
    const double thirdStart  = clock.startBlock(burstMs, blockMs, false);
    const double afterPause  = clock.startBlock(pausedMs, blockMs, false);

    CHECK(firstStart == burstMs);
    CHECK(secondStart == burstMs + blockMs);
    CHECK(thirdStart == burstMs + 2 * blockMs);
    CHECK(afterPause == pausedMs);
}

TEST_CASE("a late block with a note still sounding is due now or a tenth of a block before the last one ends, never earlier, and a silent one is due now", "[graph][blockclock]")
{
    BlockClock sounding;
    BlockClock latest;
    BlockClock silent;
    BlockClock farAhead;

    const double blockMs = 10.0;
    const double startMs = 100.0;
    const double lateMs  = 108.0;
    const double laterMs = 109.5;
    const double tenthMs = blockMs * BlockClock::catchUpShare;

    const int burstSize = 1 + static_cast<int>(BlockClock::maximumLeadMs / blockMs);

    sounding.startBlock(startMs, blockMs, true);
    latest.startBlock(startMs, blockMs, true);
    silent.startBlock(startMs, blockMs, false);

    const double caughtUp     = sounding.startBlock(lateMs, blockMs, true);
    const double neverEarlier = latest.startBlock(laterMs, blockMs, true);
    const double silentLate   = silent.startBlock(lateMs, blockMs, false);

    for (int block = 0; block < burstSize; ++block) {
        farAhead.startBlock(startMs, blockMs, true);
    }

    CHECK(caughtUp == startMs + blockMs - tenthMs);
    CHECK(silentLate == lateMs);
    CHECK(neverEarlier == laterMs);
    CHECK(farAhead.startBlock(startMs, blockMs, true) == startMs);
}

TEST_CASE("two ports opened together take different names", "[graph][midiport]")
{
    VirtualMidiOutput first;
    VirtualMidiOutput second;

    CHECK(first.portName.isEmpty());

    first.openPort();
    second.openPort();

    CHECK(first.portName.isNotEmpty());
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

    output.openPort();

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

TEST_CASE("a note the port has started ends when the host releases or resets the plugin or renders offline", "[graph][midiport]")
{
    constexpr int pollMs         = 5;
    constexpr int arrivalLimitMs = 2000;
    constexpr int startAndEnd    = 2;

    constexpr double sampleRate = 48000.0;
    constexpr double bpm        = 120.0;

    PortListener listener;

    SequenceTreeAudioProcessor processor;

    processor.virtualMidiOutput.sendToPort = [&listener](const juce::MidiMessage& message) {
        const double arrivedSeconds = juce::Time::getMillisecondCounterHiRes() / NodeInfo::millisecondsPerSecond;

        listener.handleIncomingMidiMessage(nullptr, message.withTimeStamp(arrivedSeconds));
    };

    HostedPlayback host(processor, sampleRate, playedBlockSize);

    addPlayedChain(processor);

    host.start(bpm);
    host.play(1);

    const juce::uint32 startDeadlineMs = juce::Time::getMillisecondCounter() + arrivalLimitMs;

    while (listener.noteOns.load() == 0 && juce::Time::getMillisecondCounter() < startDeadlineMs) {
        juce::Thread::sleep(pollMs);
    }

    REQUIRE(listener.noteOns.load() == 1);

    SECTION("the host releases the plugin") {
        processor.releaseResources();
    }

    SECTION("the host resets the plugin") {
        processor.reset();
    }

    SECTION("the host renders offline") {
        processor.setNonRealtime(true);

        host.play(1);
    }

    const juce::uint32 endDeadlineMs = juce::Time::getMillisecondCounter() + arrivalLimitMs;

    while (listener.orderedCount.load() < startAndEnd && juce::Time::getMillisecondCounter() < endDeadlineMs) {
        juce::Thread::sleep(pollMs);
    }

    const juce::ScopedLock lock(listener.orderLock);

    CHECK(listener.order.joinIntoString(" ") == "on off");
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

    PortListener listener;

    VirtualMidiOutput output;

    juce::MidiBuffer heldNote;
    juce::MidiBuffer lateNote;

    output.sendToPort = [&listener](const juce::MidiMessage& message) {
        const double arrivedSeconds = juce::Time::getMillisecondCounterHiRes() / NodeInfo::millisecondsPerSecond;

        listener.handleIncomingMidiMessage(nullptr, message.withTimeStamp(arrivedSeconds));
    };

    output.openPort();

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

    const juce::ScopedLock lock(listener.orderLock);

    CHECK(listener.order.joinIntoString(" ").startsWith("on off on"));
}

TEST_CASE("notes keep their length when the host delivers several blocks at once and then one at a time", "[graph][midiport]")
{
    constexpr int blockSize      = 4096;
    constexpr int middleSample   = blockSize / 2;
    constexpr int channel        = 1;
    constexpr int pitch          = 60;
    constexpr int burstBlocks    = 4;
    constexpr int blockCount     = 8;
    constexpr int blockMs        = 85;
    constexpr int pollMs         = 5;
    constexpr int arrivalLimitMs = 3000;

    constexpr double sampleRate        = 48000.0;
    constexpr double shortestNoteShare = 0.5;
    constexpr double noteSeconds       = blockSize / sampleRate;

    constexpr juce::uint8 velocity = 100;

    const juce::MidiMessage noteOn  = juce::MidiMessage::noteOn(channel, pitch, velocity);
    const juce::MidiMessage noteOff = juce::MidiMessage::noteOff(channel, pitch);

    PortListener listener;

    VirtualMidiOutput output;

    output.sendToPort = [&listener](const juce::MidiMessage& message) {
        const double arrivedSeconds = juce::Time::getMillisecondCounterHiRes() / NodeInfo::millisecondsPerSecond;

        listener.handleIncomingMidiMessage(nullptr, message.withTimeStamp(arrivedSeconds));
    };

    output.openPort();

    for (int blockIndex = 0; blockIndex < blockCount; ++blockIndex) {
        juce::MidiBuffer block;

        const bool startsNote = blockIndex % 2 == 0;

        if (startsNote) {
            block.addEvent(noteOn, middleSample);
        }
        else {
            block.addEvent(noteOff, middleSample);
        }

        if (blockIndex >= burstBlocks) {
            juce::Thread::sleep(blockMs);
        }

        output.mirrorBlock(block, blockSize, sampleRate);
    }

    const juce::uint32 arrivalDeadlineMs = juce::Time::getMillisecondCounter() + arrivalLimitMs;

    while (listener.orderedCount.load() < blockCount && juce::Time::getMillisecondCounter() < arrivalDeadlineMs) {
        juce::Thread::sleep(pollMs);
    }

    const juce::ScopedLock lock(listener.orderLock);

    REQUIRE(listener.order.joinIntoString(" ") == "on off on off on off on off");

    for (std::size_t offIndex = 1; offIndex < listener.arrivalSeconds.size(); offIndex += 2) {
        const double playedSeconds = listener.arrivalSeconds[offIndex] - listener.arrivalSeconds[offIndex - 1];

        CAPTURE(offIndex);

        CHECK(playedSeconds > noteSeconds * shortestNoteShare);
    }
}

TEST_CASE("the port catches up with the host after a burst of blocks, even while a note keeps sounding", "[graph][midiport]")
{
    constexpr int blockSize    = 480;
    constexpr int blockMs      = 10;
    constexpr int burstBlocks  = 16;
    constexpr int steadyBlocks = 200;
    constexpr int drainMs      = blockMs * burstBlocks * 2;
    constexpr int channel      = 1;
    constexpr int heldPitch    = 60;
    constexpr int lastPitch    = 64;

    constexpr double sampleRate       = 48000.0;
    constexpr double burstLeadSeconds = burstBlocks * blockSize / sampleRate;

    constexpr juce::uint8 velocity = 100;

    const juce::MidiMessage heldNote = juce::MidiMessage::noteOn(channel, heldPitch, velocity);
    const juce::MidiMessage lastNote = juce::MidiMessage::noteOn(channel, lastPitch, velocity);

    PortListener listener;

    VirtualMidiOutput output;

    juce::MidiBuffer firstBlock;
    juce::MidiBuffer emptyBlock;
    juce::MidiBuffer lastBlock;

    output.sendToPort = [&listener](const juce::MidiMessage& message) {
        const double arrivedSeconds = juce::Time::getMillisecondCounterHiRes() / NodeInfo::millisecondsPerSecond;

        listener.handleIncomingMidiMessage(nullptr, message.withTimeStamp(arrivedSeconds));
    };

    output.openPort();

    firstBlock.addEvent(heldNote, 0);
    lastBlock.addEvent(lastNote, 0);

    output.mirrorBlock(firstBlock, blockSize, sampleRate);

    for (int block = 1; block < burstBlocks; ++block) {
        output.mirrorBlock(emptyBlock, blockSize, sampleRate);
    }

    juce::uint32 blockDueMs = juce::Time::getMillisecondCounter();

    for (int block = 0; block < steadyBlocks; ++block) {
        blockDueMs += blockMs;

        juce::Time::waitForMillisecondCounter(blockDueMs);

        output.mirrorBlock(emptyBlock, blockSize, sampleRate);
    }

    const double sentSeconds = juce::Time::getMillisecondCounterHiRes() / NodeInfo::millisecondsPerSecond;

    output.mirrorBlock(lastBlock, blockSize, sampleRate);

    juce::Thread::sleep(drainMs);

    const juce::ScopedLock lock(listener.orderLock);

    REQUIRE(listener.arrivalSeconds.size() == 2);

    CHECK(listener.arrivalSeconds.back() - sentSeconds < burstLeadSeconds / 2);
}
