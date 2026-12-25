module SequenceTree.Editor:MenuBar;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import :NodeCanvas;

/*
    MenuBar places the buttons for graph settings and traversal rules beside the canvas. The
    surrounding panel sets their selected state so the rules button can also respond when the user
    closes the separate rules window.
*/

class MenuBar : public KitUI::Bar
{
public:

    explicit MenuBar(NodeCanvas& nodeCanvas);

    void resized() override;

    int narrowestHeight();

    KitUI::IconButton treeIcon;
    KitUI::IconButton settingsIcon;
    KitUI::IconButton nodeIcon;
    KitUI::IconButton traversalIcon;
    KitUI::IconButton terminalIcon;

    static constexpr float iconInsetRatio = 0.167f;
    static constexpr float groupGapRatio  = 0.75f;

private:

    void configureIcons();

    KitUI::Bar::Layout makeLayout();
};
