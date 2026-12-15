#include "RTGraphBuilder.h"

#include <algorithm>
#include <cstdlib>
#include <unordered_set>
#include <utility>

#include "AudioSnapshotPublisher.h"
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/Ornaments/OrnamentLibraries.h"

#include "Processor/Document/Schema/TypedProperties.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>

RTGraphBuilder::RTGraphBuilder(GraphState& graphState, OrnamentLibraries& ornamentLibraries, AudioSnapshotPublisher& snapshots)
    : graphState       (graphState),
      ornamentLibraries(ornamentLibraries),
      snapshots        (snapshots),
      converter        (graphState, ornamentLibraries)
{
    graphState.nodeMap         .addListener(this);
    graphState.traversals.map  .addListener(this);
    ornamentLibraries.libraries.addListener(this);
}

RTGraphBuilder::~RTGraphBuilder()
{
    graphState.nodeMap         .removeListener(this);
    graphState.traversals.map  .removeListener(this);
    ornamentLibraries.libraries.removeListener(this);
}

void RTGraphBuilder::rebuildAllGraphs()
{
    std::vector<int> rootlessGraphIds;

    for (const int graphId : builtGraphIds) {
        if (!graphState.getNode(graphId).isValid()) {
            rootlessGraphIds.push_back(graphId);
        }
    }

    for (const int graphId : rootlessGraphIds) {
        discardGraph(graphId);
    }

    for (int i = 0; i < graphState.nodeMap.getNumChildren(); ++i) {
        juce::ValueTree node = graphState.nodeMap.getChild(i);

        if (node.getType() == ValueTreeIdentifiers::RootNodeData) {
            makeRTGraph(node);
        }
    }

    publishQueuedGraphs();
}

void RTGraphBuilder::valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree& child)
{
    if (parent.getType() == ValueTreeIdentifiers::NodeMap) {
        const int addedId = child.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

        pending.addedNodeIds.insert(addedId);

        triggerAsyncUpdate();
        return;
    }

    rememberStructureChange(parent, child);
}

void RTGraphBuilder::valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int)
{
    if (parent.getType() == ValueTreeIdentifiers::NodeMap) {
        const NodeProperties removed(child);

        const int rootNodeId = removed.rootNodeId;

        if (rootNodeId != 0) {
            pending.rebuildRootIds.insert(rootNodeId);
            triggerAsyncUpdate();
        }

        return;
    }

    rememberStructureChange(parent, child);
}

void RTGraphBuilder::applyValueTreePropertyChange(juce::ValueTree &tree, const juce::Identifier &propertyIdentifier,
                                                  juce::ValueTree &graphOwner, juce::ValueTree  &reshapedNode)
{
    if (propertyIdentifier == ArsNovaUI::CanvasIdentifiers::XPosition
        || propertyIdentifier == ArsNovaUI::CanvasIdentifiers::YPosition
        || propertyIdentifier == ValueTreeIdentifiers::Radius) {
        reshapedNode = tree;
    }
    else if (propertyIdentifier == ValueTreeIdentifiers::MidiDuration) {
        graphOwner = tree.getParent().getParent();
        pending.durationRefreshNodeIds.push_back(graphOwner.getProperty(ArsNovaUI::CanvasIdentifiers::Id));
    }
    else if (propertyIdentifier == ValueTreeIdentifiers::MidiPitch
             || propertyIdentifier == ValueTreeIdentifiers::MidiVelocity) {
        graphOwner = tree.getParent().getParent();
    }
    else if (NodePropertyTable::isAudioProperty(propertyIdentifier)) {
        graphOwner = tree;
    }
    else if (tree.getType() == ValueTreeIdentifiers::TraversalData
             && (propertyIdentifier == ValueTreeIdentifiers::TempoMultiplier
                 || propertyIdentifier == ValueTreeIdentifiers::TraversalChannel
                 || propertyIdentifier == ValueTreeIdentifiers::TraversalTranspose
                 || propertyIdentifier == ValueTreeIdentifiers::TraversalVelocity)) {
        const TraversalProperties traversal(tree);

        const int changedTraversalId = traversal.traversalId;

        pending.traversalIds.insert(changedTraversalId);
    }
    else if (propertyIdentifier == ArsNovaUI::CanvasIdentifiers::ArrowTipX
             || propertyIdentifier == ArsNovaUI::CanvasIdentifiers::ArrowTipY) {
        reshapedNode = tree.getParent().getParent();
    }
    else if (propertyIdentifier == ValueTreeIdentifiers::ArrowDuration || propertyIdentifier == ValueTreeIdentifiers::ArrowDurationRatio) {
        pending.durationRefreshNodeIds.push_back(tree.getParent().getParent().getProperty(ArsNovaUI::CanvasIdentifiers::Id));
    }
    else if (propertyIdentifier == ValueTreeIdentifiers::ArrowType
             || propertyIdentifier == ValueTreeIdentifiers::ArrowSync
             || propertyIdentifier == ValueTreeIdentifiers::ArrowXBinding
             || propertyIdentifier == ValueTreeIdentifiers::ArrowYBinding
             || propertyIdentifier == ValueTreeIdentifiers::ArrowXMillisecondsPerSpace
             || propertyIdentifier == ValueTreeIdentifiers::ArrowYMillisecondsPerSpace
             || propertyIdentifier == ValueTreeIdentifiers::ArrowXSemitonesPerSpace
             || propertyIdentifier == ValueTreeIdentifiers::ArrowYSemitonesPerSpace) {
        graphOwner = tree.getParent().getParent();
    }
}

