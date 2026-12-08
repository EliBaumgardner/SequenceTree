#pragma once

#include "Node.h"

/*
    The node for a traversal flag, drawn as a triangle pointing along the arrow that reaches it.
    Typing "+2" makes it start traversal 2 and "-2" makes it remove it, with a letter after the
    number for the instance, and naming a new traversal creates its settings. It shows the count
    limit badges, and the arrows leaving it fade in only while it is hovered.
*/

class GraphState;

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
};
