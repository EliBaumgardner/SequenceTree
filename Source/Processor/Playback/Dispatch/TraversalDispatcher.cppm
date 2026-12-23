export module SequenceTree.Processor:TraversalDispatcher;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :BridgeWriter;
import :ChordScheduler;
import :CrossRootScheduler;
import :DispatchContext;
import :FlagScheduler;
import :NoteDispatch;
import :NotePlan;
import :NoteScheduler;
import :TraversalDisplay;
import :TraversalStepper;

/*
    TraversalDispatcher turns the node chosen by a traversal into notes and visual updates.
    TraversalDispatcher::pushNote starts the note and coordinates the chord, traversal flags and
    connections to other trees triggered by the same node.

    Every traversal of playback begins in TraversalDispatcher::startRun, whether a root, a
    traversal flag or an arrow from another tree starts it. A flag or an arrow leaves a run alone
    that is still walking and restarts one that has ended.

    When the note's step ends, EventManager calls TraversalDispatcher::handleExpiredNote to repeat
    the node, advance the traversal or end a traversal that a stop flag has marked.

    A preview at a high visit count first works out how its nodes stood after that many visits.
    TraversalSession grants seedVisitsLeft for each block. A run that needs more waits, and
    TraversalDispatcher::startSeededRuns plays its first note in the block that finishes the work.

    EventManager owns the TraversalDispatcher, which runs on the audio thread.
*/

class TraversalDispatcher
{
public:

    struct RunStart;

    TraversalDispatcher(NoteScheduler& scheduler, BridgeWriter& writer);

    void startRun       (const RunStart& start, const DispatchContext& context) noexcept [[clang::nonblocking]];
    void startSeededRuns(const DispatchContext& context)                        noexcept [[clang::nonblocking]];

    void pushNote         (const GraphSnapshot::Node& node, int runId, const DispatchContext& context, double sample, bool isPrimaryRepeat = false) noexcept [[clang::nonblocking]];
    void handleExpiredNote(const NoteScheduler::ActiveNote& expiredNote, double expiryTime, const DispatchContext& context)                         noexcept [[clang::nonblocking]];

    struct RunStart
    {
        const GraphSnapshot::Node&     startNode;
        const TraversalInfo::Settings& traversal;

        TraversalRuntime runtime {};

        double sample = 0.0;
    };

    int seedVisitsLeft = 0;

    FlagScheduler flagScheduler;

    TraversalDisplay display;
    TraversalStepper stepper;

private:

    void startNote    (const NoteDispatch& dispatch, const NotePlan& plan, const DispatchContext& context)              noexcept [[clang::nonblocking]];
    void stopTraversal(TraversalPool::Instance& instance, NodeInfo::Id shownNodeId, int runId)                          noexcept [[clang::nonblocking]];
    void stepTraversal(TraversalPool::Instance& instance, int runId, const DispatchContext& context, double expiryTime) noexcept [[clang::nonblocking]];

    bool scheduleNoteSound(const NoteDispatch& dispatch, const NotePlan& plan, const DispatchContext& context) noexcept [[clang::nonblocking]];

    static constexpr int maxDispatchDepth = 32;

    int dispatchDepth = 0;

    NoteScheduler&     scheduler;
    BridgeWriter&      writer;
    ChordScheduler     chordScheduler;
    CrossRootScheduler crossRootScheduler;
};