void RTGraphBuilder::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& propertyIdentifier)
{
    juce::ValueTree graphOwner;
    juce::ValueTree reshapedNode;
    juce::ValueTree ornamentFigure = tree;

    if (tree.getRoot() == ornamentLibraries.libraries) {
        while (ornamentFigure.isValid() && ornamentFigure.getType() != ValueTreeIdentifiers::OrnamentFigure) {
            ornamentFigure = ornamentFigure.getParent();
        }

        if (ornamentFigure.getParent().getType() == ValueTreeIdentifiers::OrnamentData) {
            pending.ornamentsChanged = true;

            triggerAsyncUpdate();
        }

        return;
    }

    applyValueTreePropertyChange(tree, propertyIdentifier, graphOwner, reshapedNode);

    rememberOwners(graphOwner, reshapedNode);
}

void RTGraphBuilder::updateDurationMaps(std::span<const int> nodeIds)
{
    if (nodeIds.empty()) {
        return;
    }

    auto edit = snapshots.beginEdit();

    if (edit->globalNodes == nullptr) {
        return;
    }

    edit->globalNodes = std::make_shared<GraphSnapshot::NodeMap>(*edit->globalNodes);

    collectDurationRefreshTargets(nodeIds);

    const bool refreshedAny = refreshDurations(*edit->globalNodes);

    if (!refreshedAny) {
        return;
    }

    snapshots.publish(std::move(edit));
}

void RTGraphBuilder::handleAsyncUpdate()
{
    PendingChanges changes;
    std::swap(changes, pending);

    for (int nodeId : changes.addedNodeIds) {
        if (! graphState.getNode(nodeId).isValid()) {
            continue;
        }

        changes.rebuildNodeIds.insert(nodeId);

        auto parentsIt = graphState.parentIdsOf.find(nodeId);

        if (parentsIt != graphState.parentIdsOf.end()) {
            changes.rebuildNodeIds.insert(parentsIt->second.begin(), parentsIt->second.end());
        }
    }

    for (int nodeId : changes.rebuildNodeIds) {
        const NodeProperties node(graphState.getNode(nodeId));

        const int rootNodeId = node.rootNodeId;

        if (rootNodeId != 0) {
            changes.rebuildRootIds.insert(rootNodeId);
        }
    }

    for (int rootNodeId : changes.rebuildRootIds) {
        const juce::ValueTree rootNodeTree = graphState.getNode(rootNodeId);

        if (rootNodeTree.isValid()) {
            makeRTGraph(rootNodeTree);
        }
        else {
            discardGraph(rootNodeId);
        }
    }

    for (int traversalId : changes.traversalIds) {
        makeRTGraph(graphState.traversals.map.getChildWithProperty(ValueTreeIdentifiers::TraversalId, traversalId));
    }

    updateDurationMaps(changes.durationRefreshNodeIds);

    if (changes.ornamentsChanged) {
        rebuildAllGraphs();
    }

    publishQueuedGraphs();
}

