#pragma once

#include "Core/Model/TraversalInfo.h"

#include <juce_data_structures/juce_data_structures.h>

#include <vector>

/*
    The settings of every traversal. A traversal is a walk through the graph that plays the notes it
    reaches; one traversal can be started several times, each instance walking on its own but all
    sharing one tempo multiplier, colour, MIDI channel, transpose and velocity. It creates the
    settings when a traversal is first named, and can list every traversal and instance the graph
    uses, so a new instance gets the lowest free number.

    GraphState owns it and saves it with the graph. The traversal menus edit it, and the audio model
    copies it for playback.
*/

class GraphState;

class TraversalState {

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
