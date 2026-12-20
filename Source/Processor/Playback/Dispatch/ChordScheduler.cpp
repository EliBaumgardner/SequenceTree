module SequenceTree.Processor;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

ChordScheduler::ChordScheduler(NoteScheduler& s, AudioUIBridge& b)
    : scheduler(s),
      bridge   (b)
{
}

void ChordScheduler::scheduleChord(const NoteDispatch& dispatch, const DispatchContext& context, int parentCount, int transpose) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::NodeMap& nodes = context.nodes;

    const NoteScheduler::NoteTiming chordTiming { .runId = dispatch.runId, .duration = dispatch.soundingDuration, .sample = dispatch.sample,
                                                  .tempoMultiplier = dispatch.tempoMultiplier };

    auto scheduleChordMember = [&](std::optional<NodeInfo::Id> childId, int chainCount) noexcept [[clang::nonblocking]] {
        NoteScheduler::NoteVoicing chordVoicing;

        if (! childId.has_value() || !markChordVisited(*childId)) {
            return;
        }

        const GraphSnapshot::Node* childNode = nodes.find(childId);

        if (childNode == nullptr) {
            return;
        }

        const GraphSnapshot::Node& chordNode = *childNode;

        if (!(NoteScheduler::isNodeAudible(chordNode.nodeType)
        && chordNode.nodeType != NodeInfo::Kind::Root)) {
            return;
        }

        if (chordNode.countLimit <= 0 || chainCount % chordNode.countLimit != 0) {
            return;
        }

        NotePlan::applyBaseVoicing(chordVoicing, dispatch.traversal.traversal, context, transpose);

        scheduler.scheduleNote(chordNode, NoteScheduler::NoteRole::ChordVoice, NoteScheduler::NoteTrigger::Step, chordTiming, context, chordVoicing);

        bridge.highlightNode(chordNode, BridgeCommands::HighlightKind::Show, dispatch.runId, dispatch.typeId);

        int chordPlayCount = dispatch.traversal.childSelector.nodeState.increment(NodeStateSlot::Chord, chordNode.nodeID);

        chordFrontier.push({ chordNode.nodeID, chordPlayCount });
    };

    chordVisits.clear();
    chordFrontier.clear();

    chordFrontier.push({ dispatch.node.nodeID, parentCount });

    while (!chordFrontier.empty())
    {
        const auto [chainNodeId, chainCount] = chordFrontier.back();

        const GraphSnapshot::Node* chainEntry = nodes.find(chainNodeId);

        chordFrontier.pop_back();

        if (chainEntry == nullptr) {
            continue;
        }

        const GraphSnapshot::Node& chainNode = *chainEntry;

        for (const GraphSnapshot::Connection& connection : chainNode.connections)
        {
            if (connection.duration == 0) {
                scheduleChordMember(connection.childId, chainCount);
            }
        }

        if (NodeInfo::kindTraits[chainNode.nodeType].isAlternative && chainNode.alternativeArrowDuration == 0) {
            scheduleChordMember(chainNode.parentId, chainCount);
        }
    }
}

bool ChordScheduler::markChordVisited(NodeInfo::Id nodeId) noexcept [[clang::nonblocking]]
{
    if (chordVisits.find(nodeId).has_value()) {
        return false;
    }

    return chordVisits.claim(nodeId).has_value();
}
