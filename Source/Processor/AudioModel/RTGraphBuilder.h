#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include "Core/Model/GraphSnapshot.h"

#include <memory>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <vector>

/*
    The converter from the saved graph to the copy the audio thread plays, run after every edit so
    playback follows the graph. It works one tree at a time - a root and every node reachable from
    it - turning each node into its playback form, with arrow durations worked out from arrow
    lengths. It listens to the graph, the traversals and the ornaments, notes which trees each
    change touches, and rebuilds them together, publishing them in one snapshot.

    The processor owns it, so edits reach playback with no editor open. It reads the document and
    never writes it.
*/

class AudioSnapshotPublisher;
class GraphState;
class OrnamentLibraries;

struct GraphUpdate;

using NodeBuildMap = std::unordered_map<int, GraphSnapshot::Node>;

class RTGraphBuilder : public juce::ValueTree::Listener,
                       public juce::AsyncUpdater
{
public:

    RTGraphBuilder(GraphState& graphState, OrnamentLibraries& ornamentLibraries, AudioSnapshotPublisher& snapshots);
    ~RTGraphBuilder() override;

    void rebuildAllGraphs();

    void valueTreeChildAdded     (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved   (juce::ValueTree& parent, juce::ValueTree& child, int childIndex) override;

    void applyValueTreePropertyChange(juce::ValueTree &tree, const juce::Identifier &propertyIdentifier,
                                      juce::ValueTree &graphOwner, juce::ValueTree &reshapedNode);

    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& propertyIdentifier) override;

    void updateDurationMaps(std::span<const int> nodeIds);
    void handleAsyncUpdate () override;

private:

    void makeRTGraph (const juce::ValueTree& nodeValueTree);
    void discardGraph(int graphId);
    void queueGraph  (int graphId, GraphSnapshot::NodeMap graphNodes);

    void rebuildGraphsForTraversal(int traversalId);
    void publishQueuedGraphs ();

    void createRTNodes          (juce::ValueTree rootNodeValueTree, NodeBuildMap& builtNodes, std::unordered_map<int, juce::ValueTree>& tempNodeMap);
    void linkRTNodeParents      (NodeBuildMap& builtNodes, const std::unordered_map<int, juce::ValueTree>& tempNodeMap);
    void createRTNodeConnections(NodeBuildMap& builtNodes, std::unordered_map<int, juce::ValueTree>& tempNodeMap);

    void collectDurationRefreshTargets(std::span<const int> nodeIds);

    void fillDurationMap  (const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode);
    void fillEncapsulation(const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode);
    void fillTraversalFlag(const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode);

    void rememberStructureChange(const juce::ValueTree& parent, const juce::ValueTree& child);
    void rememberOwners         (juce::ValueTree graphOwner, const juce::ValueTree& reshapedNode);

    GraphSnapshot::Node makeRTNode(const juce::ValueTree& nodeValueTree, int nodeId);

    static void                                     collectDisabledTraversals(const juce::ValueTree& owner, std::vector<TraversalInfo::Key>& disabledKeys);
    static void                                     classifyRootConnection   (const juce::ValueTree& parentValueTree, const juce::ValueTree& childIdTree,
                                                                              const juce::ValueTree& childValueTree, GraphSnapshot::Connection& connection);
    [[nodiscard]] static GraphSnapshot::Connection& connectionFor            (GraphSnapshot::Node& node, int childId);
    static GraphSnapshot::NodeMap                   freezeNodes              (NodeBuildMap& source);

    struct PendingChanges
    {
        std::unordered_set<int> addedNodeIds;
        std::unordered_set<int> rebuildNodeIds;
        std::unordered_set<int> rebuildRootIds;
        std::unordered_set<int> traversalIds;
        std::vector<int>        durationRefreshNodeIds;
        bool                    ornamentsChanged = false;
    };

    GraphState&             graphState;
    OrnamentLibraries&      ornamentLibraries;
    AudioSnapshotPublisher& snapshots;

    std::unordered_set<int> builtGraphIds;

    std::vector<GraphUpdate> queuedGraphs;
    std::vector<int>         durationRefreshScratch;

    PendingChanges pending;
};
