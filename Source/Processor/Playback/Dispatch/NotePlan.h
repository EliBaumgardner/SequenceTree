#pragma once

#include "Core/Model/GraphSnapshot.h"
#include "Core/Script/ScriptRun.h"
#include "Core/Traversal/TraversalLogic.h"
#include "DispatchContext.h"
#include "NoteScheduler.h"

/*
    NotePlan calculates the pitch, velocity and timing of a note before TraversalDispatcher plays
    it. The selected node supplies the starting values. An alternative node, a script or a
    modulator can change the result.

    The time until the next step and the time the note sounds can differ.
    NotePlan::resolveDuration uses the arrow's timing so a short or overlapping note can leave the
    traversal's pace unchanged.
*/

class NotePlan
{
public:

    struct ArrowTiming;

    NotePlan(const GraphSnapshot::Node& node, const DispatchContext& context, TraversalLogic& traversalLogic, const ScriptNote& scriptNote) noexcept [[clang::nonblocking]];

    static ArrowTiming resolveDuration(const GraphSnapshot::Node& node, const GraphSnapshot::Node* nextTarget, int lastTargetId, const GraphSnapshot::NodeMap& nodes,
                                       int danglingIndex) noexcept [[clang::nonblocking]];

    static void applyBaseVoicing(NoteScheduler::NoteVoicing& voicing, const TraversalInfo::Settings& traversal, const DispatchContext& context, int transpose) noexcept [[clang::nonblocking]];

    struct ArrowTiming
    {
        double duration = NodeInfo::defaultNoteDurationMs;

        double durationRatio = ArrowInfo::defaultDurationRatio;
    };

    const GraphSnapshot::Node* modulatorNode            = nullptr;
    const GraphSnapshot::Node* nextTarget               = nullptr;
    const GraphSnapshot::Node* nextModulatorTarget      = nullptr;
    const GraphSnapshot::Node* alternativeNode          = nullptr;
    const GraphSnapshot::Node* alternativeModulatorNode = nullptr;

    double duration         = 0.0;
    double soundingDuration = 0.0;

    int transpose       = 0;
    int scriptTranspose = 0;

    int nodeCount = 1;

    int danglingIndex            = -1;
    int alternativeDanglingIndex = -1;
    int modulatorDanglingIndex   = -1;

    double tempoMultiplier = 1.0;

    NoteScheduler::NoteVoicing voicing;

private:

    void overrideVoicing (const GraphSnapshot::Node& node, const TraversalLogic& traversalLogic, const DispatchContext& context, const ScriptNote& scriptNote,
                          ScriptNote::Kind scriptKind);
    void scaleByModulator(TraversalLogic& traversalLogic, const GraphSnapshot::NodeMap& nodes);

    static double traversalTempoMultiplier(const TraversalLogic& traversalLogic, const DispatchContext& context);

    static void fillTimingToNext(const GraphSnapshot::Node& node, ArrowTiming& connectionTiming, const GraphSnapshot::Node* nextTarget) noexcept [[clang::nonblocking]];
};
