#pragma once

#include "Core/Traversal/ScriptRun.h"
#include "Core/Traversal/TraversalPool.h"
#include "Processor/Playback/DispatchContext.h"
#include "ScriptReporter.h"
#include "TraversalDisplay.h"

/*
    The part of playback that moves a walk on by one note. When the walk's script has a main
    function, the script decides: it may step the walk any number of times, ask how long a node
    lasts and choose the note to play, and a main that chooses none leaves the next note silent.
    Without one, the walk takes one ordinary step. Each step shows on the canvas as it is taken,
    and a step that jumps to another tree takes on that tree's loop limit. What the script prints
    and the faults that stop it go to the rules window, and while the window follows playback each
    walk's start and end, and each step, chosen note and jump between them, goes there too.

    It is what a script calls back into while its main runs, so it remembers which walk is being
    stepped only for the length of that call, and tags what the script reports with that walk. The
    reporter it keeps beside it carries the same tag for the scripts the walk runs on its own, which
    report but never step or play; TraversalSession gives that reporter to each walk it starts.
    TraversalDispatcher owns it and plays the note it returns, on the audio thread.
*/

class TraversalStepper : public ScriptReporter
{
public:

    TraversalStepper(TraversalDisplay& display, AudioUIBridge& bridge);

    ScriptNote step(TraversalPool::Instance& instance, int stepRunId, const DispatchContext& context) noexcept [[clang::nonblocking]];

    int advance     (int steps)  noexcept [[clang::nonblocking]] override;
    int noteDuration(int nodeId) noexcept [[clang::nonblocking]] override;

    void playNote(const ScriptNote& note) noexcept [[clang::nonblocking]] override;

    ScriptReporter reports;

private:

    void applyTreeJump(const TraversalLogic::StepResult& step, TraversalLogic& traversal, TraversalRuntime& runtime, const DispatchContext& context);

    struct MainRun
    {
        TraversalPool::Instance* instance = nullptr;

        const DispatchContext* context = nullptr;

        ScriptNote note;
    };

    TraversalDisplay& display;

    MainRun mainRun;
};
