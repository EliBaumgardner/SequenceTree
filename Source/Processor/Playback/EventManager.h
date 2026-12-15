#pragma once

#include "Processor/Channels/AudioUIBridge.h"
#include "Processor/Playback/Dispatch/NoteScheduler.h"
#include "Processor/Playback/Dispatch/TraversalDispatcher.h"

#include <cstdint>
#include <optional>

/*
    The part of playback that starts and ends notes over time. Each block it works through
    everything due inside the block, in order: a note whose length runs out is ended at its exact
    sample, and then its ornament moves on, a chord voice ends, or the traversal plays its next
    node; traversals that flags delayed are started. When the graph has changed, a note whose node
    was deleted while it sounds is ended and its traversal restarts from its root. When the tempo
    changes, everything waiting is rescaled so it still lands at the same point in the music.

    A block works through a fixed number of these at most, and stops sooner once the scripts run
    for them have used the block's allowance of script safepoints, which is set by the block's
    length, so neither a graph with far more due at once nor a slow script can hold up the audio
    thread; whatever is still due then plays at the start of the next block, and a flag tells the
    editor that notes ran late. A block rendered offline has no deadline, so the allowance of
    safepoints is not applied to it.

    PlaybackEngine has two, one for playback and one for note preview, each with its own list of
    notes and its own dispatcher, run on the audio thread.
*/

class EventManager
{
public:

    EventManager(AudioUIBridge& bridgeRef, NoteBudget& budget);

    void followTempo(double tempoMultiplier) noexcept [[clang::nonblocking]];

    bool processEvents(int numSamples, const DispatchContext& context, double deadlineMs = 0.0) noexcept [[clang::nonblocking]];

    AudioUIBridge& bridge;

    NoteScheduler       scheduler;
    TraversalDispatcher dispatcher { scheduler, bridge };

    double lastTempoMultiplier = 0.0;

    static constexpr int maxEventsPerBlock = 4096;

    static constexpr double scriptSafepointsPerSecond = 8'000'000.0;

private:

    void handleOrphanNotes(const DispatchContext& context);
    void finishExpiredNote(const NoteScheduler::ActiveNote& expiredNote, double expiryTime, const DispatchContext& context) noexcept [[clang::nonblocking]];

    std::optional<std::uint64_t> checkedGraphGeneration;
};
