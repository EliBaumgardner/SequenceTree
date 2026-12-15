#pragma once

#include "Processor/PluginProcessor.h"
#include "Editor/Canvas/GraphDocument.h"
#include "Editor/Canvas/NodeCanvas.h"
#include "Editor/Canvas/Gestures/NodeController.h"
#include "Editor/Canvas/Gestures/NotePreviewGestures.h"
#include "Editor/Encapsulation/Encapsulator.h"
#include "Editor/Nodes/Node.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

#include <vector>

/*
    A canvas with its gesture router, built over a real processor's document without opening the
    editor, so a gesture test can add nodes, send the mouse events a user's clicks and drags would
    send, and read back what the canvas and the document did with them.

    The canvas listens to the document's node tree for as long as the fixture lives, so every node
    the test adds appears on the canvas as it would in the editor.
*/

struct GestureCanvas
{
    GestureCanvas();
    ~GestureCanvas();

    int addRoot     (int x);
    int addChild    (int parentId, int x);
    int dragOutChild(int parentId);

    Node&         nodeComponent (int nodeId);
    Encapsulator& groupComponent(int groupId);

    std::vector<int> selectedIds();

    juce::MouseEvent mouseEventOn(juce::Component& component, juce::Point<float> position, juce::ModifierKeys modifiers);

    static constexpr int canvasSide = 1000;
    static constexpr int nodeRowY   = 100;
    static constexpr int nodeRadius = 25;

    static constexpr float dragOutDistance = 80.0f;

    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    GraphDocument                document    { graph, processor.document.undoManager, processor.document.canvasSettings };
    ArsNovaUI::CustomLookAndFeel lookAndFeel;
    NodeCanvas                   canvas      { document, processor.bridge, processor.document.ornamentLibraries, lookAndFeel };
    NotePreviewGestures          notePreview { canvas, processor.playback.traversalSession, graph.traversals };
    NodeController               controller  { canvas, document, notePreview, processor.document.ornamentLibraries, processor.document.clipboard };
};
