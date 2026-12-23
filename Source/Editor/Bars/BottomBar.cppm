export module SequenceTree.Editor:BottomBar;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :BindPane;
import :CanvasTools;
import :Node;
import :NodeCanvas;
import :OrnamentPane;
import :PaintSettingsPane;
import :PaintToolSettings;

/*
    BottomBar lets the user select a graph editing tool and set how new arrows affect pitch and
    duration. The bar reflects the active tool on NodeCanvas, including changes made outside the
    bar.

    BottomBar::applyActiveTool keeps the paint settings visible while the user paints. BindPane
    shows and changes the horizontal and vertical arrow settings, whichever tool is active.
*/

export class GraphDocument;

class BottomBar : public KitUI::Bar
{
public:
    void configureComponents();

    BottomBar(NodeCanvas& nodeCanvas, GraphDocument& graphDocument, juce::ValueTree colourPresets, OrnamentLibraries& ornamentLibraries);

    void resized() override;

    void parentHierarchyChanged() override;

    void applyDisplayMode(Node::DisplayMode mode);
    void applyActiveTool (CanvasTool tool);

    int narrowestWidth();

    OrnamentPane      ornamentPane;
    PaintSettingsPane paintSettings;

private:

    KitUI::Bar::Layout makeLayout();

    void showPaintMenu     ();
    void placePaintSettings();

    NodeCanvas& nodeCanvas;

    PaintToolSettings paintPanel;

    KitUI::ButtonPane paintPane;
    KitUI::ButtonPane toolPane;

    BindPane bindPane;

    KitUI::IconButton* paintTool = nullptr;
    KitUI::IconButton* spanTool      = nullptr;
};
