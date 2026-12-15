#pragma once

#include "Core/Traversal/TraversalPool.h"
#include "Processor/Channels/AudioUIBridge.h"
#include "DispatchContext.h"
#include "NoteScheduler.h"
#include "ChordScheduler.h"
#include "CrossRootScheduler.h"
#include "FlagScheduler.h"
#include "NoteDispatch.h"
#include "NotePlan.h"
#include "TraversalDisplay.h"
#include "TraversalStepper.h"

/*
    The part of playback that carries out what a traversal decides. The traversal only works out
    which node comes next; this plays it - its note, its chord, its cross root tree connections and
    its flags - and shows it on the canvas. When a note ends it repeats the node, moves the walk on,
    or removes a traversal a flag marked.

    Every walk's notes start here, including those of walks that flags and cross root tree
    connections start, so a chain of notes setting each other off is cut short at a fixed depth
    rather than running away. The parts that sound chords, follow cross root tree connections, fire
    flags, step the walk and draw on the canvas are its own, and it hands each note to them in turn.

    Each EventManager owns one, on the audio thread. TraversalSession hands its stepper's reporter to
    the walks it starts, so what their own scripts print reaches the rules window.
*/

class TraversalDispatcher
{
public:

    TraversalDispatcher(NoteScheduler& scheduler, AudioUIBridge& bridge);

    void pushNote         (const GraphSnapshot::Node& node, int runId, const DispatchContext& context, double sample, bool isPrimaryRepeat = false) noexcept [[clang::nonblocking]];
    void handleExpiredNote(const NoteScheduler::ActiveNote& expiredNote, double expiryTime, const DispatchContext& context)                         noexcept [[clang::nonblocking]];

    [[nodiscard]] TraversalPool::Instance* prepareTraversal(int runId, int rootId, int startNodeId, const TraversalInfo::Settings& traversal, const DispatchContext& context) noexcept [[clang::nonblocking]];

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
