export module SequenceTree.Processor:ChordScheduler;

import "JuceKit/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :BridgeWriter;
import :DispatchContext;
import :NodeRowMap;
import :NoteDispatch;
import :NoteScheduler;

/*
    ChordScheduler plays notes together when their connecting arrows have zero delay. It remembers
    which nodes it has already scheduled for the chord so a second path to the same node cannot
    sound the note twice.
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
