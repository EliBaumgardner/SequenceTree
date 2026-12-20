export module SequenceTree.Processor:TraversalStepper;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :DispatchContext;
import :ScriptReporter;
import :TraversalDisplay;

/*
    TraversalStepper decides which note TraversalDispatcher should play for the next step. Without
    a script main function, TraversalStepper::step advances the walk once.

    When a script defines main, TraversalStepper handles the script's requests to advance through
    nodes and choose a note. The script can advance several times before choosing a note or leave
    the step silent.
*/

class TraversalStepper : public ScriptReporter
{
public:

    TraversalStepper(TraversalDisplay& display, AudioUIBridge& bridge);

    ScriptNote step(TraversalPool::Instance& instance, int stepRunId, const DispatchContext& context) noexcept [[clang::nonblocking]];

    AdvanceResult advance(int steps) noexcept [[clang::nonblocking]] override;

    double noteDuration(NodeInfo::Id nodeId) noexcept [[clang::nonblocking]] override;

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
