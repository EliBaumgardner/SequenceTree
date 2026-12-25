export module SequenceTree.Processor:NotePlan;

import "JuceKit/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :DispatchContext;
import :NoteScheduler;

/*
    NotePlan combines a node's musical values with the voice's settings and any changes requested
    by a script or modulator. It calculates the interval before the voice moves on, then uses the
    note's share of that interval to determine when the note ends. A change of tempo preserves the
    relative gap or overlap.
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
