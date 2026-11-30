#pragma once

#include "Processor/Channels/AudioUIBridge.h"
#include "NoteScheduler.h"
#include "Processor/Playback/Dispatch/TraversalDispatcher.h"

/*
    The part of playback that starts and ends notes over time. Each block it works through
    everything due inside the block, in order: a note whose length runs out is ended at its exact
    sample, and then its ornament moves on, a chord voice ends, or the traversal plays its next
    node; traversals that flags delayed are started. A note whose node was deleted while it sounds
    is ended and its traversal restarts from its root. When the tempo changes, everything waiting is
    rescaled so it still lands at the same point in the music.

    A block works through a fixed number of these at most, so a graph with far more due at once
    cannot hold up the audio thread; whatever is still due then plays at the start of the next
    block, and a flag tells the editor that notes ran late.

    PlaybackEngine has two, one for playback and one for note preview, each with its own list of
    notes and its own dispatcher, run on the audio thread.
*/

class EventManager
{
public:

    EventManager(AudioUIBridge& bridgeRef, NoteBudget& budget);

    void followTempo  (double tempoMultiplier) noexcept [[clang::nonblocking]];
    void processEvents(int numSamples, const DispatchContext& context) noexcept [[clang::nonblocking]];

    AudioUIBridge& bridge;

    NoteScheduler       scheduler;
    TraversalDispatcher dispatcher { scheduler, bridge };

    double lastTempoMultiplier = 0.0;

    static constexpr int maxEventsPerBlock = 4096;

private:

    void handleOrphanNotes(const DispatchContext& context);
};
