#pragma once

#include <ArsNovaUI/Canvas/CanvasDocument.h>
#include <ArsNovaUI/Canvas/CanvasNode.h>

/*
    An ornament's figure as the figure canvas edits it. A figure is one chain of notes, each
    pointing at the next, so only the last note can grow a new one or carry the loose arrow whose
    tip sets the last note's length. Moving a note carries the notes after it and changes its pitch
    by the rows it moved, and the user cannot draw arrows between notes of their choosing. Changes
    go to the ornament store.

    OrnamentBuildPanel owns it.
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
