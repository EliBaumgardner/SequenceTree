#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/*
    NodeLimitWarning alerts the user when the graph contains more playable nodes than NodeRowSlab
    can track. Playback may then stop updating some visit counts, so branches that depend on those
    counts may never play.

    NodeLimitWarning::handleAsyncUpdate counts nodes after graph changes and warns again only
    after the count has returned below the warning threshold.
*/

class GraphState;

class NodeLimitWarning : private juce::ValueTree::Listener, private juce::AsyncUpdater
{
public:

    NodeLimitWarning(GraphState& graphState, juce::Component& target);
    ~NodeLimitWarning() override;

private:

    void handleAsyncUpdate() override;

    void valueTreeChildAdded  (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int childIndex) override;

    GraphState&      graphState;
    juce::Component& target;

    bool hasWarned = false;
};
