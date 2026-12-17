export module SequenceTree.Editor:BottomBar;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;
import SequenceTree.Standard;

import :BindPane;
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
    manages the horizontal and vertical arrow settings independently of the active tool.
*/

export class GraphDocument;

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
