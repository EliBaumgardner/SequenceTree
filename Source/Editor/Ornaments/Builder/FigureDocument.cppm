export module SequenceTree.Editor:FigureDocument;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Processor;

/*
    FigureDocument translates drawing gestures into changes to the notes of an ornament. An
    ornament plays in a single sequence, so the user can extend it only from its last note. An
    arrow with a free end sets that note's length without adding another pitch.
*/

export class FigureDocument : public KitUI::CanvasDocument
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

    bool canConnect(const KitUI::CanvasNode& startNode, const KitUI::CanvasNode& endNode) const override;

    juce::ValueTree ornament;

private:

    OrnamentLibraries& ornamentLibraries;
};
