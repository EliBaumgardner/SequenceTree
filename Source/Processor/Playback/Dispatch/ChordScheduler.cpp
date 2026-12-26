module SequenceTree.Processor;

ChordScheduler::ChordScheduler(NoteScheduler& s, BridgeWriter& writer)
    : scheduler(s),
      writer   (writer)
{
}

void ChordScheduler::scheduleChord(const NoteDispatch& dispatch, const DispatchContext& context, int parentCount, int transpose) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::NodeMap& nodes = context.nodes;

    const NoteScheduler::NoteTiming chordTiming { .runId = dispatch.runId, .duration = dispatch.soundingDuration, .sample = dispatch.sample,
                                                  .tempoMultiplier = dispatch.tempoMultiplier };

    auto scheduleChordMember = [&](std::optional<NodeInfo::Id> childId, int chainCount) noexcept [[clang::nonblocking]] {
        const GraphSnapshot::Node* const chordMember = claimChordMember(childId, chainCount, nodes);

        NoteScheduler::NoteVoicing chordVoicing;

        if (chordMember == nullptr) {
            return;
        }

        const GraphSnapshot::Node& chordNode = *chordMember;

        const int chordPlayCount = dispatch.traversal.childSelector.nodeState.increment(NodeStateSlot::Chord, chordNode.nodeID);

        if (! chordFrontier.push({ chordNode.nodeID, chordPlayCount })) {
            return;
        }

        NotePlan::applyBaseVoicing(chordVoicing, dispatch.traversal.traversal, context, transpose);

        scheduler.scheduleNote(chordNode, NoteScheduler::NoteRole::ChordVoice, NoteScheduler::NoteTrigger::Step, chordTiming, context, chordVoicing);

        writer.highlightNode(chordNode, BridgeCommands::HighlightKind::Show, dispatch.runId, dispatch.typeId);
    };

    chordVisits.clear();
    chordFrontier.clear();

    if (! markChordVisited(dispatch.node.nodeID) || ! chordFrontier.push({ dispatch.node.nodeID, parentCount })) {
        return;
    }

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

const GraphSnapshot::Node* ChordScheduler::claimChordMember(std::optional<NodeInfo::Id> childId, int chainCount, const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::Node* const childNode = nodes.find(childId);

    if (! childId.has_value() || ! markChordVisited(*childId) || childNode == nullptr) {
        return nullptr;
    }

    if (! NoteScheduler::isNodeAudible(childNode->nodeType) || childNode->nodeType == NodeInfo::Kind::Root) {
        return nullptr;
    }

    if (childNode->countLimit < NodeInfo::minimumCountLimit || chainCount % childNode->countLimit != 0) {
        return nullptr;
    }

    return childNode;
}

bool ChordScheduler::markChordVisited(NodeInfo::Id nodeId) noexcept [[clang::nonblocking]]
{
    if (chordVisits.find(nodeId).has_value()) {
        return false;
    }

    return chordVisits.claim(nodeId).has_value();
}
