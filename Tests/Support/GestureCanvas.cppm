export module SequenceTree.EditorTestSupport:GestureCanvas;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.Processor;
import std;

/*
    GestureCanvas gives editor tests a working graph, mouse controller and patch without opening
    the entire window. Tests can simulate a gesture and check both the visible result and the
    underlying document, catching changes that would disappear when the graph reopens. A drag is
    sent whole, as a press, a move and a release, because a drag that is never released tests
    nothing of what releasing it does.
*/

export struct GestureCanvas
{
    GestureCanvas();
    ~GestureCanvas();

    int addRoot     (int x);
    int addChild    (int parentId, int x);
    int dragOutChild(int parentId);

    void drag(juce::Component& component, juce::Point<float> dragEnd, juce::ModifierKeys modifiers);

    Node&         nodeComponent (int nodeId);
    Encapsulator& groupComponent(int groupId);

    std::vector<int> selectedIds();

    static juce::MouseEvent mouseEventOn(juce::Component& component, juce::Point<float> position, juce::ModifierKeys modifiers);

    static constexpr int canvasSide = 1000;
    static constexpr int nodeRowY   = 100;
    static constexpr int nodeRadius = 25;

    static constexpr float dragOutDistance = 80.0f;

    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    GraphDocument                document    { graph, processor.document.undoManager, processor.document.canvasSettings };
    KitUI::CustomLookAndFeel lookAndFeel;
    NodeCanvas                   canvas      { document, processor.bridge, processor.document.ornamentLibraries, lookAndFeel };
    NotePreviewGestures          notePreview { canvas, processor.playback.traversalSession, graph.traversals };
    NodeController               controller  { canvas, document, notePreview, processor.document.ornamentLibraries, processor.document.clipboard };
};
