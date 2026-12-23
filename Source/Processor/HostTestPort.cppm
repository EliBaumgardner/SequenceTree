export module SequenceTree.Processor:HostTestPort;

import "Libraries/JuceProcessor.h";
import std;

/*
    HostTestPort lets a local test program inspect a build of SequenceTree running inside a
    supported plugin host. Only a Debug build outside Windows, or a release build configured to
    include it, compiles the port and gives the processor one; listensInThisBuild says which.
    HostTestPort::writePortFile tells the test program which local port to connect to.

    HostTestPort::answer runs on the message thread. It reports the playback status, sends the
    saved state to the test program or replaces the state with one the program sent. The processor
    supplies audio measurements through the atomic values in Readings.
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
        inline void recordPrepare(double preparedSampleRate, int blockSize) noexcept
        {
            if constexpr (listensInThisBuild) {
                sampleRate       .store(preparedSampleRate);
                preparedBlockSize.store(blockSize);
            }
        }

        inline void recordBlock(int blockSize, double bpm) noexcept [[clang::nonblocking]]
        {
            if constexpr (listensInThisBuild) {
                lastBlockSize.store(blockSize);
                hostBpm      .store(bpm);

                blocksProcessed.fetch_add(1);
            }
        }

        std::atomic<double> sampleRate { 0.0 };
        std::atomic<double> hostBpm    { 0.0 };

        std::atomic<int> preparedBlockSize { 0 };
        std::atomic<int> lastBlockSize     { 0 };

        std::atomic<std::int64_t> blocksProcessed { 0 };
    };

    static_assert(std::atomic<double>::is_always_lock_free);
    static_assert(std::atomic<std::int64_t>::is_always_lock_free);

    static constexpr bool listensInThisBuild = SEQUENCETREE_HOST_TEST_PORT;

private:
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
