export module SequenceTree.Processor:ChordScheduler;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :AudioUIBridge;
import :DispatchContext;
import :NodeRowMap;
import :NoteDispatch;
import :NoteScheduler;

/*
    ChordScheduler plays notes connected by arrows of zero duration at the same time as the note
    that started the chord. TraversalDispatcher calls ChordScheduler::scheduleChord to follow
    those connections through successive levels of the graph.

    NodeRowMap records the nodes already reached so that two paths to the same note cannot sound
    it twice in one chord.
*/

class ChordScheduler
{
public:

    ChordScheduler(NoteScheduler& scheduler, AudioUIBridge& bridge);

    void scheduleChord(const NoteDispatch& dispatch, const DispatchContext& context, int parentCount, int transpose) noexcept [[clang::nonblocking]];

private:

    [[nodiscard]] bool markChordVisited(NodeInfo::Id nodeId) noexcept [[clang::nonblocking]];

    NoteScheduler& scheduler;
    AudioUIBridge& bridge;

    NodeRowMap chordVisits;

    static constexpr int chordFrontierCapacity = NodeRowMap::maxRows + 1;

    BoundedList<std::pair<NodeInfo::Id, int>> chordFrontier { chordFrontierCapacity };
};
