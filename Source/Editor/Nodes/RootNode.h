#pragma once

#include "Node.h"
#include "RootRectangle.h"

/*
    The node at the root of a tree, where a walk starts, drawn as a circle with a box on its left
    that lists the traversals it starts, such as "1 2b, 3". Typing in the box sets which traversals
    the root starts, creating settings for any new one, as one undo step, and the box always shows
    what the root holds, after an undo too. Its sub-loop badge is the root's loop limit.

    NodeManager creates it.
*/

class GraphState;

class RootNode : public Node, private juce::ValueTree::Listener, private juce::AsyncUpdater
{
public:

    RootNode(juce::UndoManager& undoManager, GraphState& graphState);
    ~RootNode() override;

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    void bindToTree () override;

    juce::Point<int> getNodeCentre() const override;

    juce::Rectangle<int> getBoundsAt(juce::Point<int> position) const override;

    float getBodyExtent(juce::Point<float> approachDirection) const override;

    static constexpr int loopLimitRectangleWidth = 10;
    static constexpr int rectangleOverlap        = 8;

    RootRectangle rootRectangle;

private:

    void equipTraversals  ();
    void handleAsyncUpdate() override;

    void valueTreeChildAdded  (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int childIndex) override;

    GraphState& graphState;

    juce::ValueTree equippedTraversals;
};
