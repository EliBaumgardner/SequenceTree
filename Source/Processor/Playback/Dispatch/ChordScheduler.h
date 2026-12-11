#pragma once

#include "Core/BoundedList.h"
#include "Core/Traversal/NodeRowMap.h"
#include "Processor/Channels/AudioUIBridge.h"
#include "Processor/Playback/DispatchContext.h"
#include "Processor/Playback/NoteScheduler.h"
#include "NoteDispatch.h"

#include <utility>

/*
    The scheduler for chords: the nodes that sound together with the node a walk plays because the
    arrow to them has no length. From the played node it follows every such arrow, and from each
    node it reaches follows theirs in turn, sounding and lighting each one whose count comes round,
    so a chord can spread across several levels of the graph. A node is sounded at most once per
    chord, however many arrows reach it.

    TraversalDispatcher owns it, on the audio thread. The nodes waiting to be followed are held in
    room reserved when it is made, and a chord that reaches more nodes than that room holds stops
    spreading rather than growing it.
*/

class ChordScheduler
{
public:

    ChordScheduler(NoteScheduler& scheduler, AudioUIBridge& bridge);

    void scheduleChord(const NoteDispatch& dispatch, const DispatchContext& context, int parentCount, int transpose) noexcept [[clang::nonblocking]];

private:

    [[nodiscard]] bool markChordVisited(int nodeId);

    NoteScheduler& scheduler;
    AudioUIBridge& bridge;

    NodeRowMap chordVisits;

    static constexpr int chordFrontierCapacity = NodeRowMap::maxRows + 1;

    BoundedList<std::pair<int, int>> chordFrontier { chordFrontierCapacity };
};
