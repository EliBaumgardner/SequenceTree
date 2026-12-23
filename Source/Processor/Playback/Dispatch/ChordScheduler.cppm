export module SequenceTree.Processor:ChordScheduler;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :BridgeWriter;
import :DispatchContext;
import :NodeRowMap;
import :NoteDispatch;
import :NoteScheduler;

/*
    ChordScheduler plays notes connected by arrows of zero duration at the same time as the note
    that started the chord. TraversalDispatcher calls ChordScheduler::scheduleChord to follow
    those connections through successive levels of the graph.

    NodeRowMap records the starting node and the nodes already reached, so that neither a second
    path to a note nor an arrow back to the start can sound a note twice in one chord.

    TraversalDispatcher owns the ChordScheduler, which runs on the audio thread.
*/

class ChordScheduler
{
public:

    ChordScheduler(NoteScheduler& scheduler, BridgeWriter& writer);

    void scheduleChord(const NoteDispatch& dispatch, const DispatchContext& context, int parentCount, int transpose) noexcept [[clang::nonblocking]];

private:

    [[nodiscard]] const GraphSnapshot::Node* claimChordMember(std::optional<NodeInfo::Id> childId, int chainCount, const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]];

    [[nodiscard]] bool markChordVisited(NodeInfo::Id nodeId) noexcept [[clang::nonblocking]];

    NoteScheduler& scheduler;
    BridgeWriter&  writer;

    NodeRowMap chordVisits;

    static constexpr int chordFrontierCapacity = NodeRowMap::maxRows + 1;

    BoundedList<std::pair<NodeInfo::Id, int>> chordFrontier { chordFrontierCapacity };
};
