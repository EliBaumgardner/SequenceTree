export module SequenceTree.Editor:RootNode;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;
import SequenceTree.Standard;

import :Node;
import :RootRectangle;

/*
    RootNode marks the starting point of a tree on NodeCanvas. The field to the left of the node
    names the traversals that start there. RootNode::equipTraversals applies the edited list to
    the graph and creates settings for newly named traversals.
*/

export class RootNode : public Node, private juce::ValueTree::Listener, private juce::AsyncUpdater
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
