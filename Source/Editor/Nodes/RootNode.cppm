export module SequenceTree.Editor:RootNode;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :Node;
import :RootRectangle;

/*
    RootNode marks the start of a tree on the canvas and lets the user assign the voices that
    begin there. It records those assignments in the patch as the user enters them, so they can be
    saved or undone before the first note plays.
*/

export class RootNode : public Node, private juce::ValueTree::Listener, private juce::AsyncUpdater
{
public:

    RootNode(juce::UndoManager& undoManager, GraphState& graphState);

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

    JuceKit::TreeWatcher traversalsWatcher { *this, equippedTraversals };
};
