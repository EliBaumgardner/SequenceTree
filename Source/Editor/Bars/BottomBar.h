#pragma once

#include <ArsNovaUI/Bars/Bar.h>
#include <ArsNovaUI/Buttons/IconButton.h>
#include <ArsNovaUI/Buttons/ButtonPane.h>

#include <ArsNovaUI/Editors/ValueEditor.h>
#include "Editor/Paint/PaintToolSettings.h"
#include "Editor/Paint/PaintSettingsPane.h"
#include "Editor/ArrowSettings/BindPane.h"
#include "Editor/Ornaments/Marks/OrnamentPane.h"
#include "Editor/Canvas/NodeCanvas.h"
#include <ArsNovaUI/Buttons/ValueSlider.h>
#include <ArsNovaUI/Menus/ContextMenu.h>

#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

#include "Core/Model/ArrowInfo.h"
#include "Core/Model/NodeInfo.h"
#include "Processor/Document/ValueTreeIdentifiers.h"

#include <array>

/*
    The bar along the bottom of the editor, holding the canvas tools - paint, span and ornament -
    and two buttons that bind the length of new arrows, across and up the canvas, to pitch or
    duration. Choosing a tool makes it the canvas's active tool, and the bar shows whichever tool is
    active. Right-clicking a button opens its settings: the brush for paint, the ornament window for
    the ornament tool, whose button shows the active ornament, and pitch or duration with a
    multiplier for each bind button. While the
    paint tool is active, its brush settings stay open in a pane above its button instead.

    It is drawn as frosted glass over the canvas. PluginEditor owns it, and the bar adds its brush
    pane to its own parent, so the pane can stand above the bar.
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

    void applyDisplayMode(NodeInfo::DisplayMode mode);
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
