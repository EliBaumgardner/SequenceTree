export module SequenceTree.Processor:TraversalDisplay;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :BridgeWriter;
import :NoteDispatch;
import :NotePlan;

/*
    TraversalDisplay translates traversal steps into commands for the editor. As playback moves
    between nodes, TraversalDisplay::showStep updates which nodes should be highlighted. Arrow
    commands describe the progress of the note and its modulator.

    AudioCommandDrainer reads those commands on the message thread and applies them to NodeCanvas.
*/

class TraversalDisplay
{
public:

    explicit TraversalDisplay(BridgeWriter& writer);

    void showStep         (const TraversalLogic::StepResult& step, const GraphSnapshot::NodeMap& nodes, int runId, int typeId)                                                     noexcept [[clang::nonblocking]];
    void showModulatorStep(const Walker& shownWalker, ModulatorWalk::Change change, const ModulatorWalk& mod, const GraphSnapshot::NodeMap& nodes, int runId, int typeId) noexcept [[clang::nonblocking]];
    void showNoteProgress (const NoteDispatch& dispatch, const NotePlan& plan, const GraphSnapshot::NodeMap& nodes)                                                          noexcept [[clang::nonblocking]];

    void hideModulator(const Walker& walker, int runId, int typeId)                            noexcept [[clang::nonblocking]];
    void clearWalk    (const TraversalLogic& traversal, NodeInfo::Id shownNodeId, int runId) noexcept [[clang::nonblocking]];

private:

    void showCounts       (NodeInfo::Id sourceId, int sourceCount, const GraphSnapshot::NodeMap& nodes)            noexcept [[clang::nonblocking]];
    void showModulatorNode(const ModulatorWalk& mod, const GraphSnapshot::NodeMap& nodes, int runId, int typeId) noexcept [[clang::nonblocking]];

    void showPrimaryArrow  (const NoteDispatch& dispatch, const GraphSnapshot::Node& arrowNode, const GraphSnapshot::Node* voicedAlternative,
                            const GraphSnapshot::Node* nextTarget, std::optional<std::size_t> danglingIndex) noexcept [[clang::nonblocking]];
    void showModulatorArrow(const NoteDispatch& dispatch, const GraphSnapshot::Node* modulatorNode, const GraphSnapshot::Node* nextModulatorTarget,
                            std::optional<std::size_t> danglingIndex);

    BridgeWriter& writer;
};
