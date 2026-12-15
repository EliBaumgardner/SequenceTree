#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include "Core/Model/GraphSnapshot.h"
#include "RTGraphConverter.h"

#include <memory>
#include <span>
#include <unordered_set>
#include <vector>

/*
    Keeps the copy of the graph the audio thread plays in step with the saved graph, so playback
    follows every edit. It listens to the graph, the traversals and the ornaments, notes which
    trees each change touches, has its converter rebuild those trees once the edit is done, and
    publishes them together in one snapshot. A change that only moves a node or an arrow tip, or
    sets an arrow's duration, patches the durations in the published nodes instead of rebuilding
    their tree.

    The processor owns it, so edits reach playback with no editor open. It reads the document and
    never writes it.
*/

class AudioSnapshotPublisher;
class GraphState;
class OrnamentLibraries;

struct GraphUpdate;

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
