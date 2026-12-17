module;

#include <array>
#include <cstddef>

export module SequenceTree.Processor:FlagScheduler;

import SequenceTree.Core;
import SequenceTree.Libraries;

import :DispatchContext;
import :NoteScheduler;

/*
    FlagScheduler acts on traversal flags, graph nodes that start or remove another traversal.
    When the visit count triggers a start, the connecting arrow determines the delay. EventManager
    calls FlagScheduler::startNextDue when the delay expires, even if playback has moved into a
    later audio block.

    If the queue of delayed starts is full, FlagScheduler starts the traversal immediately and
    reports the timing change through AudioUIBridge.
*/

export class AudioUIBridge;
class TraversalDispatcher;

class FlagScheduler
{
public:

    struct PendingStart
    {
        int flagNodeId = -1;

        double remainingSamples = 0.0;

        TraversalInfo::Key hostKey;

        bool active = false;
    };

    FlagScheduler(TraversalDispatcher& owner, AudioUIBridge& bridgeRef);

    void dispatchFlags(const GraphSnapshot::Node& node, const TraversalInfo::Key& hostKey, int parentCount, const NoteScheduler::NoteTiming& timing,
                       const DispatchContext& context) noexcept [[clang::nonblocking]];

    void advance(int numSamples) noexcept [[clang::nonblocking]];
    void clear () noexcept [[clang::nonblocking]];

    bool startNextDue(double before, const DispatchContext& context) noexcept [[clang::nonblocking]];

    static constexpr int maxPendingStarts = 64;

    std::array<PendingStart, maxPendingStarts> pendingStarts {};

private:

    void queueRemoval(const GraphSnapshot::Node& flagNode, int hostRunId, const TraversalInfo::Key& hostKey, TraversalPool& traversalMap);
    void queueStart  (const GraphSnapshot::Node& flagNode, const PendingStart& start, double sample, const DispatchContext& context);

    void startFlagTraversal(const GraphSnapshot::Node& flagNode, const TraversalInfo::Key& hostKey, double sample, const DispatchContext& context);

    TraversalDispatcher& dispatcher;
    AudioUIBridge&       bridge;
};
