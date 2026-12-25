export module SequenceTree.Processor:TraversalState;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

/*
    TraversalState stores the patch's voice settings and assigns voices to the roots where they
    start. Settings belong to the traversal number. Voices 3a and 3b can take different paths
    through a tree while a change to the tempo of traversal 3 affects both.
*/

export class GraphState;

export class TraversalState {

public:

    explicit TraversalState(GraphState& graphState);

    juce::ValueTree addTraversalData(int traversalId, JuceKit::Edit edit);

    TraversalInfo::Settings settingsFor(TraversalInfo::Key key) const;

    void collectKeys(std::vector<TraversalInfo::Key>& keys) const;
    void equipRoot  (juce::ValueTree rootNode, const std::vector<TraversalInfo::Key>& keys, JuceKit::Edit edit);

    int unusedInstance(int traversalTypeId) const;

    static juce::ValueTree findReference(const juce::ValueTree& references, const TraversalInfo::Key& key);

    juce::ValueTree map;

    static constexpr int defaultTraversalId {1};

private:

    GraphState& graphState;
};