void RTGraphBuilder::makeRTGraph(const juce::ValueTree& nodeValueTree)
{
    if (!nodeValueTree.isValid()) {
        return;
    }

    if (nodeValueTree.getType() == ValueTreeIdentifiers::TraversalData) {
        const TraversalProperties traversal(nodeValueTree);

        rebuildGraphsForTraversal(traversal.traversalId);

        return;
    }

    if (nodeValueTree.getType() == ArsNovaUI::CanvasIdentifiers::DanglingArrow) {
        makeRTGraph(nodeValueTree.getParent().getParent());
        return;
    }

    const NodeProperties properties(nodeValueTree);

    int rootNodeId = properties.rootNodeId;

    if (rootNodeId == 0) {
        return;
    }

    juce::ValueTree rootNodeValueTree = graphState.getNode(rootNodeId);

    if (!rootNodeValueTree.isValid()) {
        discardGraph(rootNodeId);
        return;
    }

    GraphSnapshot::NodeMap graphNodes = converter.convert(rootNodeValueTree);

    const auto foreignNode = [rootNodeId](const auto& node) { return node->graphID != rootNodeId; };

    if (std::ranges::any_of(graphNodes.sortedById, foreignNode)) {
        sharedGraphIds.insert(rootNodeId);
    }
    else {
        sharedGraphIds.erase(rootNodeId);
    }

    builtGraphIds.insert(rootNodeId);

    queueGraph(rootNodeId, std::move(graphNodes));
}

void RTGraphBuilder::discardGraph(int graphId)
{
    builtGraphIds.erase(graphId);
    sharedGraphIds.erase(graphId);

    queueGraph(graphId, GraphSnapshot::NodeMap{});
}

void RTGraphBuilder::queueGraph(int graphId, GraphSnapshot::NodeMap graphNodes)
{
    std::erase_if(queuedGraphs, [graphId](const GraphUpdate& queued) { return queued.graphId == graphId; });

    queuedGraphs.push_back({ graphId, std::move(graphNodes) });
}

void RTGraphBuilder::rebuildGraphsForTraversal(int traversalId)
{
    juce::ValueTree nodeMap = graphState.nodeMap;

    std::unordered_set<int> rootsToRebuild;

    for (int i = 0; i < nodeMap.getNumChildren(); ++i) {
        juce::ValueTree node = nodeMap.getChild(i);

        if (node.getType() == ValueTreeIdentifiers::RootNodeData) {
            juce::ValueTree traversalChildrenIds = node.getChildWithName(ValueTreeIdentifiers::TraversalChildrenIds);

            if (traversalChildrenIds.getChildWithProperty(ValueTreeIdentifiers::TraversalId, traversalId).isValid()) {
                const NodeProperties root(node);

                const int rootId = root.rootNodeId;

                rootsToRebuild.insert(rootId);
            }
        }
        else if (node.getType() == ValueTreeIdentifiers::TraversalFlagData) {
            const NodeProperties flag(node);

            const int flagValue = flag.traversalFlagValue;
            const int rootId    = flag.rootNodeId;

            if (std::abs(flagValue) == traversalId) {
                rootsToRebuild.insert(rootId);
            }
        }
    }

    for (int rootId : rootsToRebuild) {
        makeRTGraph(graphState.getNode(rootId));
    }
}

void RTGraphBuilder::publishQueuedGraphs()
{
    if (queuedGraphs.empty()) {
        return;
    }

    const auto sharedRoots = sharedGraphIds;

    for (const int rootId : sharedRoots) {
        const auto queued = [rootId](const GraphUpdate& update) { return update.graphId == rootId; };

        if (std::ranges::none_of(queuedGraphs, queued)) {
            makeRTGraph(graphState.getNode(rootId));
        }
    }

    std::vector<GraphUpdate> updates;

    updates.swap(queuedGraphs);

    snapshots.publishGraphs(std::move(updates));
}

