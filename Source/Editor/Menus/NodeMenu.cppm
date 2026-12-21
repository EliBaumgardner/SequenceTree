export module SequenceTree.Editor:NodeMenu;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :NodePropertyEditors;

/*
    NodeMenu follows the selection on NodeCanvas and shows the selected node's colour and
    numeric settings. Colour changes go through GraphState. NodePropertyEditors binds the
    other controls to the node and its MIDI note. Both use the document's undo manager.
*/

export class NodeMenu : public juce::Component, private KitUI::NodeManager::Listener
{
public:

    NodeMenu(KitUI::NodeManager& nodeManager, GraphState& graphState, juce::ValueTree colourPresets, juce::UndoManager& undoManager);
    ~NodeMenu() override;

    void paint  (juce::Graphics& graphics) override;
    void resized() override;

    int narrowestHeight() const;

private:

    void nodeSelectionChanged(KitUI::CanvasNode* canvasNode, bool selected) override;

    GraphState&         graphState;
    juce::UndoManager&  undoManager;
    KitUI::NodeManager& nodeManager;

    KitUI::ColourSelector colourSelector;
    KitUI::CaptionLabel   colourLabel;

    NodePropertyEditors propertyEditors;

    std::optional<int> selectedNodeId {};
};
