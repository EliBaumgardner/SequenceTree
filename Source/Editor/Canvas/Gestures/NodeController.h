#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include "SelectionGestures.h"
#include "Editor/Ornaments/Marks/OrnamentApplier.h"
#include <ArsNovaUI/Canvas/CanvasController.h>
#include "Editor/Encapsulation/EncapsulationGestures.h"
#include "Editor/Arrows/DurationArrowGestures.h"
#include "NotePreviewGestures.h"
#include "Editor/Arrows/ArrowMenu.h"

/*
    NodeController decides which graph editing action receives a mouse event on NodeCanvas.
    NodeController::mouseDown checks the modifier keys, active tool and object under the pointer
    before passing the event to the matching gesture handler.

    For example, an Option-click on a node starts a note preview through NotePreviewGestures.
    Ordinary canvas gestures use ArsNovaUI::CanvasController.
*/

class NodeCanvas;

class Node;


class GraphDocument;


class OrnamentLibraries;



class NodeController : public ArsNovaUI::CanvasController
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
