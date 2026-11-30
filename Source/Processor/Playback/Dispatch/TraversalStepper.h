#pragma once

#include "Core/Traversal/ScriptRun.h"
#include "Core/Traversal/TraversalPool.h"
#include "Processor/Playback/DispatchContext.h"
#include "TraversalDisplay.h"

/*
    The part of playback that moves a walk on by one note. When the walk's script has a main
    function, the script decides: it may step the walk any number of times, ask how long a node
    lasts and choose the note to play, and a main that chooses none leaves the next note silent.
    Without one, the walk takes one ordinary step. Each step shows on the canvas as it is taken,
    and a step that jumps to another tree takes on that tree's loop limit.

    It is what a script calls back into while its main runs, so it remembers which walk is being
    stepped only for the length of that call. TraversalDispatcher owns it and plays the note it
    returns, on the audio thread.
*/

class TraversalStepper : public ScriptHost
{
public:

    explicit TraversalStepper(TraversalDisplay& display);

    ScriptNote step(TraversalPool::Instance& instance, int runId, const DispatchContext& context) noexcept [[clang::nonblocking]];

    int  advance     (int steps)              noexcept [[clang::nonblocking]] override;
    int  noteDuration(int nodeId)             noexcept [[clang::nonblocking]] override;
    void playNote    (const ScriptNote& note) noexcept [[clang::nonblocking]] override;

private:

    void applyTreeJump(const TraversalLogic::StepResult& step, TraversalLogic& traversal, TraversalRuntime& runtime, const DispatchContext& context);

    struct MainRun
    {
        TraversalPool::Instance* instance = nullptr;

        const DispatchContext* context = nullptr;

        int runId = -1;

        ScriptNote note;
    };

    TraversalDisplay& display;

    MainRun mainRun;
};
