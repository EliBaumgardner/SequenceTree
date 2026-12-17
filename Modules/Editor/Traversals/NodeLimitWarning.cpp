module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;
import SequenceTree.Standard;

NodeLimitWarning::NodeLimitWarning(GraphState& graphState, juce::Component& target)
    : graphState(graphState),
      target    (target)
{
    graphState.nodeMap.addListener(this);

    triggerAsyncUpdate();
}

NodeLimitWarning::~NodeLimitWarning()
{
    graphState.nodeMap.removeListener(this);
}

void NodeLimitWarning::handleAsyncUpdate()
{
    const int playableNodeCount = countPlayableNodes();

    const juce::String nodeCountText    = juce::String(playableNodeCount);
    const juce::String playbackRowsText = juce::String(NodeRowSlab::playbackRowCapacity);
    const juce::String previewRowsText  = juce::String(NodeRowSlab::previewRowCapacity);

    const bool isOverPreviewLimit  = playableNodeCount > NodeRowSlab::previewRowCapacity;
    const bool isOverPlaybackLimit = playableNodeCount > NodeRowSlab::playbackRowCapacity;

    NodeLimit reachedLimit = NodeLimit::None;

    ArsNovaUI::Dialog dialog;

    if (isOverPreviewLimit) {
        reachedLimit = NodeLimit::Preview;

        dialog.message = "This patch has " + nodeCountText + " nodes, and note previews keep loop counts and limits for "
                       + previewRowsText + " nodes. Past that, a preview set to a count above 1 can take a different branch than playback takes on that visit.";
    }

    if (isOverPlaybackLimit) {
        reachedLimit = NodeLimit::Playback;

        dialog.message = "This patch has " + nodeCountText + " nodes, and playback keeps loop counts and limits for "
                       + playbackRowsText + " nodes across all its traversals. Past that, some counts can stop advancing, and the branches that wait on them will not play.";
    }

    const bool isNewLimit = reachedLimit > warnedLimit;

    warnedLimit = reachedLimit;

    if (! isNewLimit) {
        return;
    }

    dialog.title = "Too many nodes";

    dialog.addButton("OK", nullptr);
    dialog.show(target);
}

void NodeLimitWarning::valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree& child)
{
    if (parent == graphState.nodeMap) {
        triggerAsyncUpdate();
    }
}

void NodeLimitWarning::valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int childIndex)
{
    if (parent == graphState.nodeMap) {
        triggerAsyncUpdate();
    }
}

int NodeLimitWarning::countPlayableNodes() const
{
    int playableNodeCount = 0;

    for (const juce::ValueTree& node : graphState.nodeMap) {
        if (GraphState::kindOf(node) != NodeInfo::Kind::Encapsulator) {
            ++playableNodeCount;
        }
    }

    return playableNodeCount;
}
