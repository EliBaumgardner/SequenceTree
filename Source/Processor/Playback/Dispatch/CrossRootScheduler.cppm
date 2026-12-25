export module SequenceTree.Processor:CrossRootScheduler;

import "JuceKit/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :BridgeWriter;
import :DispatchContext;
import :NoteDispatch;
import :NoteScheduler;

/*
    CrossRootScheduler starts the voices assigned to another tree while the original voice
    continues along its path. It checks which voices are already running when the connecting
    arrow's delay expires. This keeps a short repeating phrase from continually restarting a
    longer one.
*/

class TraversalDispatcher;

class CrossRootScheduler
{
public:

    CrossRootScheduler(TraversalDispatcher& owner, NoteScheduler& scheduler, BridgeWriter& writer);

    void scheduleConnections(const NoteDispatch& dispatch, const DispatchContext& context)                                                          noexcept [[clang::nonblocking]];
    void finishConnection   (NodeInfo::Id rootNodeId, const TraversalLogic& hostTraversal, int runId, const DispatchContext& context, double sample) noexcept [[clang::nonblocking]];

private:

    TraversalDispatcher& dispatcher;
    NoteScheduler&       scheduler;
    BridgeWriter&        writer;

    BoundedList<NodeInfo::Id> crossTreeScratch { TraversalLogic::maxCrossTreeTargets };
};
