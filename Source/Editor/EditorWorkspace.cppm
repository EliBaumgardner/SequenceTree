export module SequenceTree.Editor:EditorWorkspace;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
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

import :Titlebar;
import :TransportControls;
import :TraversalMenu;

/*
    EditorWorkspace connects the main graph and its mouse controller to the controls around the
    canvas. Both bars follow the active tool. Starting a preview by keyboard while painting
    selects the preview button in the title bar and closes the brush settings above the bottom
    bar.
*/

export class EditorWorkspace : public juce::Component
{
public:

    EditorWorkspace(SequenceTreeAudioProcessor& processor, KitUI::CustomLookAndFeel& lookAndFeel);

    void layout            ();
    void applyPlaybackState(bool shouldPlay);

    GraphDocument       graphDocument;
    NodeCanvas          nodeCanvas;
    NotePreviewGestures notePreviewGestures;
    NodeController      nodeController;
    KitUI::DynamicPort  port { nodeCanvas };

    TraversalMenu traversalMenu;
    NodeMenu      nodeMenu;

    KitUI::PatchControls patchControls;

    const bool standalone;

    TransportControls transportControls;
    MenuArea          menuArea { nodeCanvas, traversalMenu, nodeMenu };
    Titlebar          titleBar;
    BottomBar         bottomBar;
    CanvasFrame       canvasFrame { nodeCanvas, menuArea, titleBar, bottomBar };

private:

    void wireParts();

    static constexpr int barCanvasGap = KitUI::Theme::windowGutter;

    PlaybackEngine&     playback;
    juce::AsyncUpdater& graphPublishing;
};
