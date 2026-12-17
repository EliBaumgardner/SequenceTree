module;

#include <cstddef>
#include <vector>

export module SequenceTree.EditorTestSupport:GestureCanvas;

import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.Interface;
import SequenceTree.Processor;

/*
    GestureCanvas connects NodeCanvas and NodeController to a real processor document without
    opening the full editor. A test uses GestureCanvas::mouseEventOn to reproduce a pointer action
    and can inspect both the displayed components and the saved graph after the gesture.
*/

export struct GestureCanvas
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
