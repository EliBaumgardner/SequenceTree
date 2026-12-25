module SequenceTree.Editor:TraversalFlagNode;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :Node;

/*
    TraversalFlagNode displays a triangular flag on the graph where one voice can start or stop
    another. The user enters the action and voice name on the flag. A start needs an outgoing
    arrow to the new voice's first note. A stop needs only the name because the voice may already
    have moved to another tree.
*/

class TraversalFlagNode : public Node
{
public:

    TraversalFlagNode(juce::UndoManager& undoManager, GraphState& graphState);

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    void bindToTree () override;
    void respondToClick(juce::Point<int> localPoint) override;
    void incomingAngleChanged () override;

    bool hitTest(int x, int y) override;

    juce::Rectangle<int> getBoundsAt(juce::Point<int> position) const override;

private:

    void configureNumberEditor();

    juce::Path buildTrianglePath() const;

    static constexpr float bladeInset       = 4.0f;
    static constexpr float bladeLengthRatio = 0.7f;
    static constexpr float pulseDepth       = 0.1f;

    KitUI::ValueEditor traversalNumEditor;
    GraphState& graphState;

    juce::UndoManager& undoManager;
};
