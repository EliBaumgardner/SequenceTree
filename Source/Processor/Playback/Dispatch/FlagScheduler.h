#pragma once

#include "Core/Traversal/TraversalPool.h"
#include "Processor/Playback/DispatchContext.h"
#include "Processor/Playback/NoteScheduler.h"

#include <array>

/*
    The handler for traversal flags, the nodes that start or stop another traversal when a walk
    passes them. It decides whether each flag fires - when the node's count reaches a multiple of
    the flag's limit - and holds the starts that wait for their arrow's duration until they are due,
    which may be in a later block. A removing flag ends its traversal with the current note. A fixed
    number of starts can wait at once; one that finds no room is made at once instead of after its
    delay, and a flag on the bridge tells the editor.

    TraversalDispatcher owns it, and EventManager starts the due ones between notes.
*/

class AudioUIBridge;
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
