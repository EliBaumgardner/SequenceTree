export module SequenceTree.Editor:EditorWorkspace;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :BottomBar;
import :CanvasFrame;
import :GraphDocument;
import :MenuArea;
import :NodeCanvas;
import :NodeController;
import :NodeMenu;
import :NotePreviewGestures;
import :PatchControls;
import :Titlebar;
import :TraversalMenu;

/*
    EditorWorkspace assembles the graph editor inside SequenceTreeAudioProcessorEditor.
    EditorWorkspace::layout positions the canvas, bars and menus and applies the current pan and
    zoom. EditorWorkspace also owns PatchControls, which Titlebar places in its row and the
    standalone application asks before it quits.

    EditorWorkspace owns NodeCanvas and NotePreviewGestures for as long as NodeController can use
    them, including when the controller leaves the active tool as the window closes.
*/

export class EditorWorkspace : public juce::Component
{
public:

    EditorWorkspace(SequenceTreeAudioProcessor& processor, KitUI::CustomLookAndFeel& lookAndFeel);

    void layout();

    GraphDocument       graphDocument;
    NodeCanvas          nodeCanvas;
    NotePreviewGestures notePreviewGestures;
    NodeController      nodeController;
    KitUI::DynamicPort  port { nodeCanvas };

    TraversalMenu traversalMenu;
    NodeMenu      nodeMenu;

    PatchControls patchControls;

    const bool standalone;

    MenuArea    menuArea { nodeCanvas, traversalMenu, nodeMenu };
    Titlebar    titleBar;
    BottomBar   bottomBar;
    CanvasFrame canvasFrame { nodeCanvas, menuArea, titleBar, bottomBar };

    int menuWidth = 0;

    const int minimumMenuWidth = juce::roundToInt(KitUI::Theme::barHeight * (MenuArea::menuBarWidthRatio + MenuArea::resizerWidthRatio));

private:

    static constexpr int barCanvasGap = KitUI::Theme::windowGutter;
};
