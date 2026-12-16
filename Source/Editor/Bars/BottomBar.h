#pragma once

#include <ArsNovaUI/Bars/Bar.h>
#include <ArsNovaUI/Buttons/IconButton.h>
#include <ArsNovaUI/Buttons/ButtonPane.h>

#include <ArsNovaUI/Editors/ValueEditor.h>
#include "Editor/Paint/PaintToolSettings.h"
#include "Editor/Paint/PaintSettingsPane.h"
#include "Editor/Arrows/BindPane.h"
#include "Editor/Ornaments/Marks/OrnamentPane.h"
#include "Editor/Canvas/NodeCanvas.h"
#include <ArsNovaUI/Buttons/ValueSlider.h>
#include <ArsNovaUI/Menus/ContextMenu.h>

#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

#include "Core/Model/ArrowInfo.h"
#include "Editor/Nodes/Node.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"

#include <array>

/*
    BottomBar lets the user select a graph editing tool and set how new arrows affect pitch and
    duration. The bar reflects the active tool on NodeCanvas, including changes made outside the
    bar.

    BottomBar::applyActiveTool keeps the paint settings visible while the user paints. BindPane
    manages the horizontal and vertical arrow settings independently of the active tool.
*/

class GraphDocument;
class OrnamentLibraries;


class BottomBar : public ArsNovaUI::Bar
{
public:
    void configureComponents();

    BottomBar(NodeCanvas& nodeCanvas, GraphDocument& graphDocument, juce::ValueTree colourPresets, OrnamentLibraries& ornamentLibraries);

    void resized() override;

    void parentHierarchyChanged() override;

    void applyDisplayMode(Node::DisplayMode mode);
    void applyActiveTool (NodeCanvas::CanvasTool tool);

    int narrowestWidth();

    OrnamentPane      ornamentPane;
    PaintSettingsPane paintSettings;

private:

    ArsNovaUI::Bar::Layout makeLayout();

    void showPaintMenu     ();
    void placePaintSettings();

    NodeCanvas& nodeCanvas;

    PaintToolSettings paintPanel;

    ArsNovaUI::ButtonPane paintPane;
    ArsNovaUI::ButtonPane toolPane;

    BindPane bindPane;

    ArsNovaUI::IconButton* paintTool = nullptr;
    ArsNovaUI::IconButton* spanTool  = nullptr;
};
