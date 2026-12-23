export module SequenceTree.Processor:PlaybackEngine;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :AudioSnapshotPublisher;
import :AudioUIBridge;
import :EventManager;
import :TraversalSession;

/*
    PlaybackEngine converts the current graph, traversal rule and playback position into MIDI for
    the host. SequenceTreeAudioProcessor calls PlaybackEngine::processBlock once for each interval
    of audio the host requests.

    TraversalSession tracks the running walks. Separate EventManager instances handle playback and
    note previews. Selecting the preview tool suspends the normal walks so the user hears the
    chosen passage in isolation.

    When playback follows the host and the host jumps to a new position, the engine can advance
    the walks silently to reconstruct the notes due there.

    Opening another patch or restoring a state raises Snapshot::restoreCount. The first block that
    sees a different count ends every walk, preview, replay and note of the old patch, so playback
    starts from the new patch's first root and nothing of the old one runs inside the new graph.

    A restart comes either from a new patch or from the reset button, and PlaybackEngine::Restart
    says which. The reset button restarts the walks that are playing, unless the same block replays
    the way to a host position, which starts them from the root already.

    PlaybackEngine::processBypassed runs in place of processBlock while the host bypasses the
    plugin. It ends the sounding notes and leaves the walks where they are.

    SequenceTreeAudioProcessor owns the PlaybackEngine. Its processing runs on the audio thread,
    and the editor reaches it only through the atomic values and queues it declares public.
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
        float velocityParameter = 0.0f;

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
