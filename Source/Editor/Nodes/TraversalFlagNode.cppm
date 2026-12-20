module SequenceTree.Editor:TraversalFlagNode;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :Node;

/*
    TraversalFlagNode draws a triangular marker that tells playback to start or remove a traversal
    when the marker is reached. The user edits the instruction on the marker. TraversalFlagFormat
    interprets the sign, traversal number and optional instance letter.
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

    ArsNovaUI::ValueEditor traversalNumEditor;
    GraphState& graphState;

    juce::UndoManager& undoManager;
};
