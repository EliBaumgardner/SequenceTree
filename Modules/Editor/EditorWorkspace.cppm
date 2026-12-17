export module SequenceTree.Editor:EditorWorkspace;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;
import SequenceTree.Standard;

import :BottomBar;
import :CanvasFrame;
import :GraphDocument;
import :MenuArea;
import :NodeCanvas;
import :NodeController;
import :NodeMenu;
import :NotePreviewGestures;
import :Titlebar;
import :TraversalMenu;

/*
    EditorWorkspace assembles the graph editor inside SequenceTreeAudioProcessorEditor.
    EditorWorkspace::layout positions the canvas, bars and menus and applies the current pan and
    zoom.

    EditorWorkspace owns NodeCanvas and NotePreviewGestures for as long as NodeController can use
    them, including when the controller leaves the active tool as the window closes.
*/

export class EditorWorkspace : public juce::Component
{
public:

    EditorWorkspace(SequenceTreeAudioProcessor& processor, ArsNovaUI::CustomLookAndFeel& lookAndFeel);

    void layout();

    GraphDocument          graphDocument;
    NodeCanvas             nodeCanvas;
    NotePreviewGestures    notePreviewGestures;
    NodeController         nodeController;
    ArsNovaUI::DynamicPort port { nodeCanvas };

    TraversalMenu traversalMenu;
    NodeMenu      nodeMenu;

    MenuArea    menuArea { nodeCanvas, traversalMenu, nodeMenu };
    Titlebar    titleBar;
    BottomBar   bottomBar;
    CanvasFrame canvasFrame { nodeCanvas, menuArea, titleBar, bottomBar };

    int menuWidth = 0;

    const int minimumMenuWidth = juce::roundToInt(ArsNovaUI::Theme::barHeight * (MenuArea::menuBarWidthRatio + MenuArea::resizerWidthRatio));

private:

    static constexpr int barCanvasGap = ArsNovaUI::Theme::windowGutter;
};
