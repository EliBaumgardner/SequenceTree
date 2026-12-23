export module SequenceTree.Editor:NodeController;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :ArrowMenu;
import :DurationArrowGestures;
import :EncapsulationGestures;
import :NotePreviewGestures;
import :OrnamentApplier;
import :SelectionGestures;

/*
    NodeController decides which graph editing action receives a mouse event on NodeCanvas.

    NodeController::mouseDown offers a press to one candidate after another, and the first that
    accepts it keeps the drag and the release too. An Option-click comes first: on a node it starts
    a note preview through NotePreviewGestures. A Control-press on a duration arrow comes second,
    the active tool third, an ornament mark fourth. Then come the menus, the selection box and
    expanding a group. A press nobody took is an ordinary canvas gesture and goes to
    KitUI::CanvasController. A new gesture is placed in this order by which presses it must win.
*/

export class GraphDocument;
export class NodeCanvas;

export class NodeController : public KitUI::CanvasController
{
public:

    NodeController(NodeCanvas& nodeCanvas, GraphDocument& graphDocument, NotePreviewGestures& notePreviewGestures, OrnamentLibraries& ornamentLibraries, Clipboard& clipboard);
    ~NodeController() override;

    void mouseDown (const juce::MouseEvent& e) override;
    void mouseUp   (const juce::MouseEvent& e) override;
    void mouseEnter(const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;

    SelectionGestures     selectionGestures;
    EncapsulationGestures encapsulationGestures;
    DurationArrowGestures durationArrowGestures;

    OrnamentApplier ornamentApplier;
    ArrowMenu       arrowMenu;

    NotePreviewGestures& notePreviewGestures;

private:

    bool respondToOptionClick(const juce::MouseEvent& e);

    enum class GraphGesture { None, BoxSelecting, ToolToggle, DurationDrag };

    NodeCanvas& nodeCanvas;

    GraphGesture graphGesture = GraphGesture::None;
};
