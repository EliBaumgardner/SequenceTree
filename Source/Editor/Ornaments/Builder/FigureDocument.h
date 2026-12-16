#pragma once

#include <ArsNovaUI/Canvas/CanvasDocument.h>
#include <ArsNovaUI/Canvas/CanvasNode.h>

/*
    FigureDocument applies edits from OrnamentCanvas to the sequence of notes that defines an
    ornament. The notes form a single chain. Only the last note can gain a successor or an arrow
    with a free end that sets the last note's duration.

    FigureDocument::moveNode moves the following notes with the selected note and converts
    vertical movement into a pitch change.
*/

class OrnamentLibraries;

class FigureDocument : public ArsNovaUI::CanvasDocument
{
public:

    FigureDocument(OrnamentLibraries& ornamentLibraries, juce::UndoManager& undoManager);

    juce::ValueTree findNode    (int nodeId) const override;
    juce::ValueTree addChildNode(int parentNodeId, juce::Point<int> position, const juce::ModifierKeys& mods) override;

    int growFrom(int nodeId) const override;

    void addRootNode(juce::Point<int> position) override;
    void moveNode   (juce::ValueTree nodeTree, juce::Point<int> position) override;
    void removeNode (int nodeId) override;

    void addDanglingArrow   (juce::ValueTree nodeTree, juce::Point<int> tipOffset) override;
    void setDanglingArrowTip(juce::ValueTree arrowTree, juce::Point<int> tipOffset) override;
    void removeDanglingArrow(juce::ValueTree arrowTree) override;

    void connect   (int parentNodeId, int childNodeId, ConnectionGesture gesture) override;
    void disconnect(int startNodeId, int endNodeId) override;

    bool canConnect(const ArsNovaUI::CanvasNode& startNode, const ArsNovaUI::CanvasNode& endNode) const override;

    juce::ValueTree ornament;

private:

    OrnamentLibraries& ornamentLibraries;
};
