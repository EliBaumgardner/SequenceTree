#pragma once

#include "Core/Model/GraphSnapshot.h"
#include "Core/Script/ScriptRun.h"
#include "Core/Traversal/TraversalLogic.h"
#include "DispatchContext.h"
#include "NoteScheduler.h"

/*
    The worked-out shape of one note before it is played: how long it lasts, how far it is
    transposed, the pitch and velocity it sounds at, and which nodes its arrows lead to next. It
    starts from the node's own note and arrows, lets an active alternative take over the voicing,
    lets a script's played note override pitch, velocity and length, and lets the modulator under
    the walk stretch the length and shift the pitch.

    The duration a node plays for and the channel, transpose and velocity a traversal gives a note
    are worked out here too, because chords, cross root tree connections and scripts that ask how
    long a node lasts need the same answer the walk itself plays. The arrow that gives the duration
    also gives the share of it the note sounds for, so the note can end before the walk moves on,
    or ring past it, while the walk keeps the full duration.

    TraversalDispatcher makes one for each note it plays, on the audio thread. Making one may let
    the walk decide its next modulator step, so it is made once per note and never to look ahead.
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
