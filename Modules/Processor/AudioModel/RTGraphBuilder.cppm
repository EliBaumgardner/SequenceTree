module;

#include <cstddef>
#include <span>
#include <unordered_set>
#include <vector>

export module SequenceTree.Processor:RTGraphBuilder;

import SequenceTree.Core;
import SequenceTree.Libraries;

import :RTGraphConverter;

/*
    RTGraphBuilder listens for edits to GraphState, traversal settings and ornament libraries on
    the message thread. RTGraphBuilder::handleAsyncUpdate collects the affected trees so
    RTGraphConverter can rebuild the playback data for those trees together.

    AudioSnapshotPublisher publishes the changes for the audio thread. An edit that affects only
    arrow timing can update durations without rebuilding every node.
*/

export class AudioSnapshotPublisher;
export class GraphState;
export class OrnamentLibraries;

export struct GraphUpdate;

export class RTGraphBuilder : public juce::ValueTree::Listener,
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

    void collectDurationRefreshTargets(std::span<const int> nodeIds);

    void rememberStructureChange(const juce::ValueTree& parent, const juce::ValueTree& child);
    void rememberOwners         (juce::ValueTree graphOwner, const juce::ValueTree& reshapedNode);

    bool refreshDurations(GraphSnapshot::NodeMap& globalNodes);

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

    RTGraphConverter converter;

    std::unordered_set<int> builtGraphIds;
    std::unordered_set<int> sharedGraphIds;

    std::vector<GraphUpdate> queuedGraphs;
    std::vector<int>         durationRefreshScratch;

    PendingChanges pending;
};
