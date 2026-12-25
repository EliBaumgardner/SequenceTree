export module SequenceTree.Editor:TraversalMenu;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Processor;

/*
    TraversalMenu edits the settings shared by voices with the same traversal number. The selected
    number also determines which settings the preview tool uses, so the user can hear a branch at
    a different tempo or pitch without reassigning the voices at the root.
*/

export class NotePreviewGestures;

export class TraversalMenu : public juce::Component, private juce::ValueTree::Listener
{
public:

    TraversalMenu(NotePreviewGestures& notePreviewGestures, GraphState& graphState, juce::ValueTree colourPresets, juce::UndoManager& undoManager);

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    void selectTraversal(int traversalId);

    int narrowestHeight() const;

    KitUI::ItemSelector displayMenu;

    KitUI::ValueEditor multiplierEditor;
    KitUI::ValueEditor channelEditor;
    KitUI::ValueEditor transposeEditor;
    KitUI::ValueEditor velocityEditor;

    KitUI::ColourSelector colourSelector;

private:

    void valueTreeChildAdded  (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int childIndex) override;

    void populateTraversalItems(const juce::ValueTree& traversalMap);
    void wireControls          ();
    void addSettingRows        ();

    NotePreviewGestures& notePreviewGestures;
    GraphState&          graphState;
    juce::UndoManager&   undoManager;

    KitUI::PropertyPanel panel;

    juce::ValueTree currentTraversalData;

    JuceKit::TreeWatcher traversalsWatcher { *this, graphState.traversals.map };
};
