export module SequenceTree.Processor:NotePlan;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :DispatchContext;
import :NoteScheduler;

/*
    NotePlan calculates the pitch, velocity and timing of a note before TraversalDispatcher plays
    it. The selected node supplies the starting values. An alternative node, a script or a
    modulator can change the result. TraversalDispatcher moves the modulator on first and passes
    the outcome in, so building a NotePlan changes no part of the walk.

    The time until the next step and the time the note sounds can differ.
    NotePlan::resolveDuration uses the arrow's timing so a short or overlapping note can leave the
    traversal's pace unchanged.

    A NotePlan is built on the audio thread for one note and is not kept.
*/

class NotePlan
{
public:

    struct ArrowTiming;

    NotePlan(const GraphSnapshot::Node& node, const DispatchContext& context, TraversalPool::Instance& instance,
             const TraversalLogic::ModulatorStep& modulatorStep) noexcept [[clang::nonblocking]];

    static ArrowTiming resolveDuration(const GraphSnapshot::Node& node, const GraphSnapshot::Node* nextTarget, std::optional<NodeInfo::Id> lastTargetId,
                                       const GraphSnapshot::NodeMap& nodes, std::optional<std::size_t> danglingIndex) noexcept [[clang::nonblocking]];

    static void applyBaseVoicing(NoteScheduler::NoteVoicing& voicing, const TraversalInfo::Settings& traversal, const DispatchContext& context, int transpose) noexcept [[clang::nonblocking]];

    struct ArrowTiming
    {
        double duration = NodeInfo::defaultNoteDurationMs;

        double durationRatio = ArrowInfo::defaultDurationRatio;
    };

    const GraphSnapshot::Node* nextTarget      = nullptr;
    const GraphSnapshot::Node* alternativeNode = nullptr;

    TraversalLogic::ModulatorStep modulator;

    double duration         = 0.0;
    double soundingDuration = 0.0;

    int transpose       = 0;
    int scriptTranspose = 0;

    int nodeCount   = 1;
    int wallClockMs = 0;

    std::optional<std::size_t> danglingIndex {};
    std::optional<std::size_t> alternativeDanglingIndex {};

    double tempoMultiplier = 1.0;

    NoteScheduler::NoteVoicing voicing;

private:

    void overrideVoicing (const GraphSnapshot::Node& node, const ScriptNote& scriptNote);
    void resolveTiming   (const GraphSnapshot::Node& node, const GraphSnapshot::NodeMap& nodes, const TraversalLogic& traversalLogic, const ScriptNote& scriptNote);
    void scaleByModulator(const TraversalLogic& traversalLogic, const GraphSnapshot::NodeMap& nodes);

    static double traversalTempoMultiplier(const TraversalLogic& traversalLogic, const DispatchContext& context);

    static std::optional<ArrowTiming> timingToNext(const GraphSnapshot::Node& node, const GraphSnapshot::Node* nextTarget) noexcept [[clang::nonblocking]];
};
