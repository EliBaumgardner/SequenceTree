export module SequenceTree.Editor:Titlebar;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

import :Node;
import :TransportControls;

/*
    Titlebar sets the drawing mode and the musical value displayed on each node. Selecting a node
    type lets the user extend a branch by dragging from an existing node. With no type selected,
    the user can draw an arrow between existing nodes or leave the tip free to set the last note's
    length.
*/

export class GraphDocument;
export class NodeCanvas;
export class NodeController;
export class NotePreviewGestures;

export class Titlebar : public KitUI::Bar
{
public:

    Titlebar(NodeCanvas& nodeCanvas, NodeController& nodeController, GraphDocument& graphDocument, NotePreviewGestures& notePreviewGestures, KitUI::PatchControls& patchControls,
             TransportControls& transportControls);

    void resized() override;

    int narrowestWidth();

    std::function<void(Node::DisplayMode)> onDisplayModeChanged;

    KitUI::IconButton* quaverTool = nullptr;

private:

    KitUI::Bar::Layout makeLayout();

    void configureModePane       ();

    void configureQuaverPane     ();
    void configureDisplaySelector();

    void showQuaverMenu();

    static constexpr int displaySelectorWidth = 70;

    NodeCanvas&           nodeCanvas;
    NodeController&       nodeController;
    GraphDocument&        graphDocument;
    NotePreviewGestures&  notePreviewGestures;
    KitUI::PatchControls& patchControls;
    TransportControls&    transportControls;

    KitUI::ButtonPane   buttonPane;
    KitUI::UndoRedoPane undoRedoPane;
    KitUI::ButtonPane   quaverPane;

    KitUI::ItemSelector displaySelector;

    KitUI::MenuFieldRow countField;
};
