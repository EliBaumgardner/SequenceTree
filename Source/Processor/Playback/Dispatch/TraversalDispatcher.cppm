export module SequenceTree.Processor:TraversalDispatcher;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :AudioUIBridge;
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

    When the note's step ends, EventManager calls TraversalDispatcher::handleExpiredNote to repeat
    the node, advance the traversal or remove a traversal marked for removal.
*/

class TraversalDispatcher
{
public:

    TraversalDispatcher(NoteScheduler& scheduler, AudioUIBridge& bridge);

    void pushNote         (const GraphSnapshot::Node& node, int runId, const DispatchContext& context, double sample, bool isPrimaryRepeat = false) noexcept [[clang::nonblocking]];
    void handleExpiredNote(const NoteScheduler::ActiveNote& expiredNote, double expiryTime, const DispatchContext& context)                         noexcept [[clang::nonblocking]];

    [[nodiscard]] TraversalPool::Instance* prepareTraversal(int runId, NodeInfo::Id rootId, NodeInfo::Id startNodeId, const TraversalInfo::Settings& traversal,
                                                            const DispatchContext& context) noexcept [[clang::nonblocking]];

    FlagScheduler flagScheduler;

    TraversalDisplay display;
    TraversalStepper stepper;

private:

    void stepTraversal(TraversalPool::Instance& instance, int runId, const DispatchContext& context, double expiryTime);

    bool scheduleNoteSound(const NoteDispatch& dispatch, const NotePlan& plan, const NoteScheduler::NoteTiming& stepTiming, const DispatchContext& context) noexcept [[clang::nonblocking]];

    static constexpr int maxDispatchDepth = 32;
    int dispatchDepth = 0;

    NoteScheduler&     scheduler;
    AudioUIBridge&     bridge;
    ChordScheduler     chordScheduler;
    CrossRootScheduler crossRootScheduler;
};
