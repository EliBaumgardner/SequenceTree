export module SequenceTree.Processor:CrossRootScheduler;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :AudioUIBridge;
import :DispatchContext;
import :NoteDispatch;
import :NoteScheduler;

/*
    CrossRootScheduler starts a second tree alongside the traversal that reached an arrow to that
    tree's root. The arrow's duration determines how long the new tree waits before starting.

    CrossRootScheduler::finishConnection starts the destination root's assigned traversals when
    the delay ends, skipping runs that are already active. The original traversal can continue
    independently.
*/

class TraversalDispatcher;

class CrossRootScheduler
{
public:

    CrossRootScheduler(TraversalDispatcher& owner, NoteScheduler& scheduler, AudioUIBridge& bridge);

    void scheduleConnections(const NoteDispatch& dispatch, const DispatchContext& context)                                                          noexcept [[clang::nonblocking]];
    void finishConnection   (NodeInfo::Id rootNodeId, const TraversalLogic& hostTraversal, int runId, const DispatchContext& context, double sample) noexcept [[clang::nonblocking]];

private:

    void startTraversal(const GraphSnapshot::Node& targetRootNode, const TraversalInfo::Settings& traversal, double sample, const DispatchContext& context);

    TraversalDispatcher& dispatcher;
    NoteScheduler&       scheduler;
    AudioUIBridge&       bridge;

    BoundedList<NodeInfo::Id> crossTreeScratch { TraversalLogic::maxCrossTreeTargets };
};
