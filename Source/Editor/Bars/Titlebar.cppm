export module SequenceTree.Editor:Titlebar;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :Node;
import :PatchControls;
import :TransportControls;

/*
    Titlebar connects the controls above the graph to playback and editing. The user can start or
    reset playback, choose what a drag creates and select the value shown on each node.

    Titlebar::applyPlaybackState updates TransportControls and the canvas together. The note
    preview controls configure NotePreviewGestures so the user can listen from a chosen node.
*/

export class GraphDocument;
export class NodeCanvas;
export class NodeController;
export class NotePreviewGestures;

export class Titlebar : public KitUI::Bar, private juce::ChangeListener
{
public:

    Titlebar(SequenceTreeAudioProcessor& processor, NodeCanvas& nodeCanvas, NodeController& nodeController, GraphDocument& graphDocument, NotePreviewGestures& notePreviewGestures);
    ~Titlebar() override;

    void resized() override;

    void applyPlaybackState(bool shouldPlay);

    int narrowestWidth();

    std::function<void(Node::DisplayMode)> onDisplayModeChanged;

    PatchControls patchControls;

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

    SequenceTreeAudioProcessor& processor;
    NodeCanvas&                 nodeCanvas;
    NodeController&             nodeController;
    GraphDocument&              graphDocument;
    NotePreviewGestures&        notePreviewGestures;
    juce::UndoManager&          undoManager;

    TransportControls transportControls;

    KitUI::ButtonPane buttonPane;
    KitUI::ButtonPane undoRedoPane;
    KitUI::ButtonPane quaverPane;

    KitUI::ItemSelector displaySelector;

    KitUI::MenuFieldRow countField;

    KitUI::IconButton* undoButton = nullptr;
    KitUI::IconButton* redoButton = nullptr;
};
