export module SequenceTree.Processor:TraversalDispatcher;

import "JuceKit/JuceProcessor.h";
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
    TraversalDispatcher turns a voice's arrival at a node into scheduled notes, actions on other
    voices and the voice's next step. It schedules the next step separately from the note release
    so shortening a note leaves a gap without speeding up the phrase.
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
