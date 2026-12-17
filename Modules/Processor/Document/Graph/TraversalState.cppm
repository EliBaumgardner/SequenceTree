export module SequenceTree.Processor:TraversalState;

import SequenceTree.Core;
import SequenceTree.Libraries;
import SequenceTree.Standard;

/*
    TraversalState stores the playback settings for each traversal in GraphState. A traversal
    follows a path through the graph and plays the notes it reaches. Several instances of the same
    traversal can follow different paths while sharing the same musical settings.

    TraversalMenu edits the settings. TraversalState::settingsFor supplies the values used for
    playback and note previews.
*/

export class GraphState;

export class TraversalState {

public:

    explicit TraversalState(GraphState& graphState);

    juce::ValueTree addTraversalData(int traversalId, juce::UndoManager* undoManager);

    TraversalInfo::Settings settingsFor(TraversalInfo::Key key) const;

    void collectKeys(std::vector<TraversalInfo::Key>& keys) const;
    void equipRoot  (juce::ValueTree rootNode, const std::vector<TraversalInfo::Key>& keys, juce::UndoManager* undoManager);

    int unusedInstance(int traversalTypeId) const;

    static juce::ValueTree findReference(const juce::ValueTree& references, const TraversalInfo::Key& key);

    juce::ValueTree map;

    static constexpr int    defaultTraversalId {1};
    static constexpr int    defaultTempoMult   {1};
    static constexpr int    defaultChannel     {1};
    static constexpr int    defaultTranspose   {0};
    static constexpr double defaultVelocity    {1.0};

private:

    GraphState& graphState;
};
