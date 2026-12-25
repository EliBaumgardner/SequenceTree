export module SequenceTree.Processor:TraversalStepper;

import "JuceKit/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :DispatchContext;
import :ScriptReporter;
import :TraversalDisplay;

/*
    TraversalStepper advances a voice and determines which note, if any, it requests for the
    current step. A Luau rule can follow several arrows before playing a note. Only the final note
    request sounds. If the rule moves without requesting a note, the step is a rest.
*/

class TraversalStepper : public ScriptReporter
{
public:

    TraversalStepper(TraversalDisplay& display, BridgeWriter& writer);

    ScriptNote step(TraversalPool::Instance& instance, int stepRunId, const DispatchContext& context) noexcept [[clang::nonblocking]];

    AdvanceResult advance(int steps) noexcept [[clang::nonblocking]] override;

    double noteDuration(NodeInfo::Id nodeId) noexcept [[clang::nonblocking]] override;

    void playNote(const ScriptNote& note) noexcept [[clang::nonblocking]] override;

    ScriptReporter reports;

private:

    void noteTreeJump(const TraversalLogic::StepResult& step, const TraversalLogic& traversal, TraversalRuntime& runtime);

    struct MainRun
    {
        TraversalPool::Instance* instance = nullptr;

        const DispatchContext* context = nullptr;

        ScriptNote note;
    };

    TraversalDisplay& display;

    MainRun mainRun;
};
