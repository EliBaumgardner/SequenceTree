#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/Menus/ItemSelector.h>
#include <ArsNovaUI/Editors/LabeledEditor.h>
#include <ArsNovaUI/Menus/ColourSelector.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

/*
    The panel that edits one traversal's settings: pick a traversal from the list, then set its
    tempo multiplier, MIDI channel, transpose, velocity and colour. Every edit is an undo step, and
    the chosen traversal is also the one note preview plays with. The list follows the graph as
    traversals are added and removed, and a hint shows until one exists.

    EditorWorkspace owns it, and MenuArea shows it.
*/

class NotePreviewGestures;
class GraphState;

class TraversalMenu : public juce::Component, private juce::ValueTree::Listener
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
