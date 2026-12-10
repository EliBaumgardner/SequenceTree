#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

/*
    A local network port that lets a test script ask the plugin how its host is running it, while
    the plugin sits inside a DAW. It exists only in debug builds loaded by a DAW JUCE recognises,
    so the standalone app, the test programs and release builds never open it.

    On construction it listens on the loopback address on a port the system picks, and writes a
    small file naming the plugin, its process and that port into JuceLoader's ports folder, where
    run-plugin test finds it; the file is deleted again when the plugin closes. Each request is
    one JSON object in JUCE's interprocess message framing and gets one JSON object back: the
    plugin's status (host, wrapper, sample rate, block sizes, blocks played, whether the host is
    playing and its tempo), its saved state, or a state to load in place of the current one.

    Requests are answered on the message thread. What the audio thread knows reaches it only
    through the atomics in Readings, which the processor writes in prepareToPlay and processBlock.
    Connections are made on the server's own thread, so the list that owns them is locked, and a
    finished connection is deleted when the next one arrives rather than from its own callback.
*/

class HostTestPort : private juce::InterprocessConnectionServer
{
public:
    struct Readings;

    HostTestPort(juce::AudioProcessor& processor, const Readings& readings, const std::atomic<bool>& hostPlaying);
    ~HostTestPort() override;

    juce::var answer(const juce::var& request);

    struct Readings
    {
        std::atomic<double> sampleRate { 0.0 };
        std::atomic<double> hostBpm    { 0.0 };

        std::atomic<int> preparedBlockSize { 0 };
        std::atomic<int> lastBlockSize     { 0 };

        std::atomic<std::int64_t> blocksProcessed { 0 };
    };

    static_assert(std::atomic<double>::is_always_lock_free);
    static_assert(std::atomic<std::int64_t>::is_always_lock_free);

private:
    class Connection;

    juce::InterprocessConnection* createConnectionObject() override;

    juce::var status    ();
    juce::var savedState();
    juce::var loadState (const juce::var& request);

    void writePortFile();

    static juce::var  refusal    (const juce::String& reason);
    static juce::File portsFolder();

    enum class Command
    {
        Status,
        GetState,
        SetState,
        Unknown
    };

    class Connection : public juce::InterprocessConnection
    {
    public:
        explicit Connection(HostTestPort& owner);
        ~Connection       () override;

        void connectionMade () override;
        void connectionLost () override;
        void messageReceived(const juce::MemoryBlock& message) override;

    private:
        HostTestPort& owner;
    };

    juce::AudioProcessor& processor;

    const Readings& readings;

    const std::atomic<bool>& hostPlaying;

    juce::CriticalSection connectionsLock;

    std::vector<std::unique_ptr<Connection>> connections;

    juce::File portFile;

    static std::atomic<int> instancesStarted;

    static constexpr int anyFreePort = 0;

    static constexpr const char* loopbackAddress = "127.0.0.1";
};
