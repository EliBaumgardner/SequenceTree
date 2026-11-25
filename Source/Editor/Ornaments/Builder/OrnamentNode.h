#pragma once

#include "Editor/Nodes/Node.h"

/*
    One note of an ornament's figure: it shows the note's pitch offset from the note the ornament is
    played on, and its velocity as a percentage in a badge. It has none of a graph node's limits.
    OrnamentCanvas creates one for each note of the figure.
*/

class OrnamentNode : public Node
{
public:

    explicit OrnamentNode(juce::UndoManager& undoManager);

    void resized() override;

    void bindToTree            () override;
    void bindValueEditorForMode() override;
    void respondToClick        (juce::Point<int> localPoint) override;

    ArsNovaUI::ValueEditor velocityEditor;
};
