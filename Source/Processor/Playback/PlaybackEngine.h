
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "EventManager.h"
#include "TraversalSession.h"
#include "Processor/Channels/AudioUIBridge.h"
#include "Processor/AudioModel/AudioSnapshotPublisher.h"

#include <atomic>
#include <optional>
#include <vector>

/*
    The playback of one audio block: it takes the current snapshot of the graph, the host's
    transport and the plugin's parameters, and runs the walks. It follows the host's play state and
    tempo, turns a jump in the host's position into a silent catch-up, sends the note-offs left over
    from the previous block, and silences, suspends or resumes notes when playback is reset, stopped
    or started, before driving the block's traversals and the note preview beside them. While the
    preview tool is in use the live traversals are suspended as if stopped; when it is left they
    resume where they were, or, synced to the host, catch up silently to the host's position.

    It owns the running traversals and two event managers, one for playback and one for preview. The
    processor owns it and calls it from its audio callback; the editor starts, stops and resets
    playback through flags it reads at the start of each block.
*/

class PlaybackEngine
{
public:

    struct BlockInfo;

    explicit PlaybackEngine(AudioUIBridge& bridge);

    void prepare     (double sampleRate);
    void processBlock(const Snapshot* snapshot, juce::MidiBuffer& midiMessages, const BlockInfo& block) noexcept [[clang::nonblocking]];
    void releaseNotes ();

    struct TempoInfo
    {
        static constexpr double referenceBpm             = 120.0;
        static constexpr double relocationToleranceBeats = 1.0 / 64.0;
        static constexpr double secondsPerMinute         = 60.0;

        double currentSampleRate = 44100.0;
        double hostBpm           = 0.0;

        int countInSamples = 0;

        bool hostWasPlaying    = false;
        bool hostPositionKnown = false;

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

    std::vector<juce::MidiMessage> pendingNoteOffs;

private:

    struct WalkRequest;

    void cleanScriptPool    (ScriptProgram& script, const BlockInfo& block) const noexcept [[clang::nonblocking]];
    void followHostTransport(const BlockInfo& block, bool previewToolLeft) noexcept [[clang::nonblocking]];
    void driveWalk          (const Snapshot& snap, juce::MidiBuffer& midiMessages, const BlockInfo& block, const WalkRequest& request) noexcept;

    DispatchContext blockContext(const Snapshot& snap, juce::MidiBuffer& midiMessages, const BlockInfo& block) noexcept;

    struct WalkRequest
    {
        bool playing         = false;
        bool resetHit        = false;
        bool replayThisBlock = false;
    };
};
