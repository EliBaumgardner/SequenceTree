export module SequenceTree.Editor:NodeController;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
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
    NodeController routes mouse input on the main graph. It uses the active tool, modifier keys
    and the part of the graph under the pointer to decide which action starts. A drag stays with
    that action, so crossing a pitch field while dragging a duration arrow keeps adjusting note
    length.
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
