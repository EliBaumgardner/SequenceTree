export module SequenceTree.Processor:FlagScheduler;

import "JuceKit/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :DispatchContext;
import :NoteDispatch;

/*
    FlagScheduler starts or stops a named voice when the delay on a flag's incoming arrow expires.
    It keeps pending instructions across audio blocks. If the waiting list fills, it acts on the
    newest instruction immediately because dropping a stop could leave a voice running
    indefinitely.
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
