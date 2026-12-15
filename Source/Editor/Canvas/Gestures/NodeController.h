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
    The router for every mouse event on the graph canvas. It decides which feature an event belongs
    to - an option-click first, which on a node turns the note preview tool on and starts a preview
    from that node, and on the empty canvas turns the tool on or off, then a Control press on a
    note's duration arrow, then the active tool, then an ornament mark, then a right-click menu,
    then a box selection - and
    hands it to that feature's class; the gestures every canvas shares come from the canvas
    library. A new graph feature is a class of its own that this owns, plus one more branch in its
    routing, so the router stays a router.

    EditorWorkspace builds it after the canvas.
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
