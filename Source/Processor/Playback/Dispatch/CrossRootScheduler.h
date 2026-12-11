#pragma once

#include "Core/Model/GraphSnapshot.h"
#include "Core/Traversal/TraversalLogic.h"
#include "Processor/Channels/AudioUIBridge.h"
#include "Processor/Playback/DispatchContext.h"
#include "Processor/Playback/NoteScheduler.h"
#include "NoteDispatch.h"

#include <vector>

/*
    The scheduler for cross root tree connections: arrows from a node to another tree's root that
    start a walk of that tree alongside the one already playing. When a walk plays a node, each such
    arrow whose count comes round lights the other root, sends a silent note along the arrow for its
    length and draws the arrow on the canvas. When that note ends, the other tree starts its own
    walks, one for each traversal it has, unless they are already running.

    TraversalDispatcher owns it and plays the first node of each walk it starts, on the audio
    thread. The arrows that fire for one node are gathered into room reserved when it is made.
*/

class TraversalDispatcher;

class CrossRootScheduler
{
public:

    CrossRootScheduler(TraversalDispatcher& owner, NoteScheduler& scheduler, AudioUIBridge& bridge);

    void scheduleConnections(const NoteDispatch& dispatch, const DispatchContext& context)                                                          noexcept [[clang::nonblocking]];
    void finishConnection   (int rootNodeId, const TraversalLogic& hostTraversal, int runId, const DispatchContext& context, double sample) noexcept [[clang::nonblocking]];

private:

    void startTraversal(const GraphSnapshot::Node& targetRootNode, const TraversalInfo::Settings& traversal, double sample, const DispatchContext& context);

    TraversalDispatcher& dispatcher;
    NoteScheduler&       scheduler;
    AudioUIBridge&       bridge;

    BoundedList<int> crossTreeScratch { TraversalLogic::maxCrossTreeTargets };
};
