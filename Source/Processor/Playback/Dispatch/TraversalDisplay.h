#pragma once

#include "Core/Model/GraphSnapshot.h"
#include "Core/Traversal/TraversalLogic.h"
#include "Processor/Channels/AudioUIBridge.h"
#include "NoteDispatch.h"
#include "NotePlan.h"

/*
    The sender of what a walk looks like on the canvas while it plays: which nodes are lit, which
    arrows the walk and its modulator are moving along and for how long, and the count shown on a
    node's children. Each step lights the node entered and dims the one left, preferring the
    alternative that stands in for a node when one is active; when a walk ends, everything it lit
    is dimmed and its trails are cleared.

    It decides nothing about the walk itself and only turns what TraversalDispatcher and
    TraversalStepper have worked out into commands for AudioUIBridge, on the audio thread.
*/

class TraversalDisplay
{
public:

    explicit TraversalDisplay(AudioUIBridge& bridge);

    void showStep         (const TraversalLogic::StepResult& step, const GraphSnapshot::NodeMap& nodes, int runId, int typeId)                                                     noexcept [[clang::nonblocking]];
    void showModulatorStep(const Walker& shownWalker, ModulatorWalk::Change change, const ModulatorWalk& mod, const GraphSnapshot::NodeMap& nodes, int runId, int typeId) noexcept [[clang::nonblocking]];
    void showNoteProgress (const NoteDispatch& dispatch, const NotePlan& plan, const GraphSnapshot::NodeMap& nodes)                                                          noexcept [[clang::nonblocking]];

    void hideModulator(const Walker& walker, int runId, int typeId)                    noexcept [[clang::nonblocking]];
    void clearWalk    (const TraversalLogic& traversal, int shownNodeId, int runId) noexcept [[clang::nonblocking]];

private:

    void showPrimaryArrow  (const NoteDispatch& dispatch, const GraphSnapshot::Node& arrowNode, const GraphSnapshot::Node* voicedAlternative,
                            const GraphSnapshot::Node* nextTarget, int danglingIndex);
    void showModulatorArrow(const NoteDispatch& dispatch, const GraphSnapshot::Node* modulatorNode, const GraphSnapshot::Node* nextModulatorTarget, int danglingIndex);

    AudioUIBridge& bridge;
};
