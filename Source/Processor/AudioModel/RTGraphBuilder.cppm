export module SequenceTree.Processor:RTGraphBuilder;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

import :AudioSnapshotPublisher;
import :GraphState;
import :OrnamentLibraries;
import :RTGraphConverter;

/*
    RTGraphBuilder keeps the playback graph up to date as the user changes the patch. On the
    message thread it groups related changes and decides which trees to rebuild. Moving a note can
    change the delay on every arrow leading to it, so the builder also checks the nodes where
    those arrows start. Rebuilt trees and new delays from one group of changes are published
    together, so playback never gets the old tree with the new delays.
*/

export class RTGraphBuilder : public juce::ValueTree::Listener,
                       public juce::AsyncUpdater
{
public:

    RTGraphBuilder(GraphState& graphState, OrnamentLibraries& ornamentLibraries, AudioSnapshotPublisher& snapshots);

    void rebuildAllGraphs();

    void valueTreeChildAdded     (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved   (juce::ValueTree& parent, juce::ValueTree& child, int childIndex) override;
    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& propertyIdentifier) override;

    void publishQueuedGraphs(std::span<const int> durationRefreshNodeIds);
    void handleAsyncUpdate  () override;

private:

    void makeRTGraph (const juce::ValueTree& nodeValueTree);
    void discardGraph(int graphId);
    void queueGraph  (int graphId, GraphSnapshot::NodeMap graphNodes);

    void rebuildGraphsForTraversal(int traversalId);

    void collectDurationRefreshTargets(std::span<const int> nodeIds);

    void rememberStructureChange(const juce::ValueTree& parent, const juce::ValueTree& child);
    void rememberOwners         (const juce::ValueTree& rebuilt, const juce::ValueTree& reshaped);

    std::vector<std::shared_ptr<const GraphSnapshot::Node>> refreshedDurations(std::span<const int> nodeIds);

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

    JuceKit::TreeWatcher nodeMapWatcher    { *this, graphState.nodeMap };
    JuceKit::TreeWatcher traversalsWatcher { *this, graphState.traversals.map };
    JuceKit::TreeWatcher librariesWatcher  { *this, ornamentLibraries.libraries };
};
