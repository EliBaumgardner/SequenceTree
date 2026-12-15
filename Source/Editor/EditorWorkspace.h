#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <ArsNovaUI/Canvas/DynamicPort.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

#include "Editor/Canvas/GraphDocument.h"
#include "Editor/Canvas/NodeCanvas.h"
#include "Editor/Canvas/Gestures/NotePreviewGestures.h"
#include "Editor/Canvas/Gestures/NodeController.h"
#include "Editor/Menus/TraversalMenu.h"
#include "Editor/Menus/NodeMenu.h"
#include "Editor/Menus/MenuArea.h"
#include "Editor/Bars/Titlebar.h"
#include "Editor/Bars/BottomBar.h"
#include "Editor/Bars/CanvasFrame.h"

/*
    The part of the plugin window where the graph is edited. It lays the bars and menus over
    the canvas, keeps their controls in step with the active tool and display mode, and applies
    the view transform as the user pans and zooms. The editor asks it to lay out its children
    after scaling the view or changing the menu width, even when the window size stays the same.

    It builds the canvas and note preview before the controller so both are still alive when
    the controller leaves the active tool as the window closes.
*/

class SequenceTreeAudioProcessor;

class EditorWorkspace : public juce::Component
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
