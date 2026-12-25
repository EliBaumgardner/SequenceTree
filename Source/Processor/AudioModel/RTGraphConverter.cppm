export module SequenceTree.Processor:RTGraphConverter;

import "JuceKit/JuceProcessor.h";
import SequenceTree.Core;
import std;

/*
    RTGraphConverter turns a tree in the editable patch into the notes, paths and timing that
    voices use during playback. It records each node before following its arrows. Branches that
    meet then share a destination, and a path that loops back cannot send the converter around the
    loop forever.
*/

export class GraphState;
export class OrnamentLibraries;

export struct NodeProperties;

using NodeBuildMap = std::unordered_map<NodeInfo::Id, GraphSnapshot::Node>;

class RTGraphConverter
{
public:

    RTGraphConverter(const GraphState& graphState, const OrnamentLibraries& ornamentLibraries);

    GraphSnapshot::NodeMap convert(const juce::ValueTree& rootNodeValueTree) const;

    void fillDurationMap(const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const;

private:

    void createRTNodes          (juce::ValueTree rootNodeValueTree, NodeBuildMap& builtNodes, std::unordered_map<NodeInfo::Id, juce::ValueTree>& tempNodeMap) const;
    void linkRTNodeParents      (NodeBuildMap& builtNodes, const std::unordered_map<NodeInfo::Id, juce::ValueTree>& tempNodeMap) const;
    void linkAlternativeChains  (NodeBuildMap& builtNodes) const;
    void createRTNodeConnections(NodeBuildMap& builtNodes, std::unordered_map<NodeInfo::Id, juce::ValueTree>& tempNodeMap) const;

    void fillConnectionDurations(const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const;
    void fillDanglingArrows     (const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const;

    void fillPlaybackSettings(const NodeProperties& properties, GraphSnapshot::Node& rtNode) const;
    void fillTraversals      (const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const;
    void fillEncapsulation   (const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const;
    void fillNotes           (const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const;
    void fillTraversalFlag   (const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const;

    GraphSnapshot::Node makeRTNode(const juce::ValueTree& nodeValueTree, NodeInfo::Id nodeId) const;

    static void collectDisabledTraversals(const juce::ValueTree& owner, std::vector<TraversalInfo::Key>& disabledKeys);
    static void classifyRootConnection   (const juce::ValueTree& parentValueTree, const juce::ValueTree& childIdTree,
                                          const juce::ValueTree& childValueTree, GraphSnapshot::Connection& connection);

    [[nodiscard]] static GraphSnapshot::Connection& connectionFor(GraphSnapshot::Node& node, NodeInfo::Id childId);

    static double durationTo(const juce::ValueTree& arrowTree, const juce::ValueTree& fromNode, const juce::ValueTree& toNode);

    static GraphSnapshot::NodeMap freezeNodes(NodeBuildMap& source);

    const GraphState&        graphState;
    const OrnamentLibraries& ornamentLibraries;
};
