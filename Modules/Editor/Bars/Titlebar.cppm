module;

#include <cstddef>
#include <functional>

export module SequenceTree.Editor:Titlebar;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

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

export class Titlebar : public ArsNovaUI::Bar, private juce::ChangeListener
{
public:

    Titlebar(SequenceTreeAudioProcessor& processor, NodeCanvas& nodeCanvas, NodeController& nodeController, GraphDocument& graphDocument, NotePreviewGestures& notePreviewGestures);
    ~Titlebar() override;

    void resized() override;

    void applyPlaybackState(bool shouldPlay);

    int narrowestWidth();

    std::function<void(Node::DisplayMode)> onDisplayModeChanged;

    PatchControls patchControls;

    ArsNovaUI::IconButton* quaverTool = nullptr;

private:

    ArsNovaUI::Bar::Layout makeLayout();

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

    ArsNovaUI::ButtonPane buttonPane;
    ArsNovaUI::ButtonPane undoRedoPane;
    ArsNovaUI::ButtonPane quaverPane;

    ArsNovaUI::ItemSelector displaySelector;

    ArsNovaUI::MenuFieldRow countField;

    ArsNovaUI::IconButton* undoButton = nullptr;
    ArsNovaUI::IconButton* redoButton = nullptr;
};
