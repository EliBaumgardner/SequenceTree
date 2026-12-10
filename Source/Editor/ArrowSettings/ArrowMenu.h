#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <ArsNovaUI/PopupWindow.h>
#include "Core/Model/ArrowInfo.h"

/*
    The right-click menu of an arrow on the graph canvas. It opens the list of traversals allowed on
    the arrow, switches an arrow between two trees between a traversal arrow and a plain one, and,
    on an arrow into a modulator root, turns sync on or off. Each change is one undo step on the
    arrow's settings, which are stored on whichever end of the arrow lists the other as its child.

    NodeController owns it and opens it on a right-click near an arrow.
*/

class Arrow;
class NodeCanvas;
class GraphDocument;

class ArrowMenu
{
public:

    ArrowMenu(NodeCanvas& nodeCanvas, GraphDocument& graphDocument);
    ~ArrowMenu();

    void showArrowContextMenu(Arrow* arrow);

private:

    void setArrowType(const Arrow* arrow, ArrowInfo::Type arrowType);
    void setArrowSync(const Arrow* arrow, bool shouldSync);

    bool canBeTraversalArrow    (const Arrow* arrow) const;
    bool connectsToModulatorRoot(const Arrow* arrow) const;

    juce::ValueTree connectionTreeFor(const Arrow* arrow) const;

    NodeCanvas&    nodeCanvas;
    GraphDocument& graphDocument;

    ArsNovaUI::PopupWindowLauncher allowedTraversalsLauncher { "Allowed Traversals" };
};
