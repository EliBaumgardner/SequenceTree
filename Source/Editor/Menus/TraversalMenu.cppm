export module SequenceTree.Editor:TraversalMenu;

import "Libraries/JuceInterface.h";
import SequenceTree.Processor;

/*
    TraversalMenu lets the user choose a traversal and edit how the traversal plays.
    TraversalMenu::selectTraversal connects the controls to the selected traversal's settings in
    the graph. NotePreviewGestures uses the same selection when the user previews a sequence.
*/

export class NotePreviewGestures;

export class TraversalMenu : public juce::Component, private juce::ValueTree::Listener
{
public:

    TraversalMenu(NotePreviewGestures& notePreviewGestures, GraphState& graphState, juce::ValueTree colourPresets, juce::UndoManager& undoManager);

    ~TraversalMenu() override;

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    void selectTraversal(int traversalId);

    int narrowestHeight() const;

    ArsNovaUI::ItemSelector displayMenu;

    ArsNovaUI::LabeledEditor multiplierField;
    ArsNovaUI::LabeledEditor channelField;
    ArsNovaUI::LabeledEditor transposeField;
    ArsNovaUI::LabeledEditor velocityField;

    ArsNovaUI::CaptionLabel colourLabel;

    ArsNovaUI::ColourSelector colourSelector;

private:

    void valueTreeChildAdded  (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int childIndex) override;

    void populateTraversalItems(const juce::ValueTree& traversalMap);
    void wireControls();
    void configureFields();

    NotePreviewGestures& notePreviewGestures;
    GraphState&          graphState;
    juce::UndoManager&   undoManager;

    juce::ValueTree currentTraversalData;
};
