export module SequenceTree.Processor:TraversalSession;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :BridgeRecording;
import :CommandFifo;
import :DispatchContext;
import :EditorCommands;
import :FlagScheduler;
import :NoteScheduler;

/*
    TraversalSession decides which walks run through the graph during playback and previews.
    TraversalSession::syncWithGraph starts or removes traversals as the roots and their
    assignments change. NotePreviewGestures sends requests to a separate set of preview traversals
    through previewRequests.

    After a change in host position, TraversalSession::beginReplay reconstructs playback without
    sending the intervening notes to the host. A saved position can supply the starting state when
    the graph, script and playback settings still match.

    TraversalSession runs on the audio thread. The editor's thread reaches it only through
    previewRequests and previewToolActive.
*/

export class EventManager;
export class PlaybackEngine;

export class TraversalSession
{
public:

    enum class Playback;

    TraversalSession(EventManager& eventManager, EventManager& previewEventManager);

    void clearTraversals ()                         noexcept [[clang::nonblocking]];
    void setTraversalScript(ScriptProgram* script) noexcept [[clang::nonblocking]];

    void silenceAllNotes     (juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]];
    void discardPreviews     (juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]];
    void leavePatch          (juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]];
    void suspendActiveNotes  (juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]];

    void restartActiveTraversals(const DispatchContext& context) noexcept [[clang::nonblocking]];
    void syncWithGraph          (const DispatchContext& context) noexcept [[clang::nonblocking]];

    void playPreview(const DispatchContext& context, int numSamples)                     noexcept [[clang::nonblocking]];
    void beginReplay(const DispatchContext& context, double targetSamples, bool playing) noexcept [[clang::nonblocking]];

    bool startTraversalsFromFirstRoot(const DispatchContext& context)      noexcept [[clang::nonblocking]];

    Playback continueReplay(const DispatchContext& context, int numSamples, bool playing) noexcept [[clang::nonblocking]];

    enum class Playback { Live, Suspended, Replaying, Cued };

    TraversalPool traversals;
    TraversalPool previewTraversals;

    static constexpr int previewRequestCapacity = 16;

    CommandFifo<EditorCommands::Preview, previewRequestCapacity> previewRequests;

    std::atomic<bool> previewToolActive { false };

    Playback playback = Playback::Live;

    bool renderingOffline = false;

    double replayRemainingSamples = 0.0;

private:

    void syncActiveTraversals   (const GraphSnapshot::NodeMap& nodes)                                 noexcept [[clang::nonblocking]];
    void removeDeletedTraversals(const GraphSnapshot::NodeMap& nodes, juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]];
    void startMissingTraversals (const DispatchContext& context)                                      noexcept [[clang::nonblocking]];
    void syncTraversalLoopLimits(const DispatchContext& context)                                      noexcept [[clang::nonblocking]];

    void stopTraversalNotes(int runId, juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]];

    void applyPreviewRequest(const EditorCommands::Preview& request, const DispatchContext& context) noexcept [[clang::nonblocking]];
    void startPreview       (const EditorCommands::Preview& request, const DispatchContext& context) noexcept [[clang::nonblocking]];
    void stopPreview        (juce::MidiBuffer& midiMessages)                                         noexcept [[clang::nonblocking]];

    void startReplayFromRoot(const DispatchContext& context, NoteOutput replayOutput) noexcept [[clang::nonblocking]];
    void processReplayChunks(const DispatchContext& replayContext, int numSamples, int heardBlockBytes) noexcept [[clang::nonblocking]];
    void finishReplay       (const DispatchContext& context, bool playing) noexcept [[clang::nonblocking]];

    void saveCheckpoint(const DispatchContext& context) noexcept [[clang::nonblocking]];

    bool restoreCheckpoint(const DispatchContext& context, double targetSamples) noexcept [[clang::nonblocking]];

    static NodeInfo::Id homeRootId(const TraversalPool::Instance& instance) noexcept [[clang::nonblocking]];

    friend class PlaybackEngine;

    struct ReplaySettings
    {
        double sampleRate      = 0.0;
        double tempoMultiplier = 0.0;
        double velocityScale   = 0.0;

        int transpose = 0;

        std::uint64_t graphGeneration  = 0;
        std::uint64_t scriptGeneration = 0;

        bool operator==(const ReplaySettings&) const = default;
    };

    struct Checkpoint
    {
        TraversalPool walks { maxConcurrentTraversals, NodeRowSlab::playbackRowCapacity };

        BoundedList<NoteScheduler::ActiveNote> notes { NoteScheduler::maxExpectedActiveNotes };

        std::array<FlagScheduler::PendingFlag, FlagScheduler::maxPendingFlags> flags {};

        BridgeRecording recording;
        ReplaySettings  settings;

        double position = 0.0;
    };

    EventManager& eventManager;
    EventManager& previewEventManager;

    static constexpr int scratchCapacity         = 256;
    static constexpr int maxConcurrentTraversals = 128;
    static constexpr int maxPreviewTraversals    = 16;
    static constexpr int previewRunIdBase        = 1 << 24;
    static constexpr int seedVisitsPerSample     = 16;

    BoundedList<EditorCommands::Preview> takenPreviewRequests { previewRequestCapacity };

    BoundedList<NodeInfo::Id> activeRootIdScratch { scratchCapacity };
    BoundedList<NodeInfo::Id> restartRootScratch  { scratchCapacity };
    BoundedList<int>          removedRunIdScratch { maxConcurrentTraversals };

    static constexpr int replayMidiCapacityBytes = 65536;

    static constexpr double replayChunkSamples = 1024.0;
    static constexpr double replayShareOfBlock = 0.25;

    juce::MidiBuffer replayMidi;

    Checkpoint checkpoint;

    ReplaySettings replaySettings;

    double requestedPosition = 0.0;
    double replayPosition    = 0.0;

    std::uint64_t syncedGraphGeneration = 0;
    std::uint64_t syncedPoolEpoch       = 0;
};
