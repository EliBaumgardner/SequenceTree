export module SequenceTree.Editor:Titlebar;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :Node;
import :TransportControls;

/*
    Titlebar is the row of controls above the graph. The user can start or reset playback, undo an
    edit, choose what a drag creates and select the value shown on each node. EditorWorkspace owns
    the PatchControls that Titlebar places among them.

    Titlebar::applyPlaybackState updates TransportControls and the canvas together. The note
    preview controls configure NotePreviewGestures so the user can listen from a chosen node.
*/

export class GraphDocument;
export class NodeCanvas;
export class NodeController;
export class NotePreviewGestures;
class PatchControls;

export class Titlebar : public KitUI::Bar, private juce::ChangeListener
{
public:

    Titlebar(NodeCanvas& nodeCanvas, NodeController& nodeController, GraphDocument& graphDocument, NotePreviewGestures& notePreviewGestures, PatchControls& patchControls,
             PlaybackEngine& playback, juce::AsyncUpdater& graphPublishing, juce::AudioProcessorValueTreeState& parameters, bool standalone);
    ~Titlebar() override;

    void resized() override;

    void applyPlaybackState(bool shouldPlay);

    int narrowestWidth();

    std::function<void(Node::DisplayMode)> onDisplayModeChanged;

    TransportControls transportControls;

    KitUI::IconButton* quaverTool = nullptr;

private:

    KitUI::Bar::Layout makeLayout();

    void configureModePane       ();
    void configureUndoRedoPane   ();
    void configureQuaverPane     ();
    void configureDisplaySelector();

    void resetTraversals();
    void showQuaverMenu ();

    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    static constexpr int displaySelectorWidth = 70;

    NodeCanvas&          nodeCanvas;
    NodeController&      nodeController;
    GraphDocument&       graphDocument;
    NotePreviewGestures& notePreviewGestures;
    PatchControls&       patchControls;
    PlaybackEngine&      playback;
    juce::AsyncUpdater&  graphPublishing;
    juce::UndoManager&   undoManager;

    KitUI::ButtonPane buttonPane;
    KitUI::ButtonPane undoRedoPane;
    KitUI::ButtonPane quaverPane;

    KitUI::ItemSelector displaySelector;

    KitUI::MenuFieldRow countField;

    KitUI::IconButton* undoButton = nullptr;
    KitUI::IconButton* redoButton = nullptr;
};