void RTGraphBuilder::collectDurationRefreshTargets(std::span<const int> nodeIds)
{
    durationRefreshScratch.clear();

    for (int nodeId : nodeIds) {
        const juce::ValueTree childIds = graphState.getNode(nodeId).getChildWithName(ArsNovaUI::CanvasIdentifiers::NodeChildrenIds);

        const auto parents = graphState.parentIdsOf.find(nodeId);

        if (std::ranges::find(durationRefreshScratch, nodeId) == durationRefreshScratch.end()) {
            durationRefreshScratch.push_back(nodeId);
        }

        for (const juce::ValueTree& childIdTree : childIds) {
            const int childId = childIdTree.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

            const juce::ValueTree childTree = graphState.getNode(childId);

            const bool isAlternativeChild = childTree.isValid() && NodeInfo::kindTraits[static_cast<int>(GraphState::kindOf(childTree))].isAlternative;

            if (isAlternativeChild && std::ranges::find(durationRefreshScratch, childId) == durationRefreshScratch.end()) {
                durationRefreshScratch.push_back(childId);
            }
        }

        if (parents == graphState.parentIdsOf.end()) {
            continue;
        }

        for (const int parentId : parents->second) {
            if (std::ranges::find(durationRefreshScratch, parentId) == durationRefreshScratch.end()) {
                durationRefreshScratch.push_back(parentId);
            }
        }
    }
}

void RTGraphBuilder::rememberStructureChange(const juce::ValueTree& parent, const juce::ValueTree& child)
{
    juce::ValueTree graphOwner;
    juce::ValueTree reshapedNode;

    if (parent.getRoot() == ornamentLibraries.libraries) {
        if (child.getType() != ValueTreeIdentifiers::PublishedOrnament) {
            pending.ornamentsChanged = true;

            triggerAsyncUpdate();
        }

        return;
    }

    if (parent.getType() == ArsNovaUI::CanvasIdentifiers::NodeChildrenIds) {
        graphOwner = parent.getParent();
    }
    else if (parent.getType() == ValueTreeIdentifiers::TraversalChildrenIds
          || parent.getType() == ValueTreeIdentifiers::DisabledTraversalIds) {
        graphOwner = parent;
    }
    else if (child.getType() == ArsNovaUI::CanvasIdentifiers::DanglingArrows) {
        reshapedNode = parent;
    }
    else if (child.getType() == ArsNovaUI::CanvasIdentifiers::DanglingArrow) {
        reshapedNode = parent.getParent();
    }

    rememberOwners(graphOwner, reshapedNode);
}

void RTGraphBuilder::rememberOwners(juce::ValueTree graphOwner, const juce::ValueTree& reshapedNode)
{
    while (graphOwner.isValid()) {
        const NodeProperties owner(graphOwner);

        if (! owner.rootNodeId.isUsingDefault()) {
            break;
        }

        graphOwner = graphOwner.getParent();
    }

    if (graphOwner.isValid()) {
        const int ownerId = graphOwner.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

        pending.rebuildNodeIds.insert(ownerId);
    }

    if (reshapedNode.isValid()) {
        pending.durationRefreshNodeIds.push_back(reshapedNode.getProperty(ArsNovaUI::CanvasIdentifiers::Id));
    }

    triggerAsyncUpdate();
}

bool RTGraphBuilder::refreshDurations(GraphSnapshot::NodeMap& globalNodes)
{
    auto& sortedNodes = globalNodes.sortedById;

    bool refreshedAny = false;

    for (int targetId : durationRefreshScratch) {
        const juce::ValueTree targetTree = graphState.getNode(targetId);

        const auto globalNode = std::ranges::lower_bound(sortedNodes, targetId, {}, GraphSnapshot::NodeMap::idOf);

        if (! targetTree.isValid()) {
            continue;
        }

        if (globalNode == sortedNodes.end() || (*globalNode)->nodeID != targetId) {
            continue;
        }

        auto refreshedNode = std::make_shared<GraphSnapshot::Node>(**globalNode);

        converter.fillDurationMap(targetTree, *refreshedNode);

        *globalNode  = std::move(refreshedNode);
        refreshedAny = true;
    }

    return refreshedAny;
}
