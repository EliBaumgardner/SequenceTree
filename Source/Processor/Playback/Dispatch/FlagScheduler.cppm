export module SequenceTree.Processor:FlagScheduler;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :DispatchContext;
import :NoteDispatch;

/*
    FlagScheduler acts on traversal flags, graph nodes that start or stop the traversal they name.
    A flag fires on every visit to its host that is a multiple of its count limit, as often as its
    probability says. The arrow that leads to the flag sets the delay. EventManager calls
    FlagScheduler::fireNextDue when the delay expires, even if playback has moved into a later
    audio block.

    A start flag begins its traversal at the node it is connected to, unless that traversal is
    already walking there. A stop flag marks every walk of the traversal it names, wherever that
    walk is, and TraversalDispatcher ends a marked walk when its current note ends.

    If every place for a delayed flag is taken, FlagScheduler fires the flag at once and reports
    the timing change through AudioUIBridge.

    TraversalDispatcher owns the FlagScheduler, which runs on the audio thread.
*/

export class AudioUIBridge;
class TraversalDispatcher;

export class FlagScheduler
{
public:

    struct PendingFlag
    {
        NodeInfo::Id flagNodeId {};

        double remainingSamples = 0.0;

        TraversalInfo::Key hostKey;

        bool active = false;
    };

    FlagScheduler(TraversalDispatcher& owner, AudioUIBridge& bridgeRef);

    void dispatchFlags(const NoteDispatch& dispatch, int parentCount, const DispatchContext& context) noexcept [[clang::nonblocking]];

    void advance(int numSamples) noexcept [[clang::nonblocking]];
    void clear () noexcept [[clang::nonblocking]];

    bool fireNextDue(double before, const DispatchContext& context) noexcept [[clang::nonblocking]];

    static constexpr int maxPendingFlags = 64;

    std::array<PendingFlag, maxPendingFlags> pendingFlags {};

private:

    void queueFlag(const PendingFlag& flag, double hostSample, const DispatchContext& context) noexcept [[clang::nonblocking]];
    void fireFlag (const PendingFlag& flag, const DispatchContext& context)                    noexcept [[clang::nonblocking]];

    static void stopRuns(const TraversalInfo::Key& key, TraversalPool& runs) noexcept [[clang::nonblocking]];

    TraversalDispatcher& dispatcher;
    AudioUIBridge&       bridge;
};
