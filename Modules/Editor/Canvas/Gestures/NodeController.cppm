export module SequenceTree.Editor:NodeController;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;
import SequenceTree.Standard;

import :ArrowMenu;
import :DurationArrowGestures;
import :EncapsulationGestures;
import :NotePreviewGestures;
import :OrnamentApplier;
import :SelectionGestures;

/*
    NodeController decides which graph editing action receives a mouse event on NodeCanvas.
    NodeController::mouseDown checks the modifier keys, active tool and object under the pointer
    before passing the event to the matching gesture handler.

    For example, an Option-click on a node starts a note preview through NotePreviewGestures.
    Ordinary canvas gestures use ArsNovaUI::CanvasController.
*/

export class GraphDocument;
export class NodeCanvas;

export class NodeController : public ArsNovaUI::CanvasController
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
