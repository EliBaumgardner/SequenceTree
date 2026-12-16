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
    TraversalSession manages the walks that PlaybackEngine runs through the graph.
    TraversalSession::syncWithGraph starts or removes traversals as the roots and their
    assignments change. NotePreviewGestures sends requests to a separate set of preview traversals
    through previewRequests.

    After a change in host position, TraversalSession::beginReplay reconstructs playback without
    sending the intervening notes to the host.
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
