export module SequenceTree.Editor:BottomBar;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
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
    BottomBar groups the tools for modifying the graph with the settings for drawing new
    connections. Its buttons and brush controls follow the tool selected on the canvas, including
    changes made by keyboard shortcut.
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
