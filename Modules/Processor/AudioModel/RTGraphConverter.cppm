module;

#include <cstddef>
#include <unordered_map>
#include <vector>

export module SequenceTree.Processor:RTGraphConverter;

import SequenceTree.Core;
import SequenceTree.Libraries;

/*
    RTGraphConverter::convert turns a root and the nodes reachable from that root into a
    GraphSnapshot::NodeMap for playback. The converter reads the saved graph and ornament
    libraries and calculates arrow durations before RTGraphBuilder submits the tree for
    publication.
*/

export class GraphState;
export class OrnamentLibraries;

export struct NodeProperties;

using NodeBuildMap = std::unordered_map<int, GraphSnapshot::Node>;

class RTGraphConverter
{
public:

    RTGraphConverter(const GraphState& graphState, const OrnamentLibraries& ornamentLibraries);

    GraphSnapshot::NodeMap convert(const juce::ValueTree& rootNodeValueTree) const;

    void fillDurationMap(const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const;

private:

    void createRTNodes          (juce::ValueTree rootNodeValueTree, NodeBuildMap& builtNodes, std::unordered_map<int, juce::ValueTree>& tempNodeMap) const;
    void linkRTNodeParents      (NodeBuildMap& builtNodes, const std::unordered_map<int, juce::ValueTree>& tempNodeMap) const;
    void linkAlternativeChains  (NodeBuildMap& builtNodes) const;
    void createRTNodeConnections(NodeBuildMap& builtNodes, std::unordered_map<int, juce::ValueTree>& tempNodeMap) const;

    void fillConnectionDurations(const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const;
    void fillDanglingArrows     (const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const;

    void fillPlaybackSettings(const NodeProperties& properties, GraphSnapshot::Node& rtNode) const;
    void fillTraversals      (const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const;
    void fillEncapsulation   (const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const;
    void fillNotes           (const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const;
    void fillTraversalFlag   (const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const;

    GraphSnapshot::Node makeRTNode(const juce::ValueTree& nodeValueTree, int nodeId) const;

    static void collectDisabledTraversals(const juce::ValueTree& owner, std::vector<TraversalInfo::Key>& disabledKeys);
    static void classifyRootConnection   (const juce::ValueTree& parentValueTree, const juce::ValueTree& childIdTree,
                                          const juce::ValueTree& childValueTree, GraphSnapshot::Connection& connection);

    [[nodiscard]] static GraphSnapshot::Connection& connectionFor(GraphSnapshot::Node& node, int childId);

    static double durationTo(const juce::ValueTree& arrowTree, const juce::ValueTree& fromNode, const juce::ValueTree& toNode);

    static GraphSnapshot::NodeMap freezeNodes(NodeBuildMap& source);

    const GraphState&        graphState;
    const OrnamentLibraries& ornamentLibraries;
};
