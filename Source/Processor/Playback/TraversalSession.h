#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "Core/BoundedList.h"
#include "Core/Traversal/TraversalPool.h"
#include "Processor/Channels/CommandFifo.h"
#include "Processor/Channels/EditorCommands.h"
#include "Processor/Playback/Dispatch/DispatchContext.h"
#include "Processor/Playback/Dispatch/TraversalDispatcher.h"
#include "Core/Model/GraphSnapshot.h"
#include "Core/Script/ScriptProgram.h"
#include <atomic>
#include <cstdint>

/*
    The owner of which traversals are running. It starts traversals from the graph's roots, removes
    those whose root or assignment was deleted, and silences, suspends or resumes their notes as
    playback stops and resumes. When the host jumps to a new position, it runs the walks forward silently
    to that point, a share of each  block at a time (all at once when rendering offline), before playing live again.
    A jump made while the host is stopped leaves the walks waiting at the new point, so starting the host plays
    on from there; a jump back to the very start clears them instead, so starting the host begins the walks
    afresh and their first notes are heard. The notes of a silent run never count against the room the host's MIDI buffer has.
    Note preview runs beside it in a set of traversals of its own, and while the preview tool is in use the live
    traversals stand still, so only the previewed part is heard.

    PlaybackEngine owns it and drives it on the audio thread, and note preview requests reach it
    through a queue.
*/

class EventManager;

class TraversalSession
{
public:

    enum class Playback;

    TraversalSession(EventManager& eventManager, EventManager& previewEventManager);

    void clearTraversals ()                         noexcept [[clang::nonblocking]];
    void setTraversalScript(ScriptProgram* script) noexcept [[clang::nonblocking]];

    void silenceAllNotes     (juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]];
    void suspendActiveNotes  (juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]];
    void resumeSuspendedNotes(const DispatchContext& context) noexcept [[clang::nonblocking]];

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

    void syncActiveTraversals   (const GraphSnapshot::NodeMap& nodes);
    void removeDeletedTraversals(const GraphSnapshot::NodeMap& nodes, juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]];
    void startMissingTraversals (const DispatchContext& context)                                      noexcept [[clang::nonblocking]];
    void syncTraversalLoopLimits(const DispatchContext& context);

    void startTraversal    (const GraphSnapshot::Node& rootNode, const TraversalInfo::Settings& traversal, const DispatchContext& context);
    void stopTraversalNotes(int runId, juce::MidiBuffer& midiMessages);

    void startPreview(const EditorCommands::Preview& request, const DispatchContext& context);
    void stopPreview (juce::MidiBuffer& midiMessages);

    void finishReplay(const DispatchContext& context, bool playing) noexcept [[clang::nonblocking]];

    static int homeRootId(const TraversalPool::Instance& instance) noexcept [[clang::nonblocking]];

    EventManager& eventManager;
    EventManager& previewEventManager;

    static constexpr int scratchCapacity         = 256;
    static constexpr int maxConcurrentTraversals = 128;
    static constexpr int maxPreviewTraversals    = 16;
    static constexpr int previewRunIdBase        = 1 << 24;

    BoundedList<int> activeRootIdScratch { scratchCapacity };
    BoundedList<int> restartRootScratch  { scratchCapacity };
    BoundedList<int> removedRunIdScratch { maxConcurrentTraversals };

    static constexpr int replayMidiCapacityBytes = 65536;

    static constexpr double replayChunkSamples = 1024.0;
    static constexpr double replayShareOfBlock = 0.25;

    juce::MidiBuffer replayMidi;

    std::uint64_t syncedGraphGeneration = 0;
    std::uint64_t syncedPoolEpoch       = 0;
};
