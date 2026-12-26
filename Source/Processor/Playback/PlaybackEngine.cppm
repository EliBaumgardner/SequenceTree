export module SequenceTree.Processor:PlaybackEngine;

import "JuceKit/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :AudioSnapshotPublisher;
import :AudioUIBridge;
import :EventManager;
import :TraversalSession;

/*
    PlaybackEngine uses the host's transport or the standalone controls to decide which part of
    the sequence to play in each audio block. Bypassing the plugin silences notes while preserving
    each voice's position. Loading another patch discards those positions because the new graph
    can reuse node identifiers for different music.
*/

export class PlaybackEngine
{
public:

    struct BlockInfo;

    explicit PlaybackEngine(AudioUIBridge& bridge);

    void prepare     (double sampleRate);
    void processBlock(const Snapshot* snapshot, juce::MidiBuffer& midiMessages, const BlockInfo& block) noexcept [[clang::nonblocking]];

    void processBypassed(juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]];
    void releaseNotes   ();

    struct TempoInfo
    {
        static constexpr double referenceBpm             = 120.0;
        static constexpr double relocationToleranceBeats = 1.0 / 64.0;
        static constexpr double secondsPerMinute         = 60.0;

        double currentSampleRate = 44100.0;
        double hostBpm           = 0.0;

        int countInSamples = 0;

        bool hostWasPlaying      = false;
        bool hostPositionKnown   = false;
        bool wholeBlockCountedIn = false;

        double expectedMinutes = 0.0;
        double expectedBpm     = 0.0;

        std::optional<double> expectedPpq;
        std::optional<double> pendingRelocationSamples;
    };

    struct BlockInfo
    {
        juce::AudioPlayHead* playHead = nullptr;

        float tempoParameter    = 1.0f;
        float velocityParameter = NodeInfo::maximumMidiVelocity;

        int numSamples = 0;
        int transpose  = 0;

        bool followsHost  = false;
        bool syncedToHost = false;
        bool offline      = false;
    };

    TempoInfo tempoInfo;

    std::atomic<bool> standalonePlayRequested { false };

    std::atomic<bool> isPlaying            { false };
    std::atomic<bool> resetRequested       { false };
    std::atomic<bool> playbackStateChanged { false };

    bool wasLivePlaying       = false;
    bool previewToolWasActive = false;

    NoteBudget noteBudget;

    EventManager eventManager;
    EventManager previewEventManager;

    TraversalSession traversalSession;

    juce::MidiBuffer pendingNoteOffs;

private:

    struct WalkRequest;

    enum class Restart { None, Reset, NewPatch };

    Restart takeRestart(const Snapshot* snapshot) noexcept [[clang::nonblocking]];

    void beginMidi          (juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]];
    void reportLimits       () noexcept [[clang::nonblocking]];
    void cleanScriptPool    (ScriptProgram& script, const BlockInfo& block) const noexcept [[clang::nonblocking]];
    void followHostTransport(const BlockInfo& block, bool previewToolLeft) noexcept [[clang::nonblocking]];
    void followHostPosition (const BlockInfo& block, double hostPpq, bool hostPlaying, bool jumpForced) noexcept [[clang::nonblocking]];
    void driveWalk          (const Snapshot& snap, juce::MidiBuffer& midiMessages, const BlockInfo& block, const WalkRequest& request) noexcept;

    DispatchContext blockContext(const Snapshot& snap, juce::MidiBuffer& midiMessages, const BlockInfo& block) noexcept;

    struct WalkRequest
    {
        bool playing         = false;
        bool resetHit        = false;
        bool replayThisBlock = false;
    };

    std::uint64_t playedRestoreCount = 0;
};
