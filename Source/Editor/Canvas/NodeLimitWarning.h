#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/*
    A one-time warning that the graph has more nodes than playback keeps counts for. It recounts the
    nodes, leaving out groups, whenever one is added or removed, and the first time the count passes
    the limit of the counts table it shows a dialog explaining that some counts can stop advancing
    and the branches waiting on them will not play. It warns again only after the count has dropped
    back under the limit.

    PluginEditor owns it.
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
